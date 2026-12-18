// Playlist, smart-playlist and M3U/CUE work of PlayerController.
//
// Same class, separate translation unit: the playlist surface is large and changes for its own
// reasons, so it does not belong in the file that also owns transport, queue and settings.
#include "player_controller.hpp"

#include "cue.hpp"
#include "m3u.hpp"
#include "metadata.hpp"
#include "smart_playlist.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QUrl>

#include <filesystem>
#include <utility>

namespace fs = std::filesystem;

namespace cadence {

void PlayerController::importPlaylist(const QUrl& file) {
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly) || f.size() > 8 * 1024 * 1024) {
        emit notify(tr("Playlist konnte nicht gelesen werden"));
        return;
    }
    const bool isCue = QFileInfo(f).suffix().compare(QLatin1String("cue"), Qt::CaseInsensitive) == 0;
    std::vector<fs::path> items;
    QString cueName;
    if (isCue) {
        const auto cue = parseCueSheet(file.toLocalFile().toStdString());
        cueName = QString::fromStdString(cue.title);
        items = cue.files;
    } else {
        items = parseM3u(f.readAll().toStdString(), fs::path(QFileInfo(f).absolutePath().toStdString()));
    }
    if (items.empty()) {
        emit notify(tr("Playlist enthält keine Titel"));
        return;
    }
    std::vector<TrackRecord> records;
    records.reserve(items.size());
    for (const auto& p : items) {
        if (auto rec = readTrackRecord(p.string()))
            records.push_back(std::move(*rec));
    }
    if (records.empty()) {
        emit notify(tr("Keine unterstützten Titel in der Playlist"));
        return;
    }
    QString name = cueName.trimmed();
    if (name.isEmpty())
        name = QFileInfo(file.toLocalFile()).completeBaseName().trimmed();
    if (name.isEmpty())
        name = tr("Importierte Playlist");
    std::int64_t id = -1;
    bool added = false;
    withDb([&](LibraryDb& db) {
        id = db.createPlaylist(name.toStdString());
        if (id > 0) {
            added = db.addToPlaylist(id, records);
            if (!added)
                db.deletePlaylist(id);
        }
    });
    if (id <= 0 || !added) {
        emit notify(tr("Playlist konnte nicht angelegt werden"));
        return;
    }
    refreshPlaylists();
    openPlaylist(id);
    emit notify(tr("Playlist importiert: %1 (%2 Titel)").arg(name).arg(static_cast<int>(records.size())));
}

bool PlayerController::exportQueue(const QUrl& file) {
    QSaveFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly)) {
        emit notify(tr("Export fehlgeschlagen"));
        return false;
    }
    const auto data = writeM3u(queue_.allRecords());
    if (f.write(data.c_str(), static_cast<qint64>(data.size())) != static_cast<qint64>(data.size()) ||
        !f.commit()) {
        emit notify(tr("Export unvollständig"));
        return false;
    }
    emit notify(tr("Warteschlange exportiert"));
    return true;
}

bool PlayerController::exportPlaylist(qint64 id, const QUrl& file) {
    std::vector<TrackRecord> tracks;
    if (!withDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return false;
    if (tracks.empty()) {
        emit notify(tr("Die Playlist ist leer"));
        return false;
    }
    QSaveFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly)) {
        emit notify(tr("Export fehlgeschlagen"));
        return false;
    }
    const auto data = writeM3u(tracks);
    if (f.write(data.c_str(), static_cast<qint64>(data.size())) != static_cast<qint64>(data.size()) ||
        !f.commit()) {
        emit notify(tr("Export unvollständig"));
        return false;
    }
    emit notify(tr("Playlist exportiert"));
    return true;
}

void PlayerController::refreshPlaylists() {
    playlists_.reload(db());
}

QString PlayerController::playlistName(qint64 id) const {
    for (int i = 0; i < playlists_.count(); ++i)
        if (const auto* p = playlists_.at(i); p && p->id == id)
            return QString::fromStdString(p->name);
    return {};
}

qint64 PlayerController::createPlaylist(const QString& name) {
    QString clean = name.trimmed();
    if (clean.isEmpty())
        clean = tr("Neue Playlist");
    std::int64_t id = -1;
    withDb([&](LibraryDb& db) { id = db.createPlaylist(clean.toStdString()); });
    if (id < 0)
        return -1;
    refreshPlaylists();
    openPlaylist(id);
    return id;
}

