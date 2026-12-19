#include "library_model.hpp"
#include "test_wav.hpp"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <QUrl>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <random>

using namespace cadence;
namespace fs = std::filesystem;

namespace {
QCoreApplication* ensureApp() {
    if (QCoreApplication::instance())
        return QCoreApplication::instance();
    static int argc = 1;
    static char arg0[] = "cadence_tests";
    static char* argv[] = {arg0, nullptr};
    qputenv("XDG_CONFIG_HOME", QByteArray("/tmp/cadence-test-config"));
    QCoreApplication::setOrganizationName(QStringLiteral("CadenceTest"));
    QCoreApplication::setApplicationName(QStringLiteral("CadenceTests"));
    return new QCoreApplication(argc, argv);
}

fs::path tempRoot(const char* tag) {
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return fs::temp_directory_path() /
           ("cadence_test_" + std::string(tag) + "_" + std::to_string(stamp) + "_" + std::to_string(rd()));
}

bool waitUntilIdle(LibraryModel& lib, int ms = 8000) {
    if (!lib.scanning())
        return true;
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    QObject::connect(&lib, &LibraryModel::scanningChanged, &lib, [&] {
        if (!lib.scanning())
            loop.quit();
    });
    loop.exec();
    return !lib.scanning();
}
} // namespace

TEST_CASE("LibraryWatcher collects nested directories and ignores directory symlink loops") {
    ensureApp();
    const auto root = tempRoot("watch");
    fs::create_directories(root / "a" / "b");
    std::error_code ec;
    fs::create_directory_symlink(root, root / "a" / "loop", ec);
    const auto dirs = LibraryWatcher::collectWatchDirs(root.string());
    const QString rootQ = QString::fromStdString(root.string());
    REQUIRE(dirs.contains(rootQ));
    REQUIRE(dirs.contains(rootQ + "/a"));
    REQUIRE(dirs.contains(rootQ + "/a/b"));
    REQUIRE(dirs.size() < 20);
    REQUIRE(LibraryWatcher::collectWatchDirs((root / "missing").string()).isEmpty());
    fs::remove_all(root, ec);
}

TEST_CASE("LibraryModel scan imports supported files and ignores directory symlink cycles") {
    ensureApp();
    const auto root = tempRoot("scan");
    fs::create_directories(root);
    test::writeDummyAudio(root, "song.wav");
    std::error_code ec;
    fs::create_directory_symlink(root, root / "loop", ec);
    const bool haveLink = !ec;
    const auto dbFile = root / "lib.db";
    LibraryModel lib(dbFile);
    lib.addRoot(QUrl::fromLocalFile(QString::fromStdString(root.string())));
    REQUIRE(waitUntilIdle(lib));
    REQUIRE(lib.totalCount() >= 1);
    if (haveLink)
        REQUIRE(lib.totalCount() < 50); // a cycle would keep inserting until timeout/OOM
    fs::remove_all(root, ec);
}

TEST_CASE("LibraryModel removeRoot accepts a raw path string with percent") {
    ensureApp();
    const auto root = tempRoot("100% Mix");
    fs::create_directories(root);
    test::writeDummyAudio(root, "t.wav");
    const auto dbFile = root / "lib.db";
    LibraryModel lib(dbFile);
    const auto qpath = QString::fromStdString(root.string());
    lib.addRoot(QUrl::fromLocalFile(qpath));
    REQUIRE(waitUntilIdle(lib));
    REQUIRE_FALSE(lib.roots().isEmpty());
    // QUrl(QString) is what QML used to pass; % must not become %25.
    lib.removeRoot(QUrl(qpath));
    REQUIRE(lib.roots().isEmpty());
    std::error_code ec;
    fs::remove_all(root, ec);
}

