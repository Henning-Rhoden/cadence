#include "player_controller.hpp"

#include <QDir>
#include <QtConcurrent>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace cadence {

QVariantList PlayerController::upNext() const {
    QVariantList out;
    const int current = queue_.currentIndex();
    const int count = queue_.count();
    const auto appendRow = [&](int row) {
        const auto* rec = queue_.record(row);
        if (!rec)
            return;
        QVariantMap entry;
        entry.insert(QStringLiteral("title"), QString::fromStdString(rec->title));
        entry.insert(QStringLiteral("artist"), QString::fromStdString(rec->artist));
        entry.insert(QStringLiteral("album"), QString::fromStdString(rec->album));
        entry.insert(QStringLiteral("path"), QString::fromStdString(rec->path));
        entry.insert(QStringLiteral("durationMs"), QVariant::fromValue<qint64>(rec->durationMs));
        entry.insert(QStringLiteral("row"), row);
        out.append(entry);
    };
    // In shuffle mode the engine preloads one specific row; show that row first so the
    // list matches what will actually play.
    if (shuffle_ && nextRow_ >= 0 && nextRow_ < count)
        appendRow(nextRow_);
    const int start = current >= 0 ? current + 1 : 0;
    for (int row = start; row < count && out.size() < 3; ++row) {
        if (row == current || (shuffle_ && row == nextRow_))
            continue;
        appendRow(row);
    }
    return out;
}
void PlayerController::onPathRecordsReady() {
    auto entries = pathWatcher_.result();
    std::vector<TrackRecord> records;
    records.reserve(entries.size());
    for (auto& slot : entries)
        if (slot)
            records.push_back(std::move(*slot));

    const bool playNext = pathRequestPlayNext_;
    pathRequestPlayNext_ = false;
    if (records.empty()) {
        emit notify(tr("Keine unterstützten Audiodateien gefunden"));
    } else if (playNext) {
        const int current = queue_.indexOfUid(currentUid_);
        bulkLoading_ = true;
        if (currentUid_ == 0 || current < 0) {
            queue_.appendBatch(records);
            bulkLoading_ = false;
            loadIndex(queue_.count() - static_cast<int>(records.size()), true);
        } else {
            queue_.insertBatch(current + 1, records);
            bulkLoading_ = false;
            preloadNext();
            emit notify(tr("Als Nächstes: %1").arg(QString::fromStdString(records.front().title)));
        }
    } else {
        bulkLoading_ = true;
        queue_.appendBatch(records);
        bulkLoading_ = false;
        preloadNext();
        emit notify(tr("%1 Titel zur Warteschlange hinzugefügt").arg(static_cast<int>(records.size())));
    }
    processNextPathRequest();
}
void PlayerController::enqueueLibraryRow(int row) {
    if (const auto* r = library_.record(row)) {
        queue_.append(*r);
        emit notify(tr("Zur Warteschlange hinzugefügt: %1").arg(QString::fromStdString(r->title)));
    }
}

void PlayerController::enqueueAllLibrary() {
    auto rows = library_.allMatching();
    if (rows.empty())
        return;
    bulkLoading_ = true;
    queue_.appendBatch(rows);
    bulkLoading_ = false;
    preloadNext();
    emit notify(tr("%1 Titel zur Warteschlange hinzugefügt").arg(static_cast<int>(rows.size())));
}

std::vector<TrackRecord> PlayerController::recordsForPaths(const QStringList& paths) const {
    std::vector<TrackRecord> out;
    out.reserve(static_cast<std::size_t>(paths.size()));
    for (const auto& qpath : paths) {
        const auto path = qpath.toStdString();
        if (path.empty())
            continue;
        if (const LibraryDb* database = db()) {
            if (auto rec = database->trackByPath(path)) {
                out.push_back(std::move(*rec));
                continue;
            }
        }
        if (auto rec = readTrackRecord(path))
            out.push_back(std::move(*rec));
    }
    return out;
}

void PlayerController::enqueuePaths(const QStringList& paths) {
    requestPaths(paths, /*playNext=*/false);
}

void PlayerController::playNextPath(const QString& path) {
    requestPaths({path}, /*playNext=*/true);
}

void PlayerController::requestPaths(const QStringList& paths, bool playNext) {
    if (paths.isEmpty())
        return;
    pendingPathRequests_.emplace_back(paths, playNext);
    processNextPathRequest();
}

void PlayerController::processNextPathRequest() {
    if (pathWatcher_.isRunning() || pendingPathRequests_.empty())
        return;
    auto request = std::move(pendingPathRequests_.front());
    pendingPathRequests_.erase(pendingPathRequests_.begin());
    pathRequestPlayNext_ = request.second;

    // Known files come straight from the library (indexed lookup on the UI thread). Only files
    // the library does not know need a tag read, and that runs on a worker so a slow or network
    // path can never freeze the window.
    auto entries = std::make_shared<std::vector<std::optional<TrackRecord>>>(request.first.size());
    auto unknown = std::make_shared<std::vector<std::pair<std::size_t, std::string>>>();
    for (int i = 0; i < request.first.size(); ++i) {
        const auto path = request.first.at(i).toStdString();
        if (path.empty())
            continue;
        const auto idx = static_cast<std::size_t>(i);
        if (LibraryDb* database = db()) {
            if (auto rec = database->trackByPath(path)) {
                (*entries)[idx] = std::move(*rec);
                continue;
            }
        }
        unknown->emplace_back(idx, path);
    }
    pathWatcher_.setFuture(QtConcurrent::run([entries, unknown] {
        for (const auto& [idx, path] : *unknown)
            if (auto rec = readTrackRecord(path))
                (*entries)[idx] = std::move(*rec);
        return *entries;
    }));
}
void PlayerController::removeQueueRow(int row) {
    if (row < 0 || row >= queue_.count())
        return;
    const bool wasCurrent = queue_.uidAt(row) == currentUid_ && currentUid_ != 0;
    const bool wasPlaying = snap_.state == PlayState::Playing;
    TrackUid nextUid = 0;
    if (wasCurrent) {
        if (const int nxt = computeNext(); nxt >= 0 && nxt != row)
            nextUid = queue_.uidAt(nxt);
    }
    queue_.removeAt(row);
    if (!wasCurrent)
        return;
    if (nextUid != 0) {
        if (const int newRow = queue_.indexOfUid(nextUid); newRow >= 0) {
            loadIndex(newRow, wasPlaying, false);
            return;
        }
    }
    if (queue_.count() > 0) {
        loadIndex(std::min(row, queue_.count() - 1), wasPlaying, false);
        return;
    }
    stop();
    currentUid_ = 0;
    expectUid_ = 0;
    navigator_.reset();
    updateMetaFor(nullptr);
}

void PlayerController::clearQueue() {
    stop();
    queue_.clear();
    navigator_.reset();
    currentUid_ = 0;
    expectUid_ = 0;
    updateMetaFor(nullptr);
}

// ---------------------------------------------------------------- playlists

} // namespace cadence