void PlayerController::renamePlaylist(qint64 id, const QString& name) {
    const QString clean = name.trimmed();
    if (clean.isEmpty() || id <= 0)
        return;
    withDb([&](LibraryDb& db) { db.renamePlaylist(id, clean.toStdString()); });
    refreshPlaylists();
}

void PlayerController::deletePlaylist(qint64 id) {
    if (id <= 0)
        return;
    withDb([&](LibraryDb& db) { db.deletePlaylist(id); });
    if (playlistId_ == id) {
        playlistId_ = 0;
        playlistTracks_.clear();
        emit currentPlaylistChanged();
    }
    refreshPlaylists();
}

void PlayerController::openPlaylist(qint64 id) {
    if (id <= 0) {
        playlistId_ = 0;
        playlistTracks_.clear();
        emit currentPlaylistChanged();
        return;
    }
    if (!withDb([&](LibraryDb& db) { playlistTracks_.setRows(id, db.playlistTracks(id)); }))
        return;
    playlistId_ = id;
    emit currentPlaylistChanged();
}

void PlayerController::playPlaylist(qint64 id) {
    std::vector<TrackRecord> tracks;
    if (!withDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return;
    if (tracks.empty())
        return;
    playlistId_ = id;
    playlistTracks_.setRows(id, tracks);
    emit currentPlaylistChanged();
    finalizeCurrent();
    queue_.clear();
    currentUid_ = 0;
    navigator_.reset();
    bulkLoading_ = true;
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    loadIndex(0, true, false);
}

void PlayerController::playPlaylistRow(qint64 id, int row) {
    std::vector<TrackRecord> tracks;
    if (!withDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return;
    if (row < 0 || row >= static_cast<int>(tracks.size()))
        return;
    playlistId_ = id;
    playlistTracks_.setRows(id, tracks);
    emit currentPlaylistChanged();
    finalizeCurrent();
    queue_.clear();
    currentUid_ = 0;
    navigator_.reset();
    bulkLoading_ = true;
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    loadIndex(row, true, false);
}

void PlayerController::playPlaylistPath(qint64 id, const QString& path) {
    std::vector<TrackRecord> tracks;
    if (!withDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return;
    int row = -1;
    for (std::size_t i = 0; i < tracks.size(); ++i)
        if (tracks[i].path == path.toStdString()) {
            row = static_cast<int>(i);
            break;
        }
    if (row < 0)
        return;
    playPlaylistRow(id, row);
}

void PlayerController::enqueuePlaylist(qint64 id) {
    std::vector<TrackRecord> tracks;
    if (!withDb([&](LibraryDb& db) { tracks = db.playlistTracks(id); }))
        return;
    if (tracks.empty())
        return;
    bulkLoading_ = true;
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    preloadNext();
    emit notify(tr("%1 Titel zur Warteschlange hinzugefügt").arg(static_cast<int>(tracks.size())));
}

void PlayerController::saveQueueAsPlaylist(const QString& name) {
    QString clean = name.trimmed();
    if (clean.isEmpty())
        clean = tr("Warteschlange");
    std::int64_t id = -1;
    const auto tracks = queue_.allRecords();
    if (tracks.empty()) {
        emit notify(tr("Die Warteschlange ist leer"));
        return;
    }
    withDb([&](LibraryDb& db) { id = db.saveQueueAsPlaylist(clean.toStdString(), tracks); });
    if (id < 0) {
        emit notify(tr("Playlist konnte nicht gespeichert werden"));
        return;
    }
    refreshPlaylists();
    openPlaylist(id);
    emit notify(tr("Als Playlist gespeichert: %1").arg(clean));
}

void PlayerController::removePlaylistItem(qint64 id, int row) {
    withDb([&](LibraryDb& db) { db.removePlaylistItem(id, row); });
    if (playlistId_ == id)
        openPlaylist(id);
    refreshPlaylists();
}

void PlayerController::movePlaylistItem(qint64 id, int from, int to) {
    withDb([&](LibraryDb& db) { db.movePlaylistItem(id, from, to); });
    if (playlistId_ == id)
        openPlaylist(id);
    refreshPlaylists(); // the cover follows the first track
}

void PlayerController::addLibraryRowToPlaylist(int row, qint64 id) {
    const auto* rec = library_.record(row);
    if (!rec || id <= 0)
        return;
    bool added = false;
    withDb([&](LibraryDb& db) { added = db.addToPlaylist(id, {*rec}); });
    if (!added) {
        emit notify(tr("Titel konnten nicht zur Playlist hinzugefügt werden"));
        return;
    }
    refreshPlaylists();
    if (playlistId_ == id)
        openPlaylist(id);
    emit notify(tr("Zu Playlist hinzugefügt: %1").arg(QString::fromStdString(rec->title)));
}

void PlayerController::addQueueRowToPlaylist(int row, qint64 id) {
    const auto* rec = queue_.record(row);
    if (!rec || id <= 0)
        return;
    bool added = false;
    withDb([&](LibraryDb& db) { added = db.addToPlaylist(id, {*rec}); });
    if (!added) {
        emit notify(tr("Titel konnten nicht zur Playlist hinzugefügt werden"));
        return;
    }
    refreshPlaylists();
    if (playlistId_ == id)
        openPlaylist(id);
}

void PlayerController::addPathsToPlaylist(const QStringList& paths, qint64 id) {
    if (id <= 0)
        return;
    auto records = recordsForPaths(paths);
    if (records.empty())
        return;
    bool added = false;
    withDb([&](LibraryDb& db) { added = db.addToPlaylist(id, records); });
    if (!added) {
        emit notify(tr("Titel konnten nicht zur Playlist hinzugefügt werden"));
        return;
    }
    refreshPlaylists();
    if (playlistId_ == id)
        openPlaylist(id);
    emit notify(tr("%1 Titel zur Playlist hinzugefügt").arg(static_cast<int>(records.size())));
}

qint64 PlayerController::createPlaylistAndAdd(const QString& name, const QStringList& paths) {
    QString clean = name.trimmed();
    if (clean.isEmpty())
        clean = tr("Neue Playlist");
    auto records = recordsForPaths(paths);
    std::int64_t id = -1;
    bool added = true;
    withDb([&](LibraryDb& db) {
        id = db.createPlaylist(clean.toStdString());
        if (id > 0 && !records.empty()) {
            added = db.addToPlaylist(id, records);
            if (!added)
                db.deletePlaylist(id);
        }
    });
    if (id <= 0 || !added) {
        emit notify(tr("Playlist konnte nicht angelegt werden"));
        return -1;
    }
    refreshPlaylists();
    openPlaylist(id);
    emit notify(tr("Playlist angelegt: %1").arg(clean));
    return id;
}

void PlayerController::duplicatePlaylist(qint64 id) {
    if (id <= 0)
        return;
    std::vector<TrackRecord> tracks;
    QString source;
    withDb([&](LibraryDb& db) {
        tracks = db.playlistTracks(id);
        for (const auto& p : db.playlists())
            if (p.id == id)
                source = QString::fromStdString(p.name);
    });
    if (tracks.empty() && source.isEmpty())
        return;
    const QString name = tr("%1 (Kopie)").arg(source.isEmpty() ? tr("Playlist") : source);
    std::int64_t newId = -1;
    bool added = true;
    withDb([&](LibraryDb& db) {
        newId = db.createPlaylist(name.toStdString());
        if (newId > 0 && !tracks.empty()) {
            added = db.addToPlaylist(newId, tracks);
            if (!added)
                db.deletePlaylist(newId);
        }
    });
    refreshPlaylists();
    if (newId <= 0 || !added) {
        emit notify(tr("Playlist konnte nicht angelegt werden"));
        return;
    }
    openPlaylist(newId);
    emit notify(tr("Playlist dupliziert: %1").arg(name));
}

QVariantList PlayerController::smartPlaylists() const {
    QVariantList out;
    if (!db())
        return out;
    for (const auto& sp : db()->smartPlaylists()) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), QVariant::fromValue<qint64>(sp.id));
        m.insert(QStringLiteral("name"), QString::fromStdString(sp.name));
        m.insert(QStringLiteral("limit"), sp.limitCount);
        m.insert(QStringLiteral("sortField"), QString::fromStdString(sp.sortField));
        m.insert(QStringLiteral("sortDesc"), sp.sortDesc);
        m.insert(QStringLiteral("rulesJson"), QString::fromStdString(smartRulesToJson(sp.root)));
        out.push_back(m);
    }
    return out;
}

