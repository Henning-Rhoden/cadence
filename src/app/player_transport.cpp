#include "player_controller.hpp"

#include "engine_errors.hpp"

#include "logging.hpp"

#include <QDateTime>
#include <QUrl>
#include <QtConcurrent>

#include <algorithm>

namespace cadence {

void PlayerController::tick() {
    handleEvents();
    Snapshot s = engine_.snapshot();

    if (expectUid_ != 0) {
        // Confirmed, or the load was lost / the engine never confirmed it: resynchronise instead
        // of freezing the UI on a load that will never arrive.
        const bool confirmed = s.track == expectUid_;
        const bool timedOut = expectTimer_.isValid() && expectTimer_.elapsed() > 3000;
        if (confirmed) {
            expectUid_ = 0;
            restorePending_ = false;
            expectTimer_.invalidate();
            if (currentIsLiveStream())
                streamStableTimer_.restart();
        } else if (timedOut) {
            // The engine never confirmed the load. Do not leave the UI on a track that is not
            // playing: clear the optimistic state instead of freezing on stale metadata.
            logf(LogLevel::Warning, "engine did not confirm uid {} within 3 s", expectUid_);
            expectUid_ = 0;
            restorePending_ = false;
            expectTimer_.invalidate();
            if (s.track == 0) {
                currentUid_ = 0;
                snap_.state = PlayState::Stopped;
                snap_.positionMs = 0;
                updateMetaFor(nullptr);
            }
        }
    } else if (s.track != 0 && s.track != currentUid_) {
        onTrackAdvanced(s.track); // gapless transition happened inside the engine
    }

    if (seekGuard_.isValid() && seekGuard_.elapsed() < 400)
        s.positionMs = pendingSeekMs_;
    if (s.durationMs > 0)
        s.positionMs = std::min<std::int64_t>(s.positionMs, s.durationMs);

    const bool stateCh = s.state != snap_.state;
    const bool posCh = s.positionMs != snap_.positionMs;
    const bool durCh = s.durationMs != snap_.durationMs;
    const qreal prevLevel = level_;
    level_ = std::max<qreal>(static_cast<qreal>(s.level), level_ * 0.86);
    if (s.state != PlayState::Playing)
        level_ *= 0.8;
    if (level_ < 0.002)
        level_ = 0;
    const bool levelCh = std::abs(level_ - prevLevel) > 0.004;
    // Visualizer bands: only touch the QML side when a value actually moved, so a paused or
    // silent player does not re-evaluate the spectrum bindings 60 times per second.
    bool spectrumCh = spectrum_.isEmpty();
    for (int i = 0; i < kSpectrumBands; ++i) {
        const float v = s.spectrum[static_cast<std::size_t>(i)];
        if (std::abs(v - spectrumPrev_[static_cast<std::size_t>(i)]) > 0.01F)
            spectrumCh = true;
        spectrumPrev_[static_cast<std::size_t>(i)] = v;
    }
    if (spectrumCh) {
        QVariantList bands;
        bands.reserve(kSpectrumBands);
        for (const float v : s.spectrum)
            bands.append(static_cast<double>(v));
        spectrum_ = std::move(bands);
    }
    const qreal prevRg = appliedRgDb_;
    appliedRgDb_ = static_cast<qreal>(s.appliedRgDb);
    const bool rgCh = std::abs(appliedRgDb_ - prevRg) > 0.05;
    snap_ = s;
    // A live stream that stayed connected for a while earns a fresh retry budget.
    if (currentIsLiveStream() && snap_.state == PlayState::Playing && streamStableTimer_.isValid() &&
        streamStableTimer_.elapsed() >= kStreamStableMs) {
        streamReconnectAttempts_ = 0;
        streamStableTimer_.invalidate();
    }
    // Count the play as soon as half of the track was heard, even if the listener pauses
    // afterwards and closes the app before a title change or stop.
    maybeRecordPlay();
    if (snap_.state == PlayState::Playing || snap_.state == PlayState::Paused)
        updatePodcastProgress(false);
    // Periodic crash protection: a hard kill should not lose more than a few seconds of position.
    if (snap_.state == PlayState::Playing && snap_.positionMs > 0 && (snap_.positionMs % 10000) < 20)
        schedulePositionSave();
    if (stateCh)
        emit stateChanged();
    if (posCh)
        emit positionChanged();
    if (durCh)
        emit durationChanged();
    if (levelCh)
        emit levelChanged();
    if (spectrumCh)
        emit spectrumChanged();
    if (rgCh)
        emit replayGainChanged();

    const int interval =
        snap_.state == PlayState::Playing ? 16 : (snap_.state == PlayState::Paused ? 50 : 250);
    if (timer_.interval() != interval)
        timer_.setInterval(interval);
}

void PlayerController::applySeek() {
    if (!seekPending_)
        return;
    seekPending_ = false;
    engine_.seekMs(pendingSeekMs_);
    seekGuard_.start();
    emit seeked(pendingSeekMs_ * 1000);
}

void PlayerController::handleEvents() {
    while (auto ev = engine_.pollEvent()) {
        switch (ev->kind) {
        case EngineEvent::Kind::Error: {
            const bool liveStream = currentIsLiveStream();
            if (!liveStream)
                emit notify(describeEngineError(ev->code, QString::fromStdString(ev->detail)));
            // Device / flush errors use track 0 and must not abort an in-flight load.
            // Skip only when the track we just asked the engine to open cannot be decoded.
            if (ev->track != 0 && ev->track == expectUid_) {
                expectUid_ = 0;
                expectTimer_.invalidate();
                if (liveStream) {
                    // Retry instead of advancing to the next queue entry.
                    handleLiveStreamLost();
                    break;
                }
                if (restorePending_) {
                    // A restored session stays paused when its file is missing; never start
                    // playing the next track just because the app was opened.
                    restorePending_ = false;
                    break;
                }
                navigator_.markPlayed(ev->track);
                if (const int row = computeNext(); row >= 0)
                    loadIndex(row, true);
            }
            break;
        }
        case EngineEvent::Kind::QueueEnded:
            onQueueEnded();
            break;
        }
    }
}

// ------------------------------------------------------------ track changes
void PlayerController::applyReplayGainFrom(const TrackRecord* rec) {
    if (!rec) {
        engine_.setTrackReplayGain(kRgMissing, kRgMissing, kRgMissing, kRgMissing);
        return;
    }
    engine_.setTrackReplayGain(rec->rgTrackGain, rec->rgTrackPeak, rec->rgAlbumGain, rec->rgAlbumPeak);
}

void PlayerController::updateMetaFor(const TrackRecord* rec) {
    podcastBucket_ = -1;
    title_ = rec ? QString::fromStdString(rec->title) : QString();
    artist_ = rec ? QString::fromStdString(rec->artist) : QString();
    album_ = rec ? QString::fromStdString(rec->album) : QString();
    path_ = rec ? QString::fromStdString(rec->path) : QString();
    coverSource_ = rec ? QStringLiteral("image://cover/") + QString::fromUtf8(QUrl::toPercentEncoding(path_))
                       : QString();
    fallbackDuration_ = rec ? rec->durationMs : 0;
    currentRating_ = rec ? rec->rating : 0;
    playCounted_ = false;
    playCountAttempted_ = false;
    applyReplayGainFrom(rec);
    lyrics_.setTrack(title_, artist_, album_, fallbackDuration_, path_);
    scrobbler_.setTrack(title_, artist_, album_);
    emit trackChanged();
    emit durationChanged();
}

void PlayerController::updatePodcastProgress(bool finalize) {
    // Live radio streams are not podcast episodes: storing their running time as a resume
    // position would put them into the podcast progress store and evict real episodes.
    if (currentIsLiveStream())
        return;
    if (path_.isEmpty() || !(path_.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
                             path_.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)))
        return;
    const qint64 pos = snap_.positionMs;
    const qint64 bucket = pos >= 0 ? pos / 5000 : -1;
    if (!finalize && bucket == podcastBucket_)
        return;
    podcastBucket_ = bucket;
    podcasts_.recordProgress(path_, pos, durationMs());
}

