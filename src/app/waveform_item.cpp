#include "waveform_item.hpp"

#include "waveform.hpp"

#include <QCursor>
#include <QFutureWatcher>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QtConcurrent>

#include <algorithm>
#include <cmath>

namespace cadence {

namespace {
constexpr int kBuckets = 1200;
constexpr qreal kBarW = 2.0;
constexpr qreal kGap = 1.5;
} // namespace

WaveformItem::WaveformItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(QCursor(Qt::PointingHandCursor));
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
    connect(this, &WaveformItem::colorsChanged, this, [this] { update(); });
}

WaveformItem::~WaveformItem() {
    if (stop_)
        stop_->request_stop();
    // The per-load watchers are children. Stop their results from reaching a dying item and wait
    // once, on destruction only, so nothing posts into freed memory.
    for (auto* watcher : findChildren<QFutureWatcherBase*>()) {
        watcher->disconnect(this);
        watcher->waitForFinished();
    }
}

void WaveformItem::setSource(const QString& s) {
    if (s == source_)
        return;
    source_ = s;
    emit sourceChanged();
    startLoad();
}

void WaveformItem::startLoad() {
    // Supersede the running decode instead of joining it: the GUI thread must never wait for
    // FFmpeg to reach the next cancellation point.
    if (stop_)
        stop_->request_stop();
    stop_ = std::make_shared<std::stop_source>();
    const quint64 id = ++loadId_;
    const bool had = !peaks_.empty();
    peaks_.clear();
    if (had)
        emit readyChanged();
    update();
    if (source_.isEmpty())
        return;

    auto* watcher = new QFutureWatcher<std::vector<float>>(this);
    connect(watcher, &QFutureWatcher<std::vector<float>>::finished, this, [this, watcher, id] {
        watcher->deleteLater();
        if (id != loadId_)
            return; // a newer source replaced this one
        peaks_ = watcher->result();
        emit readyChanged();
        update();
    });
    const auto token = stop_->get_token();
    watcher->setFuture(QtConcurrent::run(
        [path = source_.toStdString(), token] { return computeWaveform(path, kBuckets, token); }));
}

void WaveformItem::setProgress(qreal p) {
    p = std::clamp(p, 0.0, 1.0);
    if (qFuzzyCompare(p, progress_))
        return;
    progress_ = p;
    emit progressChanged();
    update();
}

void WaveformItem::setReveal(qreal r) {
    r = std::clamp(r, 0.0, 1.0);
    if (qFuzzyCompare(r, reveal_))
        return;
    reveal_ = r;
    emit revealChanged();
    update();
}

qreal WaveformItem::fractionAt(qreal x) const {
    return width() > 0 ? std::clamp(x / width(), 0.0, 1.0) : 0.0;
}

void WaveformItem::hoverMoveEvent(QHoverEvent* e) {
    e->accept();
    const qreal f = fractionAt(e->position().x());
    if (qFuzzyCompare(f, hover_))
        return;
    hover_ = f;
    emit hoverFractionChanged();
    update();
}
void WaveformItem::hoverLeaveEvent(QHoverEvent* e) {
    e->accept();
    hover_ = -1;
    emit hoverFractionChanged();
    update();
}
void WaveformItem::mousePressEvent(QMouseEvent* e) {
    // Accept the press, otherwise Qt Quick does not deliver the following move/release
    // events and dragging the playhead would not work.
    e->accept();
    dragging_ = true;
    hover_ = fractionAt(e->position().x());
    emit hoverFractionChanged();
    emit seekRequested(hover_);
    update();
}
void WaveformItem::mouseMoveEvent(QMouseEvent* e) {
    e->accept();
    const qreal f = fractionAt(e->position().x());
    if (!qFuzzyCompare(f, hover_)) {
        hover_ = f;
        emit hoverFractionChanged();
    }
    if (dragging_)
        emit seekRequested(f);
    update();
}
void WaveformItem::mouseReleaseEvent(QMouseEvent* e) {
    e->accept();
    dragging_ = false;
}

void WaveformItem::paint(QPainter* p) {
    const qreal w = width();
    const qreal h = height();
    if (w < 4 || h < 4)
        return;
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);

    const int bars = std::max(1, static_cast<int>(w / (kBarW + kGap)));
    const qreal step = w / bars;
    const qreal mid = h / 2.0;
    const qreal playedX = progress_ * w;
    const qreal hoverX = hover_ >= 0 ? hover_ * w : -1;

    for (int i = 0; i < bars; ++i) {
        // max-pool the peaks that fall into this bar
        qreal v = 0.06; // placeholder height while the waveform is still being decoded
        if (!peaks_.empty()) {
            const auto n = peaks_.size();
            const auto a = static_cast<std::size_t>(i) * n / static_cast<std::size_t>(bars);
            const auto b =
                std::max(a + 1, static_cast<std::size_t>(i + 1) * n / static_cast<std::size_t>(bars));
            float m = 0;
            for (auto k = a; k < std::min(b, n); ++k)
                m = std::max(m, peaks_[k]);
            // stagger the reveal from left to right for a smooth intro
            const qreal local = std::clamp(reveal_ * 1.6 - (static_cast<qreal>(i) / bars) * 0.6, 0.0, 1.0);
            v = 0.06 + (static_cast<qreal>(m) - 0.06) * local;
        }
        const qreal bh = std::max(2.0, v * (h - 2));
        const qreal x = i * step + (step - kBarW) / 2.0;
        const qreal cx = x + kBarW / 2.0;

        QColor c = cx <= playedX ? playedColor_ : restColor_;
        if (hoverX >= 0 && cx <= hoverX && cx > playedX)
            c = hoverColor_.darker(150);   // seek preview ghost
        if (std::abs(cx - playedX) < 14) { // soft glow at the playhead
            const qreal t = 1.0 - std::abs(cx - playedX) / 14.0;
            const auto brighten = [t](float channel) {
                return std::min(1.0F, channel + 0.25F * static_cast<float>(t));
            };
            c = QColor::fromRgbF(brighten(c.redF()), brighten(c.greenF()), brighten(c.blueF()));
        }
        p->setBrush(c);
        p->drawRoundedRect(QRectF(x, mid - bh / 2.0, kBarW, bh), kBarW / 2, kBarW / 2);
    }

    if (hoverX >= 0) {
        p->setBrush(hoverColor_);
        p->drawRoundedRect(QRectF(hoverX - 0.75, 0, 1.5, h), 0.75, 0.75);
    }
}

} // namespace cadence
