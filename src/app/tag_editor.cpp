#include "tag_editor.hpp"

#include "logging.hpp"

#include <QDeadlineTimer>
#include <QMetaObject>
#include <QThread>
#include <QtConcurrent>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <utility>

namespace fs = std::filesystem;

namespace cadence {

namespace {

/// Bounded wait: QFuture has no timed wait, so poll `isRunning()` until the deadline.
template <typename T>
void waitBounded(QFuture<T>& future, int timeoutMs) {
    if (!future.isRunning())
        return;
    QDeadlineTimer deadline(timeoutMs);
    while (future.isRunning() && !deadline.hasExpired())
        QThread::msleep(5);
}

template <typename T>
void mergeField(std::optional<T>& acc, const T& value, bool& first) {
    if (first) {
        acc = value;
        first = false;
    } else if (acc && *acc != value) {
        acc.reset(); // mixed
    }
}

QString tagErrorText(TagWriteErrorCode code, const std::string& detail) {
    QString where = QString::fromStdString(detail);
    switch (code) {
    case TagWriteErrorCode::NotFound:
        return TagEditor::tr("Datei nicht gefunden: %1").arg(where);
    case TagWriteErrorCode::OpenFailed:
        return TagEditor::tr("Datei kann nicht geöffnet werden: %1").arg(where);
    case TagWriteErrorCode::TempFailed:
        return TagEditor::tr("Temporäre Datei kann nicht angelegt werden: %1").arg(where);
    case TagWriteErrorCode::CoverFailed:
        return TagEditor::tr("Cover konnte nicht geschrieben werden: %1").arg(where);
    case TagWriteErrorCode::SaveFailed:
        return TagEditor::tr("Speichern fehlgeschlagen: %1").arg(where);
    }
    return where;
}

/// Builds the field set from the QML map. Missing or null values mean "leave unchanged".
TagEditFields fieldsFromMap(const QVariantMap& fields, const QString& coverPath, bool coverRemove) {
    TagEditFields edit;
    auto takeStr = [&](const char* key, std::optional<std::string>& target) {
        const auto name = QString::fromUtf8(key);
        if (!fields.contains(name))
            return;
        const QVariant v = fields.value(name);
        if (!v.isValid() || v.isNull())
            return;
        target = v.toString().toStdString();
    };
    auto takeInt = [&](const char* key, std::optional<int>& target) {
        const auto name = QString::fromUtf8(key);
        if (!fields.contains(name))
            return;
        const QVariant v = fields.value(name);
        if (!v.isValid() || v.isNull())
            return;
        target = v.toInt();
    };
    takeStr("title", edit.title);
    takeStr("artist", edit.artist);
    takeStr("album", edit.album);
    takeStr("albumArtist", edit.albumArtist);
    takeStr("genre", edit.genre);
    takeStr("comment", edit.comment);
    takeInt("year", edit.year);
    takeInt("track", edit.track);
    takeInt("disc", edit.disc);

    if (coverRemove)
        edit.coverAction = TagEditFields::CoverAction::Remove;
    (void)coverPath; // loaded in the worker, never on the UI thread
    return edit;
}

constexpr std::uintmax_t kMaxCoverBytes = 16ull * 1024ull * 1024ull;

std::string coverMimeFor(const fs::path& file, const std::vector<unsigned char>& bytes) {
    const auto has = [&](std::initializer_list<unsigned char> sig, std::size_t at = 0) {
        if (bytes.size() < at + sig.size())
            return false;
        std::size_t i = at;
        for (const unsigned char b : sig)
            if (bytes[i++] != b)
                return false;
        return true;
    };
    if (has({0x89, 'P', 'N', 'G'}))
        return "image/png";
    if (has({0xFF, 0xD8, 0xFF}))
        return "image/jpeg";
    if (has({'G', 'I', 'F', '8'}))
        return "image/gif";
    if (has({'R', 'I', 'F', 'F'}) && has({'W', 'E', 'B', 'P'}, 8))
        return "image/webp";
    if (has({'B', 'M'}))
        return "image/bmp";
    const auto ext = file.extension().string();
    if (ext == ".png" || ext == ".PNG")
        return "image/png";
    if (ext == ".webp" || ext == ".WEBP" || ext == ".WebP")
        return "image/webp";
    if (ext == ".gif" || ext == ".GIF")
        return "image/gif";
    return "image/jpeg";
}

} // namespace

TagEditor::TagEditor(QObject* parent) : QObject(parent) {
    sink_->self = this;
    connect(&loadWatcher_, &QFutureWatcher<QVariantMap>::finished, this, &TagEditor::onLoadFinished);
    connect(&saveWatcher_, &QFutureWatcher<SaveResult>::finished, this, &TagEditor::onSaveFinished);
}

TagEditor::~TagEditor() {
    // Stop waiting after 10 s: clear the sink first so a still-running worker can no longer touch
    // this object. Its future then finishes in the thread pool without any callback into here.
    {
        std::lock_guard lock(sink_->mutex);
        sink_->self = nullptr;
    }
    constexpr int kShutdownTimeoutMs = 10'000;
    auto loadFuture = loadWatcher_.future();
    waitBounded(loadFuture, kShutdownTimeoutMs);
    auto saveFuture = saveWatcher_.future();
    waitBounded(saveFuture, kShutdownTimeoutMs);
}

void TagEditor::setBusy(bool busy) {
    if (busy_ == busy)
        return;
    busy_ = busy;
    emit busyChanged();
}

void TagEditor::loadFields(const QStringList& paths, int requestId) {
    auto emptyResult = [requestId] {
        QVariantMap out;
        out.insert(QStringLiteral("count"), 0);
        out.insert(QStringLiteral("requestId"), requestId);
        return out;
    };
    if (paths.isEmpty()) {
        emit fieldsLoaded(emptyResult());
        return;
    }
    if (busy_) {
        // Never leave a freshly opened dialog on "Lade …" forever.
        emit fieldsLoaded(emptyResult());
        return;
    }
    setBusy(true);
    loadWatcher_.setFuture(QtConcurrent::run([paths, requestId] {
        auto map = loadFieldsSync(paths);
        map.insert(QStringLiteral("requestId"), requestId);
        return map;
    }));
}

void TagEditor::saveFields(const QStringList& paths, const QVariantMap& fields, const QString& coverPath,
                           bool coverRemove) {
    if (busy_) {
        emit saveFinished(false, 0, tr("Eine Tag-Aktion läuft bereits"));
        return;
    }
    if (paths.isEmpty()) {
        emit saveFinished(false, 0, tr("Keine Dateien ausgewählt"));
        return;
    }
    if (!coverPath.isEmpty()) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(coverPath.toStdString(), ec)) {
            emit saveFinished(false, 0, tr("Cover-Datei nicht gefunden"));
            return;
        }
    }
    setBusy(true);
    const TagEditFields edit = fieldsFromMap(fields, coverPath, coverRemove);
    saveWatcher_.setFuture(QtConcurrent::run([paths, edit, coverPath, coverRemove, sink = sink_]() mutable {
        TagEditFields work = edit;
        if (!coverRemove && !coverPath.isEmpty()) {
            const fs::path img(coverPath.toStdString());
            std::error_code ec;
            const auto size = fs::file_size(img, ec);
            SaveResult failed;
            if (ec || size == 0 || size > kMaxCoverBytes) {
                failed.failed = static_cast<int>(paths.size());
                failed.lastError = TagEditor::tr("Cover-Datei ist zu groß oder nicht lesbar");
                return failed;
            }
            std::ifstream in(img, std::ios::binary);
            if (!in) {
                failed.failed = static_cast<int>(paths.size());
                failed.lastError = TagEditor::tr("Cover-Datei nicht gefunden");
                return failed;
            }
            work.coverBytes.assign(std::istreambuf_iterator<char>(in), {});
            if (work.coverBytes.empty()) {
                failed.failed = static_cast<int>(paths.size());
                failed.lastError = TagEditor::tr("Cover-Datei ist leer oder nicht lesbar");
                return failed;
            }
            work.coverMime = coverMimeFor(img, work.coverBytes);
            work.coverAction = TagEditFields::CoverAction::Replace;
        }
        return saveFieldsSync(paths, work, sink);
    }));
}