void PlayerController::maybeRecordPlay() {
    if (currentIsLiveStream())
        return;
    if (playCounted_ || playCountAttempted_ || path_.isEmpty() || durationMs() <= 0)
        return;
    // Count a play once the listener has heard at least half the track.
    if (snap_.positionMs * 2 < durationMs())
        return;
    LibraryDb* database = db();
    if (!database)
        return;
    // A single attempt per track is enough: streams and non-library paths never get a row and
    // must not retry the UPDATE on every status tick.
    playCountAttempted_ = true;
    const auto path = path_.toStdString();
    const auto nowMs = static_cast<std::int64_t>(QDateTime::currentMSecsSinceEpoch());
    if (database->incrementPlayCount(path, nowMs)) {
        playCounted_ = true;
        scrobbler_.submitListen(title_, artist_, album_, durationMs());
    }
}

void PlayerController::finalizeCurrent() {
    maybeRecordPlay();
    updatePodcastProgress(true);
}

void PlayerController::onTrackAdvanced(TrackUid uid) {
    maybeRecordPlay();
    updatePodcastProgress(true);
    // A seek issued just before gapless advance must not be applied to the new track.
    seekPending_ = false;
    seekTimer_.stop();
    seekGuard_.invalidate();
    navigator_.noteChange(currentUid_, uid);
    currentUid_ = uid;
    queue_.setCurrentUid(uid);
    updateMetaFor(queue_.record(queue_.indexOfUid(uid)));
    preloadNext();
}