TEST_CASE("LibraryModel album drilldown is exact and follows disc/track order") {
    ensureApp();
    const auto root = tempRoot("drill");
    fs::create_directories(root);
    const auto dbFile = root / "lib.db";
    {
        auto db = LibraryDb::open(dbFile);
        REQUIRE(db.has_value());
        auto add = [&](const char* path, const char* title, int track, int disc, const char* album,
                       const char* albumArtist, const char* artist, const char* trackRoot) {
            TrackRecord t;
            t.path = path;
            t.title = title;
            t.artist = artist;
            t.album = album;
            t.albumArtist = albumArtist;
            t.track = track;
            t.disc = disc;
            t.durationMs = 1000;
            REQUIRE(db->upsert(t, 1, trackRoot) > 0);
        };
        add("/m/3.flac", "Third", 3, 1, "Shared", "The Band", "Guest", "/m");
        add("/m/1.flac", "First", 1, 1, "Shared", "The Band", "Guest", "/m");
        add("/m/2.flac", "Second", 2, 2, "Shared", "The Band", "Guest", "/m");
        add("/n/4.flac", "Other", 1, 1, "Shared", "The Band", "Guest", "/n");
    }
    LibraryModel lib(dbFile);
    lib.openAlbum("Shared", "The Band");
    REQUIRE(lib.drilldown());
    REQUIRE(lib.count() == 4);
    REQUIRE(lib.record(0)->title == "First");
    REQUIRE(lib.record(1)->title == "Other");
    REQUIRE(lib.record(2)->title == "Third");
    REQUIRE(lib.record(3)->title == "Second");
    REQUIRE(lib.allMatching().size() == 4);

    lib.setRootFilter("/m");
    REQUIRE(lib.count() == 3);
    REQUIRE(lib.allMatching().size() == 3);
    lib.closeDrilldown();
    REQUIRE_FALSE(lib.drilldown());
    REQUIRE(lib.totalCount() == 3);

    std::error_code ec;
    fs::remove_all(root, ec);
}

TEST_CASE("LibraryModel folder view browses folders and plays the subtree") {
    ensureApp();
    const auto root = tempRoot("folders");
    fs::create_directories(root / "sub" / "deep");
    const auto dbFile = root / "lib.db";
    const std::string base = root.string();
    {
        auto db = LibraryDb::open(dbFile);
        REQUIRE(db.has_value());
        REQUIRE(db->addRoot(base));
        auto add = [&](const std::string& path, const char* title) {
            TrackRecord t;
            t.path = path;
            t.title = title;
            t.artist = "A";
            t.durationMs = 1000;
            REQUIRE(db->upsert(t, 1, base) > 0);
        };
        add(base + "/a.flac", "Top");
        add(base + "/sub/b.flac", "Sub");
        add(base + "/sub/deep/c.flac", "Deep");
    }
    LibraryModel lib(dbFile);
    lib.setView(LibraryModel::Folders);
    REQUIRE(lib.folderPath().isEmpty());
    REQUIRE(lib.folderTitle() == QStringLiteral("Ordner"));
    // Top level: one folder card for the library root.
    REQUIRE(lib.count() == 1);
    REQUIRE(lib.record(0) == nullptr);
    REQUIRE(lib.data(lib.index(0), LibraryModel::GroupRole).toBool());
    REQUIRE(lib.data(lib.index(0), LibraryModel::CountRole).toInt() == 3);

    const QString rootQ = QString::fromStdString(base);
    lib.enterFolder(rootQ + "/sub");
    REQUIRE(lib.folderTitle() == QStringLiteral("sub"));
    // One subfolder card (deep) and one direct track (b.flac).
    REQUIRE(lib.count() == 2);
    REQUIRE(lib.data(lib.index(0), LibraryModel::TitleRole).toString() == QStringLiteral("deep"));
    REQUIRE(lib.data(lib.index(0), LibraryModel::GroupRole).toBool());
    REQUIRE(lib.data(lib.index(1), LibraryModel::TitleRole).toString() == QStringLiteral("Sub"));
    REQUIRE(lib.record(0) == nullptr);
    REQUIRE(lib.record(1) != nullptr);
    REQUIRE(lib.record(1)->path.ends_with("/sub/b.flac"));
    REQUIRE(lib.allMatching().size() == 2);
    REQUIRE(lib.loadedPaths().size() == 1);

    // Opening a folder card enters it.
    REQUIRE(lib.openFolderRow(0));
    REQUIRE(lib.folderPath() == rootQ + "/sub/deep");
    REQUIRE(lib.count() == 1);
    REQUIRE(lib.record(0)->title == "Deep");
    REQUIRE_FALSE(lib.openFolderRow(0));

    // Up goes to the parent, then the root, then back to the roots top level.
    lib.leaveFolder();
    REQUIRE(lib.folderPath() == rootQ + "/sub");
    lib.leaveFolder();
    REQUIRE(lib.folderPath() == rootQ);
    lib.leaveFolder();
    REQUIRE(lib.folderPath().isEmpty());

    // Removing a missing path changes nothing. Real removal touches only the library row.
    REQUIRE(lib.removePaths({rootQ + "/missing.flac"}) == 0);
    lib.setView(LibraryModel::Songs);
    REQUIRE(lib.count() == 3);
    REQUIRE(lib.removePaths({rootQ + "/a.flac"}) == 1);
    REQUIRE(lib.count() == 2);
    std::error_code ec;
    fs::remove_all(root, ec);
}