qint64 PlayerController::createSmartPlaylist(const QString& name, const QString& rulesJson, int limit,
                                             const QString& sortField, bool sortDesc) {
    const QString clean = name.trimmed();
    if (clean.isEmpty() || !db())
        return -1;
    // An unreadable rule set must not silently become "all tracks": refuse it like update does.
    auto group = smartRulesFromJson(rulesJson.toStdString());
    if (!group)
        return -1;
    const auto id =
        db()->createSmartPlaylist(clean.toStdString(), *group, limit, sortField.toStdString(), sortDesc);
    if (id > 0) {
        emit smartPlaylistsChanged();
        emit notify(tr("Smart Playlist angelegt: %1").arg(clean));
    }
    return id;
}

bool PlayerController::updateSmartPlaylist(qint64 id, const QString& name, const QString& rulesJson,
                                           int limit, const QString& sortField, bool sortDesc) {
    if (id <= 0 || !db())
        return false;
    const QString clean = name.trimmed();
    if (clean.isEmpty())
        return false;
    auto group = smartRulesFromJson(rulesJson.toStdString());
    if (!group)
        return false;
    const bool ok =
        db()->updateSmartPlaylist(id, clean.toStdString(), *group, limit, sortField.toStdString(), sortDesc);
    if (ok)
        emit smartPlaylistsChanged();
    return ok;
}

