#pragma once
#include <QCache>
#include <QFutureSynchronizer>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace cadence {

/// Dominant colours of a track's cover art (QML singleton "Palette").
/// Used by the Now Playing page so the room takes on the album's colours.
/// Reading tags and decoding the cover runs off the UI thread; QML re-evaluates when
/// `revision` changes after a background result arrives.
class CoverPalette : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Palette)
    QML_SINGLETON
    Q_PROPERTY(int revision READ revision NOTIFY changed)

  public:
    explicit CoverPalette(QObject* parent = nullptr);

    /// Up to three colours (QColor), ordered bright → deep. Empty when no cover art exists
    /// or while the background computation is still running.
    Q_INVOKABLE QVariantList forPath(const QString& path);
    int revision() const { return revision_; }

  signals:
    void changed();

  private:
    static QVariantList compute(const QString& path);

    QMutex mutex_;
    QCache<QString, QVariantList> cache_;
    QSet<QString> pending_;
    QFutureSynchronizer<QVariantList> futures_;
    int revision_ = 0;
};

} // namespace cadence