TEST_CASE("LibraryModel runQuery on a fresh connection matches allMatching") {
    ensureApp();
    const auto root = tempRoot("asyncquery");
    fs::create_directories(root / "sub");
    const auto dbFile = root / "lib.db";
    const std::string base = root.string();
    {
        auto db = LibraryDb::open(dbFile);
        REQUIRE(db.has_value());
        REQUIRE(db->addRoot(base));
        auto add = [&](const std::string& path, const char* title, const char* artist, const char* album,
                       const char* albumArtist) {
            TrackRecord t;
            t.path = path;
            t.title = title;
            t.artist = artist;
            t.album = album;
            t.albumArtist = albumArtist;
            t.durationMs = 1000;
            REQUIRE(db->upsert(t, 1, base) > 0);
        };
        add(base + "/a.flac", "Alpha", "One", "First", "Solo");
        add(base + "/sub/b.flac", "Beta", "Two", "Second", "Solo");
        add(base + "/sub/c.flac", "Gamma", "One", "Second", "Solo");
    }
    LibraryModel lib(dbFile);
    auto matchesAll = [&] {
        const auto direct = lib.allMatching();
        const auto worker = LibraryModel::runQuery(dbFile, lib.querySnapshot());
        REQUIRE(direct.size() == worker.size());
        for (std::size_t i = 0; i < direct.size(); ++i)
            REQUIRE(direct[i].path == worker[i].path);
        return direct.size();
    };

    // Song view without and with a search query.
    REQUIRE(matchesAll() == 3);
    lib.setQuery(QStringLiteral("beta"));
    REQUIRE(matchesAll() == 1);
    lib.setQuery(QString());

    // Album and artist drilldowns.
    lib.openAlbum(QStringLiteral("Second"), QStringLiteral("Solo"));
    REQUIRE(matchesAll() == 2);
    lib.openArtist(QStringLiteral("One"));
    REQUIRE(matchesAll() == 2);

    // Folder view: only an entered folder queues its subtree.
    lib.closeDrilldown();
    lib.setView(LibraryModel::Folders);
    REQUIRE(matchesAll() == 0);
    const QString rootQ = QString::fromStdString(base);
    lib.enterFolder(rootQ + "/sub");
    REQUIRE(matchesAll() == 2);
    lib.setQuery(QStringLiteral(" gamma "));
    REQUIRE(matchesAll() == 1);
    lib.setQuery(QString());

    // Album/artist overview views have nothing to play, and a missing database yields nothing.
    lib.setView(LibraryModel::Albums);
    REQUIRE(lib.querySnapshot().kind == LibraryModel::QuerySnapshot::Kind::None);
    REQUIRE(LibraryModel::runQuery(dbFile, lib.querySnapshot()).empty());
    lib.setView(LibraryModel::Songs);
    REQUIRE(LibraryModel::runQuery(root / "missing.db", lib.querySnapshot()).empty());
    std::error_code ec;
    fs::remove_all(root, ec);
}

TEST_CASE("LibraryModel rating write-through updates loaded song rows") {
    ensureApp();
    const auto root = tempRoot("rate");
    fs::create_directories(root);
    test::writeDummyAudio(root, "a.wav");
    const auto dbFile = root / "lib.db";
    LibraryModel lib(dbFile);
    lib.addRoot(QUrl::fromLocalFile(QString::fromStdString(root.string())));
    REQUIRE(waitUntilIdle(lib));
    REQUIRE(lib.count() >= 1);
    const auto* rec = lib.record(0);
    REQUIRE(rec);
    REQUIRE(lib.setRating(QString::fromStdString(rec->path), 4));
    REQUIRE(lib.record(0)->rating == 4);
    REQUIRE_FALSE(lib.setRating(QStringLiteral("/does/not/exist.wav"), 3));
    REQUIRE(lib.record(0)->rating == 4);
    std::error_code ec;
    fs::remove_all(root, ec);
}
