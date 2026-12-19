#include "cover_palette.hpp"

#include "logging.hpp"
#include "metadata.hpp"

#include <QBuffer>
#include <QColor>
#include <QFutureWatcher>
#include <QImage>
#include <QImageReader>
#include <QMutexLocker>
#include <QtConcurrent>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <vector>

namespace cadence {

namespace {
constexpr int kBuckets = 12; // 30° hue steps
constexpr int kSamplePx = 48;
constexpr qint64 kMaxSourcePixels = 40'000'000; // same guard as the cover provider

struct Bucket {
    double weight = 0.0;
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
};

/// Lifts a colour into a range that is readable as an accent on the dark theme.
QColor usable(QColor c) {
    int h = 0;
    int s = 0;
    int v = 0;
    c.getHsv(&h, &s, &v);
    s = std::max(s, 110);
    v = std::clamp(v, 120, 225);
    QColor out;
    out.setHsv(h, s, v);
    return out;
}
} // namespace

CoverPalette::CoverPalette(QObject* parent) : QObject(parent) {
    cache_.setMaxCost(128);
}

QVariantList CoverPalette::compute(const QString& path) {
    QVariantList out;
    const auto file = std::filesystem::path(path.toStdString());
    const auto bytes = readCoverBytes(file);
    if (bytes.empty())
        return out;

    QBuffer buffer;
    buffer.setData(reinterpret_cast<const char*>(bytes.data()), static_cast<int>(bytes.size()));
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize sourceSize = reader.size();
    const bool reasonable =
        sourceSize.isValid() && qint64(sourceSize.width()) * sourceSize.height() <= kMaxSourcePixels;
    if (reasonable)
        reader.setScaledSize(sourceSize.scaled(kSamplePx, kSamplePx, Qt::KeepAspectRatio));
    const QImage img = reasonable ? reader.read() : QImage();
    if (!img.isNull()) {
        std::array<Bucket, kBuckets> buckets{};
        Bucket grey;
        for (int y = 0; y < img.height(); ++y) {
            for (int x = 0; x < img.width(); ++x) {
                const QColor c = img.pixelColor(x, y);
                if (c.alpha() < 128)
                    continue;
                int h = 0;
                int s = 0;
                int v = 0;
                c.getHsv(&h, &s, &v);
                const double sat = s / 255.0;
                const double val = v / 255.0;
                const double w = 0.15 + sat * val;
                if (s < 32 || v < 8) { // near black / grey: keep as fallback only
                    grey.weight += w * 0.5;
                    grey.r += static_cast<double>(c.redF()) * w;
                    grey.g += static_cast<double>(c.greenF()) * w;
                    grey.b += static_cast<double>(c.blueF()) * w;
                    continue;
                }
                const int idx = std::clamp(h * kBuckets / 360, 0, kBuckets - 1);
                auto& b = buckets[static_cast<std::size_t>(idx)];
                b.weight += w;
                b.r += static_cast<double>(c.redF()) * w;
                b.g += static_cast<double>(c.greenF()) * w;
                b.b += static_cast<double>(c.blueF()) * w;
            }
        }

        std::array<int, kBuckets> order{};
        for (int i = 0; i < kBuckets; ++i)
            order[static_cast<std::size_t>(i)] = i;
        std::ranges::sort(order, [&](int a, int b) {
            return buckets[static_cast<std::size_t>(a)].weight > buckets[static_cast<std::size_t>(b)].weight;
        });

        std::vector<int> picked;
        for (const int idx : order) {
            const auto& b = buckets[static_cast<std::size_t>(idx)];
            if (b.weight <= 0.0)
                continue;
            const bool distinct = std::ranges::all_of(picked, [&](int p) {
                const int d = std::abs(p - idx);
                return std::min(d, kBuckets - d) >= 2; // ≥ 60° apart
            });
            if (distinct || picked.empty())
                picked.push_back(idx);
            if (picked.size() == 3)
                break;
        }
        for (const int idx : picked) {
            const auto& b = buckets[static_cast<std::size_t>(idx)];
            out.append(usable(QColor::fromRgbF(static_cast<float>(b.r / b.weight),
                                               static_cast<float>(b.g / b.weight),
                                               static_cast<float>(b.b / b.weight))));
        }
        if (out.isEmpty() && grey.weight > 0.0) {
            out.append(usable(QColor::fromRgbF(static_cast<float>(grey.r / grey.weight),
                                               static_cast<float>(grey.g / grey.weight),
                                               static_cast<float>(grey.b / grey.weight))));
        }
    }

    // Pad a short list with a darker sibling so QML always has two gradient stops.
    if (!out.isEmpty() && out.size() < 2) {
        auto c = out.constFirst().value<QColor>();
        out.append(usable(c.darker(150)));
    }
    return out;
}

QVariantList CoverPalette::forPath(const QString& path) {
    if (path.isEmpty())
        return {};

    const auto file = std::filesystem::path(path.toStdString());
    const QString key = path + QChar('|') + QString::number(coverCacheStamp(file));
    {
        QMutexLocker lock(&mutex_);
        if (const auto* hit = cache_.object(key))
            return *hit;
        if (pending_.contains(key))
            return {};
        pending_.insert(key);
    }

    // The worker only computes and returns the colours; it never touches `this`. A QFutureWatcher
    // delivers the result on the UI thread, so the object can be destroyed at any time without a
    // cross-thread pointer race.
    auto* watcher = new QFutureWatcher<QVariantList>(this);
    connect(watcher, &QFutureWatcher<QVariantList>::finished, this, [this, watcher, key] {
        const QVariantList out = watcher->result();
        watcher->deleteLater();
        {
            QMutexLocker lock(&mutex_);
            pending_.remove(key);
            cache_.insert(key, new QVariantList(out));
            ++revision_;
        }
        emit changed();
    });
    auto future = QtConcurrent::run([path] {
        try {
            return compute(path);
        } catch (const std::exception& e) {
            logf(LogLevel::Warning, "cover palette failed: {}", e.what());
            return QVariantList{};
        } catch (...) {
            log(LogLevel::Warning, "cover palette failed: unknown error");
            return QVariantList{};
        }
    });
    watcher->setFuture(future);
    futures_.addFuture(future);
    return {};
}

} // namespace cadence
