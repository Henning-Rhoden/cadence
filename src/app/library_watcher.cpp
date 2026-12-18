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
        if (pendingRootPath_.isEmpty())
            return;
        const QString root = std::exchange(pendingRootPath_, {});
        emit rootChanged(root);
    });
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, [this](const QString& path) {
        // Register the changed directory and any newly created direct children.
        // Full recursive walks only happen in watchRootAsync() when a root is first added.
        if (!watcher_.directories().contains(path))
            watcher_.addPath(path);
        std::error_code ec;
        for (const auto& entry :
             fs::directory_iterator(path.toStdString(), fs::directory_options::skip_permission_denied, ec)) {
            std::error_code sec;
            if (!entry.is_directory(sec))
                continue;
            const QString child = QString::fromStdString(entry.path().string());
            if (!watcher_.directories().contains(child))
                watcher_.addPath(child);
        }
        // Rescan from the nearest library root that contains this path.
        QString root = QString::fromStdString(normalizedDir(path.toStdString()));
        for (const auto& r : roots_) {
            const auto rootStd = r.toStdString();
            if (root.toStdString() == rootStd || root.toStdString().starts_with(rootStd + "/")) {
                root = r;
                break;
            }
        }
        pendingRootPath_ = root;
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