void PlayerController::onQueueEnded() {
    if (currentIsLiveStream()) {
        // A live stream ended or lost its connection: retry instead of rewinding it paused.
        handleLiveStreamLost();
        return;
    }
    maybeRecordPlay();
    updatePodcastProgress(true);
    const int cur = queue_.indexOfUid(currentUid_);
    if (repeat_ == 2 && cur >= 0) {
        loadIndex(cur, true, false);
        return;
    }
    const int nxt = computeNext();
    if (nxt >= 0) {
        loadIndex(nxt, true);
        return;
    }
    // really finished: rewind to the beginning of the last track, paused
    if (cur >= 0)
        loadIndex(cur, false, false);
    else {
        currentUid_ = 0;
        updateMetaFor(nullptr);
    }
    navigator_.reset();
}

int PlayerController::computeNext() {
    if (repeat_ == 2)
        return -1; // repeat-one is handled when the track ends
    return navigator_.nextRow(queue_.uids(), currentUid_, repeat_);
}

void PlayerController::preloadNext() {
    if (bulkLoading_ || currentUid_ == 0) {
        if (currentUid_ == 0)
            engine_.clearNext();
        return;
    }
    const auto uids = queue_.uids();
    const int n = static_cast<int>(uids.size());
    const int cur = queue_.indexOfUid(currentUid_);
    // keep the previously chosen shuffle target stable unless it became invalid
    const bool cachedOk = shuffle_ && nextRow_ >= 0 && nextRow_ < n && nextRow_ != cur &&
                          !navigator_.hasPlayed(uids[static_cast<std::size_t>(nextRow_)]);
    if (!cachedOk)
        nextRow_ = navigator_.nextRow(uids, currentUid_, repeat_);
    if (const auto* rec = queue_.record(nextRow_);
        rec && queue_.uidAt(nextRow_) != currentUid_ && queue_.uidAt(nextRow_) != 0)
        engine_.setNext(queue_.uidAt(nextRow_), rec->path);
    else
        engine_.clearNext();
    emit upNextChanged();
}

