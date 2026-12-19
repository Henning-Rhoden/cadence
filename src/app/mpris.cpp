#include "mpris.hpp"

#include "metadata.hpp"
#include "player_controller.hpp"

#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>

namespace cadence {

namespace {
qint64 usToMs(qlonglong us) {
    return us >= 0 ? (us + 500) / 1000 : -((-us + 500) / 1000);
}

struct ArtCacheEntry {
    qint64 stamp = 0;
    QString url;
};

constexpr qsizetype kMaxArtCacheEntries = 128;

QString mprisArtDir() {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/mpris");
}

/// Removes the oldest art files beyond `keep`. Runs once at startup, so leftovers from earlier
/// sessions stay bounded too.
void pruneArtDir(const QString& dir, qsizetype keep) {
    QDir d(dir);
    if (!d.exists())
        return;
    auto files = d.entryInfoList({QStringLiteral("art-*.jpg")}, QDir::Files);
    if (files.size() <= keep)
        return;
    std::sort(files.begin(), files.end(),
              [](const QFileInfo& a, const QFileInfo& b) { return a.lastModified() < b.lastModified(); });
    for (qsizetype i = 0; i + keep < files.size(); ++i)
        QFile::remove(files[i].absoluteFilePath());
}

/// Writes the cover to the cache directory once per (track, cover stamp) pair. D-Bus clients
/// poll `Metadata`; without this cache every read decoded the cover and rewrote the file.
/// Both the in-memory map and the files on disk are bounded: the least recently used entry is
/// evicted and its file removed.
QString artUrlFor(const QString& path) {
    if (path.isEmpty())
        return {};
    static QHash<QString, ArtCacheEntry> cache;
    static QStringList order; // oldest first
    const auto filePath = std::filesystem::path(path.toStdString());
    const qint64 stamp = coverCacheStamp(filePath);
    if (const auto it = cache.constFind(path); it != cache.constEnd() && it->stamp == stamp &&
                                               !it->url.isEmpty() &&
                                               QFileInfo::exists(QUrl(it->url).toLocalFile())) {
        order.removeAll(path);
        order.append(path);
        return it->url;
    }

    const auto bytes = readCoverBytes(filePath);
    if (bytes.empty()) {
        if (const auto old = cache.constFind(path); old != cache.constEnd()) {
            QFile::remove(QUrl(old->url).toLocalFile());
            cache.remove(path);
            order.removeAll(path);
        }
        return {};
    }
    const QString dir = mprisArtDir();
    QDir().mkpath(dir);
    const QString file = QDir(dir).filePath(QStringLiteral("art-%1.jpg").arg(qHash(path), 8, 16, QChar('0')));
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly) ||
        f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<qint64>(bytes.size())) !=
            static_cast<qint64>(bytes.size()) ||
        !f.commit()) {
        f.cancelWriting();
        return {};
    }
    const QString url = QUrl::fromLocalFile(file).toString();
    if (!cache.contains(path)) {
        while (cache.size() >= kMaxArtCacheEntries && !order.isEmpty()) {
            const QString oldest = order.takeFirst();
            if (const auto old = cache.constFind(oldest); old != cache.constEnd()) {
                QFile::remove(QUrl(old->url).toLocalFile());
                cache.remove(oldest);
            }
        }
        order.append(path);
    } else {
        order.removeAll(path);
        order.append(path);
    }
    cache.insert(path, ArtCacheEntry{stamp, url});
    return url;
}
} // namespace

class MprisRootAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit CONSTANT)
    Q_PROPERTY(bool CanRaise READ canRaise CONSTANT)
    Q_PROPERTY(bool HasTrackList READ hasTrackList CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ schemes CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ mimes CONSTANT)
  public:
    explicit MprisRootAdaptor(QObject* parent) : QDBusAbstractAdaptor(parent) {}
    bool canQuit() const { return true; }
    bool canRaise() const { return false; }
    bool hasTrackList() const { return false; }
    QString identity() const { return QStringLiteral("Cadence"); }
    QString desktopEntry() const { return QStringLiteral("cadence"); }
    QStringList schemes() const {
        return {QStringLiteral("file"), QStringLiteral("http"), QStringLiteral("https")};
    }
    QStringList mimes() const {
        return {QStringLiteral("audio/mpeg"),         QStringLiteral("audio/flac"),
                QStringLiteral("audio/x-flac"),       QStringLiteral("audio/x-wav"),
                QStringLiteral("audio/wav"),          QStringLiteral("audio/aac"),
                QStringLiteral("audio/ogg"),          QStringLiteral("audio/opus"),
                QStringLiteral("audio/x-vorbis+ogg"), QStringLiteral("audio/mp4"),
                QStringLiteral("audio/x-m4a"),        QStringLiteral("audio/x-wavpack")};
    }
  public slots:
    void Quit() { QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection); }
    void Raise() {}
};

class MprisPlayerAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus WRITE setLoopStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ rate CONSTANT)
    Q_PROPERTY(double MaximumRate READ rate CONSTANT)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ yes CONSTANT)
    Q_PROPERTY(bool CanPause READ yes CONSTANT)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ yes CONSTANT)
  public:
    MprisPlayerAdaptor(PlayerController* p, QObject* parent) : QDBusAbstractAdaptor(parent), p_(p) {}

    bool yes() const { return true; }
    bool canGoNext() const { return p_->canGoNext(); }
    bool canGoPrevious() const { return p_->canGoPrevious(); }
    bool canSeek() const { return p_->hasTrack(); }
    double rate() const { return 1.0; }
    void setRate(double) {}
    QString playbackStatus() const {
        switch (p_->state()) {
        case 1:
            return QStringLiteral("Playing");
        case 2:
            return QStringLiteral("Paused");
        default:
            return QStringLiteral("Stopped");
        }
    }
    QString loopStatus() const {
        return p_->repeatMode() == 2   ? QStringLiteral("Track")
               : p_->repeatMode() == 1 ? QStringLiteral("Playlist")
                                       : QStringLiteral("None");
    }
    void setLoopStatus(const QString& s) { p_->setRepeatMode(s == "Track" ? 2 : s == "Playlist" ? 1 : 0); }
    bool shuffle() const { return p_->shuffle(); }
    void setShuffle(bool s) { p_->setShuffle(s); }
    double volume() const { return p_->volume(); }
    void setVolume(double v) { p_->setVolume(v); }
    qlonglong position() const { return p_->positionMs() * 1000; }
    QVariantMap metadata() const {
        QVariantMap m;
        m[QStringLiteral("mpris:trackid")] = QVariant::fromValue(
            QDBusObjectPath(p_->hasTrack() ? QStringLiteral("/org/cadence/track/%1").arg(p_->currentUid())
                                           : QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack")));
        if (p_->hasTrack()) {
            m[QStringLiteral("xesam:title")] = p_->title();
            m[QStringLiteral("xesam:artist")] = QStringList{p_->artist()};
            m[QStringLiteral("xesam:album")] = p_->album();
            m[QStringLiteral("mpris:length")] = static_cast<qlonglong>(p_->durationMs() * 1000);
            // Streams carry their http(s) URL in path(); only local files need a file URL.
            const QString path = p_->path();
            const bool remote =
                path.startsWith(QLatin1String("http://")) || path.startsWith(QLatin1String("https://"));
            m[QStringLiteral("xesam:url")] =
                remote ? QUrl(path).toString() : QUrl::fromLocalFile(path).toString();
            if (!remote) {
                const QString art = artUrlFor(path);
                if (!art.isEmpty())
                    m[QStringLiteral("mpris:artUrl")] = art;
            }
        }
        return m;
    }

  public slots:
    void Next() { p_->next(); }
    void Previous() { p_->previous(); }
    void Pause() { p_->pause(); }
    void PlayPause() { p_->togglePlay(); }
    void Stop() { p_->stop(); }
    void Play() { p_->play(); }
    void Seek(qlonglong offsetUs) { p_->seekMs(p_->positionMs() + usToMs(offsetUs)); }
    void SetPosition(const QDBusObjectPath& trackId, qlonglong posUs) {
        if (trackId.path().isEmpty())
            return;
        const QString expected = QStringLiteral("/org/cadence/track/%1").arg(p_->currentUid());
        if (!p_->hasTrack() || trackId.path() != expected)
            return;
        p_->seekMs(usToMs(posUs));
    }
    void OpenUri(const QString& uri) {
        const QUrl url(uri);
        if (!url.isValid())
            return;
        if (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https")) {
            const QString fileTitle =
                url.fileName().isEmpty() ? url.host() : url.fileName(QUrl::FullyDecoded);
            p_->playRadioStream(fileTitle, url.host(), url.toString());
            return;
        }
        p_->openFiles({url});
    }

  signals:
    void Seeked(qlonglong positionUs);

  private:
    PlayerController* p_;
};

MprisService::MprisService(PlayerController* player, QObject* parent) : QObject(parent), player_(player) {
    pruneArtDir(mprisArtDir(), kMaxArtCacheEntries);
    new MprisRootAdaptor(this);
    auto* pa = new MprisPlayerAdaptor(player, this);
    auto bus = QDBusConnection::sessionBus();
    registered_ = bus.isConnected() &&
                  bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.cadence")) &&
                  bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), this);
    if (!registered_)
        return;

    connect(player, &PlayerController::seeked, pa, &MprisPlayerAdaptor::Seeked);
    connect(player, &PlayerController::stateChanged, this, [this] { notifyProperties({"PlaybackStatus"}); });
    connect(player, &PlayerController::trackChanged, this,
            [this] { notifyProperties({"Metadata", "CanSeek", "CanGoNext", "CanGoPrevious"}); });
    connect(&player->queue(), &QAbstractItemModel::rowsInserted, this,
            [this] { notifyProperties({"CanGoNext", "CanGoPrevious"}); });
    connect(&player->queue(), &QAbstractItemModel::rowsRemoved, this,
            [this] { notifyProperties({"CanGoNext", "CanGoPrevious"}); });
    connect(&player->queue(), &QAbstractItemModel::rowsMoved, this,
            [this] { notifyProperties({"CanGoNext", "CanGoPrevious"}); });
    connect(&player->queue(), &QAbstractItemModel::modelReset, this,
            [this] { notifyProperties({"CanGoNext", "CanGoPrevious"}); });
    connect(player, &PlayerController::durationChanged, this, [this] { notifyProperties({"Metadata"}); });
    connect(player, &PlayerController::volumeChanged, this, [this] { notifyProperties({"Volume"}); });
    connect(player, &PlayerController::shuffleChanged, this,
            [this] { notifyProperties({"Shuffle", "CanGoNext", "CanGoPrevious"}); });
    connect(player, &PlayerController::repeatModeChanged, this,
            [this] { notifyProperties({"LoopStatus", "CanGoNext", "CanGoPrevious"}); });
}

MprisService::~MprisService() {
    if (!registered_)
        return;
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject(QStringLiteral("/org/mpris/MediaPlayer2"));
    bus.unregisterService(QStringLiteral("org.mpris.MediaPlayer2.cadence"));
}

void MprisService::notifyProperties(const QStringList& names) {
    auto* pa = findChild<MprisPlayerAdaptor*>();
    if (!pa)
        return;
    QVariantMap changed;
    for (const auto& n : names)
        changed.insert(n, pa->property(n.toUtf8().constData()));
    auto msg = QDBusMessage::createSignal(QStringLiteral("/org/mpris/MediaPlayer2"),
                                          QStringLiteral("org.freedesktop.DBus.Properties"),
                                          QStringLiteral("PropertiesChanged"));
    msg << QStringLiteral("org.mpris.MediaPlayer2.Player") << changed << QStringList{};
    QDBusConnection::sessionBus().send(msg);
}

} // namespace cadence

#include "mpris.moc"
