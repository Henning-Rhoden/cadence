#pragma once

#include "metadata.hpp"

#include <QFutureWatcher>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

#include <memory>
#include <mutex>
#include <vector>

namespace cadence {

/// Loads and writes file tags in the thread pool. The controller keeps the models and the
/// database in sync via `recordWritten`, so this class never touches a Qt model or SQLite.
class TagEditor : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

  public:
    explicit TagEditor(QObject* parent = nullptr);
    ~TagEditor() override;

    bool busy() const { return busy_; }

    /// Reads the current tags of `paths`. An empty list answers with an empty map immediately.
    /// Values that differ across the selection are null (QML shows "mixed").
    /// `requestId` is echoed in the result so the dialog can ignore results of an older request.
    Q_INVOKABLE void loadFields(const QStringList& paths, int requestId = 0);

    /// Writes the supplied fields to every path. Missing or null keys stay unchanged.
    /// `coverPath` embeds a local image, `coverRemove` strips embedded art.
    Q_INVOKABLE void saveFields(const QStringList& paths, const QVariantMap& fields,
                                const QString& coverPath = {}, bool coverRemove = false);

  signals:
    void fieldsLoaded(const QVariantMap& fields);
    /// 0 … total while a batch is running.
    void saveProgress(int done, int total);
    /// One record per successfully written file, emitted before saveFinished.
    void recordWritten(const cadence::TrackRecord& record);
    void saveFinished(bool ok, int written, const QString& error);
    void busyChanged();

  private:
    struct SaveResult {
        int failed = 0;
        int written = 0;
        QString lastError;
        std::vector<TrackRecord> records;
    };

    /// Shared with worker threads so a timed-out destructor can detach safely: the worker may
    /// only post progress while `self` is non-null, and the destructor clears it under the same
    /// mutex before it stops waiting.
    struct ProgressSink {
        std::mutex mutex;
        TagEditor* self = nullptr;
    };

    static QVariantMap loadFieldsSync(const QStringList& paths);
    static SaveResult saveFieldsSync(const QStringList& paths, const TagEditFields& edit,
                                     const std::shared_ptr<ProgressSink>& sink);
    void setBusy(bool busy);
    void onLoadFinished();
    void onSaveFinished();

    bool busy_ = false;
    std::shared_ptr<ProgressSink> sink_ = std::make_shared<ProgressSink>();
    QFutureWatcher<QVariantMap> loadWatcher_;
    QFutureWatcher<SaveResult> saveWatcher_;
};

} // namespace cadence