void PlayerController::loadIndex(int row, bool autoplay, bool recordHistory, qint64 startMs) {
    const auto* rec = queue_.record(row);
    if (!rec)
        return;
    const bool liveStream = rec->liveStream;
    streamReconnectTimer_.stop();
    if (!liveStream) {
        streamReconnectAttempts_ = 0;
        streamStableTimer_.invalidate();
    }
    const TrackUid uid = queue_.uidAt(row);
    // Count a play when the user leaves the current track after listening to ≥ 50 %.
    if (currentUid_ != 0 && currentUid_ != uid) {
        maybeRecordPlay();
        updatePodcastProgress(true);
    }
    // Podcast episode URLs resume at the stored position; live radio streams never do.
    qint64 resume = startMs;
    if (resume <= 0 && !liveStream && (rec->path.starts_with("http://") || rec->path.starts_with("https://")))
        resume = podcasts_.resumePositionFor(QString::fromStdString(rec->path));
    if (resume < 0)
        resume = 0;
    if (recordHistory)
        navigator_.noteChange(currentUid_, uid);
    else
        navigator_.markPlayed(uid);
    currentUid_ = uid;
    expectUid_ = uid;
    restorePending_ = false;
    expectTimer_.start();
    queue_.setCurrentUid(uid);
    snap_.positionMs = resume;
    snap_.durationMs = rec->durationMs;
    updateMetaFor(rec);
    nextRow_ = -1;
    seekPending_ = false;
    seekTimer_.stop();
    seekGuard_.invalidate();
    engine_.load(uid, rec->path, autoplay, resume);
    if (resume > 0)
        emit positionChanged();
    preloadNext();
}

// ---------------------------------------------------------------- transport
void PlayerController::togglePlay() {
    if (snap_.state == PlayState::Playing)
        pause();
    else
        play();
}

void PlayerController::play() {
    if (snap_.state == PlayState::Paused) {
        engine_.play();
        return;
    }
    if (snap_.state == PlayState::Playing)
        return;
    // Stopped: the engine dropped its decoder, so a bare CmdPlay would be a no-op.
    int row = currentUid_ != 0 ? queue_.indexOfUid(currentUid_) : -1;
    if (row < 0 && queue_.count() > 0)
        row = 0;
    if (row >= 0) {
        if (const auto* rec = queue_.record(row); rec && rec->liveStream) {
            streamReconnectAttempts_ = 0;
            streamStableTimer_.invalidate();
        }
        loadIndex(row, true, false);
    }
}

void PlayerController::pause() {
    engine_.pause();
    updatePodcastProgress(true);
}

void PlayerController::stop() {
    streamReconnectTimer_.stop();
    streamReconnectAttempts_ = 0;
    streamStableTimer_.invalidate();
    maybeRecordPlay();
    updatePodcastProgress(true);
    engine_.stop();
    // Do not let a still-pending load confirmation clear the retained track metadata after stop.
    expectUid_ = 0;
    restorePending_ = false;
    expectTimer_.invalidate();
    navigator_.clearPlayed();
    seekPending_ = false;
    seekTimer_.stop();
    seekGuard_.invalidate();
    snap_.state = PlayState::Stopped;
    snap_.positionMs = 0;
    emit stateChanged();
    emit positionChanged();
}

void PlayerController::next() {
    const int row = computeNext();
    if (row >= 0) {
        loadIndex(row, true);
    } else if (repeat_ == 2 && queue_.indexOfUid(currentUid_) >= 0) {
        loadIndex(queue_.indexOfUid(currentUid_), true, false);
    } else {
        stop();
    }
}

void PlayerController::previous() {
    if (snap_.positionMs > 3000 || currentUid_ == 0) {
        seekMs(0);
        return;
    }
    const int row = navigator_.previousRow(queue_.uids(), currentUid_, repeat_);
    if (row < 0) {
        seekMs(0);
        return;
    }
    loadIndex(row, true, false); // history was already popped by previousRow()
}

void PlayerController::seekFraction(qreal f) {
    const qreal clamped = std::clamp(f, 0.0, 1.0);
    seekMs(static_cast<qint64>(clamped * static_cast<qreal>(durationMs())));
}

void PlayerController::seekMs(qint64 ms) {
    if (currentUid_ == 0)
        return;
    const qint64 max = durationMs();
    pendingSeekMs_ = std::clamp<qint64>(ms, 0, max > 0 ? max : std::max<qint64>(0, ms));
    snap_.positionMs = pendingSeekMs_; // optimistic update: slider feels instant
    emit positionChanged();
    seekPending_ = true;
    if (!seekTimer_.isActive())
        seekTimer_.start();
}