bool PlayerController::deleteSmartPlaylist(qint64 id) {
    if (id <= 0 || !db())
        return false;
    const bool ok = db()->deleteSmartPlaylist(id);
    if (ok) {
        emit smartPlaylistsChanged();
        emit notify(tr("Smart Playlist gelöscht"));
    }
    return ok;
}

void PlayerController::playSmartPlaylist(qint64 id) {
    if (!db() || id <= 0)
        return;
    auto tracks = db()->evaluateSmartPlaylist(id);
    if (tracks.empty()) {
        emit notify(tr("Smart Playlist ist leer"));
        return;
    }
    finalizeCurrent();
    bulkLoading_ = true;
    queue_.clear();
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    currentUid_ = 0;
    expectUid_ = 0;
    expectTimer_.invalidate();
    navigator_.reset();
    loadIndex(0, true, false);
    emit notify(tr("%1 Titel aus Smart Playlist").arg(static_cast<int>(tracks.size())));
}

void PlayerController::enqueueSmartPlaylist(qint64 id) {
    if (!db() || id <= 0)
        return;
    auto tracks = db()->evaluateSmartPlaylist(id);
    if (tracks.empty()) {
        emit notify(tr("Smart Playlist ist leer"));
        return;
    }
    bulkLoading_ = true;
    queue_.appendBatch(tracks);
    bulkLoading_ = false;
    preloadNext();
    emit notify(tr("%1 Titel zur Queue hinzugefügt").arg(static_cast<int>(tracks.size())));
}

QString PlayerController::smartPlaylistTemplate(const QString& key) const {
    if (key == QLatin1String("recent"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"added_ms","op":"in_last_days","value":"30"}]})");
    if (key == QLatin1String("never"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"play_count","op":"eq","value":"0"}]})");
    if (key == QLatin1String("top_rated"))
        return QStringLiteral(R"({"matchAll":true,"children":[{"field":"rating","op":"ge","value":"4"}]})");
    if (key == QLatin1String("most_played"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"play_count","op":"ge","value":"3"}]})");
    if (key == QLatin1String("long"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"duration_ms","op":"ge","value":"360000"}]})");
    if (key == QLatin1String("jazz"))
        return QStringLiteral(
            R"({"matchAll":true,"children":[{"field":"genre","op":"contains","value":"Jazz"}]})");
    return QStringLiteral(R"({"matchAll":true,"children":[]})");
}

QVariantMap PlayerController::smartPlaylistInfo(qint64 id) const {
    QVariantMap m;
    if (!db() || id <= 0)
        return m;
    auto def = db()->smartPlaylist(id);
    if (!def)
        return m;
    m.insert(QStringLiteral("id"), QVariant::fromValue<qint64>(def->id));
    m.insert(QStringLiteral("name"), QString::fromStdString(def->name));
    m.insert(QStringLiteral("limit"), def->limitCount);
    m.insert(QStringLiteral("sortField"), QString::fromStdString(def->sortField));
    m.insert(QStringLiteral("sortDesc"), def->sortDesc);
    m.insert(QStringLiteral("rulesJson"), QString::fromStdString(smartRulesToJson(def->root)));
    m.insert(QStringLiteral("trackCount"), static_cast<int>(db()->countSmartPlaylist(id)));
    return m;
}
} // namespace cadence
