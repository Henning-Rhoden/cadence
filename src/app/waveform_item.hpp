#pragma once
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <stop_token>
#include <vector>

namespace cadence {

/// Real waveform (decoded peaks) drawn as rounded bars. Interactive: hover preview + click/drag to seek.
class WaveformItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(qreal progress READ progress WRITE setProgress NOTIFY progressChanged)
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal NOTIFY revealChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(qreal hoverFraction READ hoverFraction NOTIFY hoverFractionChanged)
    Q_PROPERTY(QColor playedColor MEMBER playedColor_ NOTIFY colorsChanged)
    Q_PROPERTY(QColor restColor MEMBER restColor_ NOTIFY colorsChanged)
    Q_PROPERTY(QColor hoverColor MEMBER hoverColor_ NOTIFY colorsChanged)

  public:
    explicit WaveformItem(QQuickItem* parent = nullptr);
    ~WaveformItem() override;

    void paint(QPainter* painter) override;

    QString source() const { return source_; }
    void setSource(const QString& s);
    qreal progress() const { return progress_; }
    void setProgress(qreal p);
    qreal reveal() const { return reveal_; }
    void setReveal(qreal r);
    bool ready() const { return !peaks_.empty(); }
    qreal hoverFraction() const { return hover_; }

  signals:
    void sourceChanged();
    void progressChanged();
    void revealChanged();
    void readyChanged();
    void hoverFractionChanged();
    void colorsChanged();
    void seekRequested(qreal fraction);

  protected:
    void hoverMoveEvent(QHoverEvent* e) override;
    void hoverLeaveEvent(QHoverEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

  private:
    void startLoad();
    qreal fractionAt(qreal x) const;

    QString source_;
    qreal progress_ = 0;
    qreal reveal_ = 0;
    qreal hover_ = -1;
    bool dragging_ = false;
    std::vector<float> peaks_;
    QColor playedColor_{"#8B7CFF"};
    QColor restColor_{"#2A2F3E"};
    QColor hoverColor_{"#B9B1FF"};
    // Each load gets its own stop source and generation id. A newer source supersedes the
    // running decode without ever blocking the GUI thread.
    std::shared_ptr<std::stop_source> stop_;
    quint64 loadId_ = 0;
};

} // namespace cadence