void PlayerController::setVolume(qreal v) {
    v = std::clamp(v, 0.0, 1.0);
    if (qFuzzyCompare(v, volume_))
        return;
    volume_ = v;
    engine_.setVolume(static_cast<float>(v));
    if (muted_ && v > 0)
        setMuted(false);
    emit volumeChanged();
    scheduleSettingsSave();
}

void PlayerController::setMuted(bool m) {
    if (m == muted_)
        return;
    muted_ = m;
    engine_.setMuted(m);
    emit mutedChanged();
    scheduleSettingsSave();
}
void PlayerController::setShuffle(bool s) {
    if (s == shuffle_)
        return;
    shuffle_ = s;
    navigator_.setShuffle(s, currentUid_);
    nextRow_ = -1;
    emit shuffleChanged();
    emit upNextChanged();
    scheduleSettingsSave();
    preloadNext();
}

void PlayerController::setRepeatMode(int m) {
    m = std::clamp(m, 0, 2);
    if (m == repeat_)
        return;
    repeat_ = m;
    nextRow_ = -1;
    emit repeatModeChanged();
    emit upNextChanged();
    scheduleSettingsSave();
    preloadNext();
}

// ------------------------------------------------------------------ devices
void PlayerController::playQueueIndex(int row) {
    loadIndex(row, true);
}

void PlayerController::playLibraryRow(int row) {
    const auto* rec = library_.record(row);
    if (!rec)
        return;
    requestLibraryPlay(LibraryPlayAction::PlayRow, rec->path);
}

void PlayerController::playLibraryFolder(const QString& folder) {
    if (folder.isEmpty())
        return;
    library_.enterFolder(folder);
    requestLibraryPlay(LibraryPlayAction::PlayFolder, {});
}

void PlayerController::requestLibraryPlay(LibraryPlayAction action, std::string startPath) {
    pendingLibraryPlay_ = LibraryPlayRequest{action, std::move(startPath)};
    if (libraryPlayActive_)
        return; // the running query picks up the newest request when it finishes
    launchLibraryPlay();
}

void PlayerController::launchLibraryPlay() {
    if (!pendingLibraryPlay_)
        return;
    const LibraryPlayRequest request = std::move(*pendingLibraryPlay_);
    pendingLibraryPlay_.reset();
    const auto snapshot = library_.querySnapshot();
    if (snapshot.kind == LibraryModel::QuerySnapshot::Kind::None) {
        applyLibraryPlay({}, request);
        return;
    }
    libraryPlayRequest_ = request;
    libraryPlayActive_ = true;
    // The query runs on a worker connection; only the plain snapshot is captured, never `this`.
    libraryPlayWatcher_.setFuture(QtConcurrent::run(
        [dbFile = library_.databaseFile(), snapshot] { return LibraryModel::runQuery(dbFile, snapshot); }));
}

void PlayerController::applyLibraryPlay(const std::vector<TrackRecord>& rows,
                                        const LibraryPlayRequest& request) {
    if (request.action == LibraryPlayAction::Enqueue) {
        if (rows.empty())
            return;
        bulkLoading_ = true;
        queue_.appendBatch(rows);
        bulkLoading_ = false;
        preloadNext();
        emit notify(tr("%1 Titel zur Warteschlange hinzugefügt").arg(static_cast<int>(rows.size())));
        return;
    }
    if (rows.empty()) {
        if (request.action == LibraryPlayAction::PlayFolder)
            emit notify(tr("Keine Titel im Ordner"));
        return;
    }
    finalizeCurrent();
    queue_.clear();
    currentUid_ = 0;
    navigator_.reset();
    bulkLoading_ = true;
    queue_.appendBatch(rows);
    bulkLoading_ = false;
    int start = 0;
    if (request.action == LibraryPlayAction::PlayRow) {
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (rows[i].path == request.startPath) {
                start = static_cast<int>(i);
                break;
            }
    }
    loadIndex(start, true, false);
}

