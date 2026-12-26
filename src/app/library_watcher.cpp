#include "library_watcher.hpp"

#include "logging.hpp"

#include <QSet>
#include <QtConcurrent>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace fs = std::filesystem;

namespace cadence {

namespace {
std::string normalizedDir(const std::string& path) {
    std::error_code ec;
    const auto abs = fs::absolute(fs::path(path), ec);
    if (ec)
        return path;
    return abs.lexically_normal().string();
}
} // namespace

LibraryWatcher::LibraryWatcher(QObject* parent) : QObject(parent), debounce_(this) {
    debounce_.setSingleShot(true);
    debounce_.setInterval(1500);
    connect(&debounce_, &QTimer::timeout, this, [this] {
        const QStringList roots = std::exchange(pendingRootPaths_, {});
        for (const QString& root : roots)
            emit rootChanged(root);
    });
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, [this](const QString& path) {
        // Register the changed directory and any newly created direct children.
        // Full recursive walks only happen in watchRootAsync() when a root is first added.
        if (watcher_.directories().size() < static_cast<qsizetype>(kMaxWatchDirs) &&
            !watcher_.directories().contains(path))
            watcher_.addPath(path);
        // Register newly created subdirectories recursively, bounded by kMaxWatchDirs.
        QStringList newDirs;
        QStringList queue{path};
        std::error_code ec;
        while (!queue.isEmpty() && newDirs.size() < static_cast<qsizetype>(kMaxWatchDirs)) {
            const QString dir = queue.takeFirst();
            for (const auto& entry : fs::directory_iterator(
                     dir.toStdString(), fs::directory_options::skip_permission_denied, ec)) {
                std::error_code sec;
                if (!entry.is_directory(sec))
                    continue;
                const QString child = QString::fromStdString(entry.path().string());
                if (!watcher_.directories().contains(child) && !newDirs.contains(child)) {
                    newDirs << child;
                    queue << child;
                }
            }
        }
        addWatches(newDirs);
        // Rescan from the nearest library root that contains this path.
        const QString changed = QString::fromStdString(normalizedDir(path.toStdString()));
        QString root;
        for (const auto& r : roots_) {
            const auto rootStd = normalizedDir(r.toStdString());
            const bool matches = changed.toStdString() == rootStd ||
                                 (rootStd == "/" ? changed.startsWith(u'/')
                                                 : changed.toStdString().starts_with(rootStd + "/"));
            if (matches) {
                root = r;
                break;
            }
        }
        if (root.isEmpty())
            root = changed;
        if (!pendingRootPaths_.contains(root))
            pendingRootPaths_ << root;
        debounce_.start();
    });
    connect(&future_, &QFutureWatcher<QStringList>::finished, this, [this] {
        addWatches(future_.result());
        if (!pendingRoots_.empty()) {
            const auto next = std::move(pendingRoots_.front());
            pendingRoots_.pop_front();
            watchRootAsync(next);
        }
    });
}

void LibraryWatcher::setRoots(const QStringList& roots) {
    roots_ = roots;
}

void LibraryWatcher::watchRootAsync(const std::string& root) {
    if (root.empty())
        return;
    if (future_.isRunning()) {
        pendingRoots_.push_back(root);
        return;
    }
    future_.setFuture(QtConcurrent::run([root] { return collectWatchDirs(root); }));
}

void LibraryWatcher::addWatches(const QStringList& dirs) {
    if (dirs.isEmpty())
        return;
    QSet<QString> existing;
    for (const QString& p : watcher_.directories())
        existing.insert(p);
    int added = 0;
    for (const QString& path : dirs) {
        if (existing.contains(path))
            continue;
        // A root removed while its directory list was still being collected must not get
        // its watches re-added when the worker finishes. With no roots set yet, keep the old
        // behaviour for direct LibraryWatcher callers.
        if (!roots_.isEmpty()) {
            const auto normalized = normalizedDir(path.toStdString());
            const bool underRoot = std::ranges::any_of(roots_, [&](const QString& root) {
                const auto rootStd = normalizedDir(root.toStdString());
                return normalized == rootStd ||
                       (rootStd == "/" ? normalized.starts_with('/') : normalized.starts_with(rootStd + "/"));
            });
            if (!underRoot)
                continue;
        }
        if (existing.size() >= kMaxWatchDirs)
            break;
        if (watcher_.addPath(path)) {
            existing.insert(path);
            ++added;
        }
    }
    if (added > 0 && existing.size() >= kMaxWatchDirs)
        logf(LogLevel::Warning, "watcher limit ({} directories) reached; deeper changes may be missed",
             kMaxWatchDirs);
}

void LibraryWatcher::removeRoot(const std::string& root) {
    const QString rootQ = QString::fromStdString(root);
    const QString prefix = rootQ.endsWith(u'/') ? rootQ : rootQ + u'/';
    const auto watched = watcher_.directories();
    for (const QString& p : watched) {
        if (p == rootQ || p.startsWith(prefix))
            watcher_.removePath(p);
    }
}

QStringList LibraryWatcher::collectWatchDirs(const std::string& root) {
    QStringList dirs;
    std::error_code ec;
    const fs::path rootPath(root);
    if (!fs::is_directory(rootPath, ec))
        return dirs;
    dirs << QString::fromStdString(root);
    try {
        for (auto it = fs::recursive_directory_iterator(rootPath,
                                                        fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); ++it) {
            if (dirs.size() >= kMaxWatchDirs) {
                logf(LogLevel::Warning,
                     "watcher limit ({} directories) reached under {}; deeper changes may be missed",
                     kMaxWatchDirs, root);
                break;
            }
            std::error_code sec;
            if (it->is_directory(sec))
                dirs << QString::fromStdString(it->path().string());
        }
    } catch (const std::exception& e) {
        logf(LogLevel::Warning, "recursive watch failed under {}: {}", root, e.what());
    }
    return dirs;
}

} // namespace cadence
