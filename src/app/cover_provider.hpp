#pragma once
#include <QCache>
#include <QMutex>
#include <QQuickImageProvider>

namespace cadence {

/// image://cover/<percent-encoded file path>  ->  embedded cover art (or a generated placeholder).
class CoverProvider : public QQuickImageProvider {
  public:
    CoverProvider();
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

  private:
    static QImage placeholder(const QString& seed, int px);
    QMutex mutex_;
    QCache<QString, QImage> cache_;
};

} // namespace cadence
