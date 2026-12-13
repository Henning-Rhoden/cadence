#pragma once
#include <QCache>
#include <QMutex>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace cadence {

/// Dominant colours of a track's cover art (QML singleton "Palette").
/// Used by the Now Playing page so the room takes on the album's colours.
class CoverPalette : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Palette)
    QML_SINGLETON

  public:
    explicit CoverPalette(QObject* parent = nullptr) : QObject(parent) { cache_.setMaxCost(128); }

    /// Up to three colours (QColor), ordered bright → deep. Empty when no cover art exists.
    Q_INVOKABLE QVariantList forPath(const QString& path);

  private:
    QMutex mutex_;
    QCache<QString, QVariantList> cache_;
};

} // namespace cadence