void TagEditor::onLoadFinished() {
    const QVariantMap map = loadWatcher_.result();
    setBusy(false);
    emit fieldsLoaded(map);
}

void TagEditor::onSaveFinished() {
    SaveResult result = saveWatcher_.result();
    for (const auto& rec : result.records)
        emit recordWritten(rec);
    const bool ok = result.failed == 0;
    setBusy(false);
    emit saveFinished(ok, result.written, result.lastError);
}

QVariantMap TagEditor::loadFieldsSync(const QStringList& paths) {
    std::optional<std::string> title, artist, album, albumArtist, genre, comment;
    std::optional<int> year, track, disc;
    bool fTitle = true, fArtist = true, fAlbum = true, fAlbumArtist = true, fGenre = true;
    bool fComment = true, fYear = true, fTrack = true, fDisc = true;

    for (const QString& qp : paths) {
        auto rec = readTrackRecord(qp.toStdString());
        if (!rec)
            continue;
        mergeField(title, rec->title, fTitle);
        mergeField(artist, rec->artist, fArtist);
        mergeField(album, rec->album, fAlbum);
        mergeField(albumArtist, rec->albumArtist, fAlbumArtist);
        mergeField(genre, rec->genre, fGenre);
        mergeField(comment, rec->comment, fComment);
        mergeField(year, rec->year, fYear);
        mergeField(track, rec->track, fTrack);
        mergeField(disc, rec->disc, fDisc);
    }

    QVariantMap out;
    auto putStr = [&](const char* key, const std::optional<std::string>& v) {
        out.insert(QString::fromUtf8(key), v ? QVariant(QString::fromStdString(*v)) : QVariant());
    };
    auto putInt = [&](const char* key, const std::optional<int>& v) {
        out.insert(QString::fromUtf8(key), v ? QVariant(*v) : QVariant());
    };
    putStr("title", title);
    putStr("artist", artist);
    putStr("album", album);
    putStr("albumArtist", albumArtist);
    putStr("genre", genre);
    putStr("comment", comment);
    putInt("year", year);
    putInt("track", track);
    putInt("disc", disc);
    out.insert(QStringLiteral("count"), paths.size());
    return out;
}

TagEditor::SaveResult TagEditor::saveFieldsSync(const QStringList& paths, const TagEditFields& edit,
                                                const std::shared_ptr<ProgressSink>& sink) {
    SaveResult result;
    const int total = static_cast<int>(paths.size());
    int done = 0;
    for (const QString& qp : paths) {
        const auto path = qp.toStdString();
        auto written = writeTrackTags(path, edit);
        if (!written) {
            ++result.failed;
            result.lastError = tagErrorText(written.error().code, written.error().detail);
            logf(LogLevel::Warning, "tag write failed for {}: {}", path, result.lastError.toStdString());
        } else {
            ++result.written;
            if (auto rec = readTrackRecord(path))
                result.records.push_back(std::move(*rec));
        }
        ++done;
        {
            // Hold the mutex across the post: the destructor clears `self` under this lock, so
            // it can never observe a pointer that is being torn down.
            std::lock_guard lock(sink->mutex);
            if (TagEditor* self = sink->self) {
                QMetaObject::invokeMethod(
                    self, [self, done, total] { emit self->saveProgress(done, total); },
                    Qt::QueuedConnection);
            }
        }
    }
    return result;
}

} // namespace cadence
