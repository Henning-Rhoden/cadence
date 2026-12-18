#pragma once

#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <deque>
#include <string>

namespace cadence {

/// Recursive folder watcher for library roots.
///
/// QFileSystemWatcher is not recursive, so a root's directory tree is collected on a worker
/// thread and the resulting paths are registered on the UI thread. Directory changes are
/// debounced and reported as the nearest library root that contains them.
class LibraryWatcher : public QObject {
    Q_OBJECT

  public:
    static constexpr int kMaxWatchDirs = 10000;

    explicit LibraryWatcher(QObject* parent = nullptr);

    void setRoots(const QStringList& roots);
    /// Registers watches for `root` and its subdirectories off the UI thread.
    void watchRootAsync(const std::string& root);
    /// Adds a batch of directories to the watcher (used while a scan walks the tree).
    void addWatches(const QStringList& dirs);
    /// Removes every watch at or below `root`.
    void removeRoot(const std::string& root);
    /// Lists `root` and all its subdirectories (bounded by kMaxWatchDirs). Thread-safe helper.
    [[nodiscard]] static QStringList collectWatchDirs(const std::string& root);

  signals:
    /// Debounced: a watched directory under `root` changed.
    void rootChanged(const QString& root);

  private:
    QFileSystemWatcher watcher_;
    QTimer debounce_;
    QFutureWatcher<QStringList> future_;
    std::deque<std::string> pendingRoots_;
    QStringList pendingRootPaths_;
    QStringList roots_;
};

} // namespace cadence