bool PlayerController::makeStreamRecord(const QString& title, const QString& subtitle, const QString& url,
                                        bool live, TrackRecord& out) const {
    const QUrl u(url.trimmed());
    if (!u.isValid() || u.host().isEmpty() ||
        (u.scheme() != QLatin1String("http") && u.scheme() != QLatin1String("https")))
        return false;
    TrackRecord rec;
    // QUrl::toString() normalises the scheme to lower case, which the decoder's http(s) check
    // and the podcast progress lookup rely on.
    rec.path = u.toString().toStdString();
    rec.title = title.trimmed().toStdString();
    rec.artist = subtitle.trimmed().toStdString();
    rec.album = tr("Stream").toStdString();
    rec.liveStream = live;
    out = std::move(rec);
    return true;
}

void PlayerController::startStream(const QString& title, const QString& subtitle, const QString& url,
                                   bool live) {
    TrackRecord rec;
    if (!makeStreamRecord(title, subtitle, url, live, rec)) {
        emit notify(tr("Ungültige Stream-Adresse"));
        return;
    }
    finalizeCurrent();
    streamReconnectTimer_.stop();
    streamReconnectAttempts_ = 0;
    streamStableTimer_.invalidate();
    queue_.clear();
    currentUid_ = 0;
    navigator_.reset();
    queue_.append(rec);
    loadIndex(0, true, false);
    emit notify(tr("Stream: %1").arg(title));
}

void PlayerController::playStream(const QString& title, const QString& subtitle, const QString& url) {
    startStream(title, subtitle, url, /*live=*/false);
}

void PlayerController::playRadioStream(const QString& title, const QString& subtitle, const QString& url) {
    startStream(title, subtitle, url, /*live=*/true);
}

const TrackRecord* PlayerController::currentRecord() const {
    if (currentUid_ == 0)
        return nullptr;
    return queue_.record(queue_.indexOfUid(currentUid_));
}

bool PlayerController::currentIsLiveStream() const {
    const auto* rec = currentRecord();
    return rec && rec->liveStream;
}

void PlayerController::handleLiveStreamLost() {
    if (!currentIsLiveStream()) {
        stop();
        return;
    }
    if (streamReconnectAttempts_ >= kStreamRetries) {
        emit notify(tr("Stream nicht erreichbar"));
        stop();
        return;
    }
    ++streamReconnectAttempts_;
    emit notify(tr("Stream-Verbindung verloren – versuche erneut (%1/%2)")
                    .arg(streamReconnectAttempts_)
                    .arg(kStreamRetries));
    streamReconnectTimer_.start(kStreamRetryDelayMs);
}

void PlayerController::reconnectLiveStream() {
    if (!currentIsLiveStream())
        return;
    const int row = queue_.indexOfUid(currentUid_);
    if (row < 0) {
        stop();
        return;
    }
    loadIndex(row, true, false);
}
QString PlayerController::formatTime(qint64 ms) {
    const qint64 s = std::max<qint64>(0, ms) / 1000;
    const qint64 h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
    return h > 0 ? QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(sec, 2, 10, QChar('0'))
                 : QStringLiteral("%1:%2").arg(m).arg(sec, 2, 10, QChar('0'));
}
bool PlayerController::canGoNext() const {
    if (repeat_ == 2)
        return currentUid_ != 0;
    if (queue_.count() == 0)
        return false;
    if (repeat_ == 1)
        return true;
    const int cur = queue_.indexOfUid(currentUid_);
    if (!shuffle_)
        return cur >= 0 && cur + 1 < queue_.count();
    for (const auto uid : queue_.uids())
        if (uid != currentUid_ && !navigator_.hasPlayed(uid))
            return true;
    return false;
}

bool PlayerController::canGoPrevious() const {
    if (currentUid_ == 0)
        return false;
    if (snap_.positionMs > 3000)
        return true;
    if (navigator_.hasHistory())
        return true;
    return repeat_ == 1 || queue_.indexOfUid(currentUid_) > 0;
}

} // namespace cadence
