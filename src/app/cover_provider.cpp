#include "cover_provider.hpp"

#include "logging.hpp"
#include "metadata.hpp"

#include <QBuffer>
#include <QColor>
#include <QFont>
#include <QImageReader>
#include <QLinearGradient>
#include <QPainter>
#include <QUrl>

#include <filesystem>

#include <algorithm>

namespace cadence {

namespace {
constexpr int kCachePx = 768;                   // longest edge stored in the cache
constexpr qint64 kMaxSourcePixels = 40'000'000; // reject absurd embedded images before decoding
} // namespace

CoverProvider::CoverProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, ForceAsynchronousImageLoading) {
    cache_.setMaxCost(64 * 1024); // kilobytes, ~64 MB of decoded covers
}

QImage CoverProvider::placeholder(const QString& seed, int px) {
    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    const uint h = qHash(seed);
    const QColor a = QColor::fromHsv(static_cast<int>(h % 360), 120, 90);
    const QColor b = QColor::fromHsv(static_cast<int>((h / 7 + 40) % 360), 140, 40);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, px, px);
    g.setColorAt(0, a);
    g.setColorAt(1, b);
    p.fillRect(img.rect(), g);
    p.setPen(QColor(255, 255, 255, 70));
    QFont f;
    f.setPixelSize(px / 2);
    f.setBold(true);
    p.setFont(f);
    p.drawText(img.rect(), Qt::AlignCenter, QStringLiteral("♪"));
    return img;
}

QImage CoverProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
    // Optional "?t=…" suffix is only for QML cache-busting; strip it before filesystem access.
    // A '?' inside a real file name must survive, so only a numeric timestamp suffix is removed.
    // Strip the cache-buster before decoding: a real '?' in a filename is encoded as %3F.
    QString raw = id;
    if (const qsizetype q = raw.lastIndexOf(QStringLiteral("?t=")); q >= 0) {
        const QString stamp = raw.mid(q + 3);
        const bool numeric =
            !stamp.isEmpty() && std::ranges::all_of(stamp, [](QChar c) { return c.isDigit(); });
        if (numeric)
            raw = raw.left(q);
    }
    const QString path = QUrl::fromPercentEncoding(raw.toUtf8());
    const int px = requestedSize.width() > 0
                       ? static_cast<int>(std::min<qsizetype>(requestedSize.width(), kCachePx))
                       : 512;
    // Audio mtime plus sibling folder-cover mtime, so replacing cover.jpg busts the cache.
    const QString key =
        path + QChar('|') + QString::number(coverCacheStamp(std::filesystem::path(path.toStdString())));

    QImage full;
    {
        QMutexLocker lock(&mutex_);
        if (auto* hit = cache_.object(key))
            full = *hit;
    }
    if (full.isNull()) {
        const auto bytes = readCoverBytes(path.toStdString());
        if (!bytes.empty()) {
            QBuffer buffer;
            buffer.setData(reinterpret_cast<const char*>(bytes.data()), static_cast<int>(bytes.size()));
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer);
            reader.setAutoTransform(true);
            const QSize dim = reader.size();
            if (!dim.isValid()) {
                logf(LogLevel::Warning, "cover of '{}' has no valid dimensions, using placeholder",
                     path.toStdString());
            } else if (qint64(dim.width()) * dim.height() > kMaxSourcePixels) {
                logf(LogLevel::Warning, "cover of '{}' is too large ({}x{}), using placeholder",
                     path.toStdString(), dim.width(), dim.height());
            } else {
                // Decode only as large as the cache needs. A 40 MP cover would otherwise cost a
                // 160 MB intermediate image before the downscale.
                const QSize scaled = dim.scaled(kCachePx, kCachePx, Qt::KeepAspectRatio);
                if (scaled.isValid() && scaled != dim)
                    reader.setScaledSize(scaled);
                full = reader.read();
            }
        }
        if (!full.isNull() && (full.width() > kCachePx || full.height() > kCachePx))
            full = full.scaled(kCachePx, kCachePx, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        if (full.isNull())
            full = placeholder(path, kCachePx);
        const int costKb = static_cast<int>(std::max<qint64>(1, full.sizeInBytes() / 1024));
        QMutexLocker lock(&mutex_);
        cache_.insert(key, new QImage(full), costKb);
    }
    QImage out = full.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (size)
        *size = out.size();
    return out;
}

} // namespace cadence
