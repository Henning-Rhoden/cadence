#include "player_controller.hpp"
#include "playlist_model.hpp"
#include "smart_playlist.hpp"
#include "test_wav.hpp"

#include <functional>

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#include <variant>

using namespace cadence;

namespace {
QCoreApplication* ensureApp() {
    // Keep tests independent of queue state left behind by earlier test cases. Set this before
    // the early return too: another test file may have created the application object first.
    qputenv("CADENCE_NO_QUEUE_RESTORE", "1");
    qputenv("CADENCE_NO_AUTO_SCAN", "1");
    if (QCoreApplication::instance())
        return QCoreApplication::instance();
    static int argc = 1;
    static char arg0[] = "cadence_tests";
    static char* argv[] = {arg0, nullptr};
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = QStringLiteral("/tmp/cadence-pc-%1-%2").arg(stamp).arg(rd());
    QDir().mkpath(dir);
    qputenv("XDG_DATA_HOME", dir.toUtf8());
    qputenv("XDG_CONFIG_HOME", dir.toUtf8());
    QCoreApplication::setOrganizationName(QStringLiteral("CadenceTest"));
    QCoreApplication::setApplicationName(QStringLiteral("CadenceTests"));
    return new QCoreApplication(argc, argv);
}

void waitMs(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

/// Polls `ready()` while the event loop runs, so the controller's UI timer can update its snapshot.
bool waitFor(const std::function<bool()>& ready, int timeoutMs = 3000) {
    for (int waited = 0; waited < timeoutMs; waited += 10) {
        if (ready())
            return true;
        waitMs(10);
    }
    return ready();
}

TrackRecord wavRec(const std::filesystem::path& path, const char* title) {
    TrackRecord t;
    t.path = path.string();
    t.title = title;
    t.durationMs = 1000;
    return t;
}
} // namespace

TEST_CASE("PlayerController applyEqPreset refreshes every EQ slider value") {
    ensureApp();
    PlayerController p;

    p.applyEqPreset(QStringLiteral("Rock"));
    REQUIRE(p.eqEnabled());
    REQUIRE(p.eqPreamp() == Catch::Approx(-3.0));
    REQUIRE(p.eqBand(0) == Catch::Approx(6.0));
    REQUIRE(p.eqBand(4) == Catch::Approx(-3.0));
    REQUIRE(p.eqBand(9) == Catch::Approx(5.0));
    REQUIRE(p.eqPreset() == QStringLiteral("Rock"));

    p.applyEqPreset(QStringLiteral("Treble Boost"));
    REQUIRE(p.eqBand(0) == Catch::Approx(0.0));
    REQUIRE(p.eqBand(9) == Catch::Approx(8.0));
    REQUIRE(p.eqPreset() == QStringLiteral("Treble Boost"));

    // A manual band edit means a custom curve, so no preset stays highlighted.
    p.setEqBand(0, 1.0);
    REQUIRE(p.eqPreset().isEmpty());

    p.resetEq();
    REQUIRE_FALSE(p.eqEnabled());
    for (int band = 0; band < 10; ++band)
        REQUIRE(p.eqBand(band) == Catch::Approx(0.0));
    REQUIRE(p.eqPreamp() == Catch::Approx(0.0));
}

TEST_CASE("PlayerController saves, applies and deletes custom EQ presets") {
    ensureApp();
    PlayerController p;
    // Isolated config dir from ensureApp(); start from a clean preset list.
    QSettings().remove(QStringLiteral("eq/customPresets"));
    p.deleteEqPreset(QStringLiteral("Studio"));

    p.setEqPreamp(-2.0);
    p.setEqBand(0, 4.0);
    p.setEqBand(9, -3.0);
    // A built-in name and an empty name are rejected.
    REQUIRE_FALSE(p.saveEqPreset(QStringLiteral("Rock")));
    REQUIRE_FALSE(p.saveEqPreset(QStringLiteral("  ")));
    REQUIRE(p.saveEqPreset(QStringLiteral("Studio")));
    REQUIRE(p.eqPresets().contains(QStringLiteral("Studio")));
    REQUIRE(p.isCustomEqPreset(QStringLiteral("Studio")));
    REQUIRE_FALSE(p.isCustomEqPreset(QStringLiteral("Rock")));
    REQUIRE(p.eqPreset() == QStringLiteral("Studio"));

    p.applyEqPreset(QStringLiteral("Flat"));
    REQUIRE(p.eqBand(0) == Catch::Approx(0.0));
    p.applyEqPreset(QStringLiteral("Studio"));
    REQUIRE(p.eqEnabled());
    REQUIRE(p.eqPreamp() == Catch::Approx(-2.0));
    REQUIRE(p.eqBand(0) == Catch::Approx(4.0));
    REQUIRE(p.eqBand(9) == Catch::Approx(-3.0));
    REQUIRE(p.eqPreset() == QStringLiteral("Studio"));

    // A second controller reads the persisted curve from QSettings.
    {
        PlayerController reloaded;
        REQUIRE(reloaded.eqPresets().contains(QStringLiteral("Studio")));
    }

    p.deleteEqPreset(QStringLiteral("Studio"));
    REQUIRE_FALSE(p.eqPresets().contains(QStringLiteral("Studio")));
    REQUIRE(p.eqPreset().isEmpty());
    // Built-in presets cannot be deleted.
    p.deleteEqPreset(QStringLiteral("Flat"));
    REQUIRE(p.eqPresets().contains(QStringLiteral("Flat")));
}

TEST_CASE("PlayerController saving a custom EQ preset persists the active preset") {
    ensureApp();
    PlayerController p;
    QSettings settings;
    settings.remove(QStringLiteral("eq/customPresets"));
    settings.remove(QStringLiteral("audio/eqPreset"));
    p.deleteEqPreset(QStringLiteral("SaveActive"));
    p.setEqBand(0, 2.5);
    REQUIRE(p.saveEqPreset(QStringLiteral("SaveActive")));
    REQUIRE(p.eqPreset() == QStringLiteral("SaveActive"));
    // saveEqPreset itself must schedule the settings write; no applyEqPreset in between.
    REQUIRE(waitFor([&settings] {
        return settings.value(QStringLiteral("audio/eqPreset")).toString() == QStringLiteral("SaveActive");
    }));
    p.deleteEqPreset(QStringLiteral("SaveActive"));
}

TEST_CASE("PlayerController deleting the active EQ preset clears the stored preset") {
    ensureApp();
    PlayerController p;
    QSettings settings;
    settings.remove(QStringLiteral("eq/customPresets"));
    settings.remove(QStringLiteral("audio/eqPreset"));
    p.deleteEqPreset(QStringLiteral("DeleteMe"));

    p.setEqBand(0, 3.0);
    REQUIRE(p.saveEqPreset(QStringLiteral("DeleteMe")));
    p.applyEqPreset(QStringLiteral("DeleteMe"));
    REQUIRE(waitFor([&settings] {
        return settings.value(QStringLiteral("audio/eqPreset")).toString() == QStringLiteral("DeleteMe");
    }));

    p.deleteEqPreset(QStringLiteral("DeleteMe"));
    REQUIRE(p.eqPreset().isEmpty());
    // The debounced settings save must remove the stale preset from disk as well.
    REQUIRE(waitFor(
        [&settings] { return settings.value(QStringLiteral("audio/eqPreset")).toString().isEmpty(); }));
    settings.sync();
    REQUIRE_FALSE(settings.contains(QStringLiteral("audio/eqPreset")));
}

TEST_CASE("PlayerController keeps playing while EQ presets are switched") {
    ensureApp();
    PlayerController p;
    const auto a = test::writeSineWav(5);
    p.queue().append(wavRec(a, "A"));
    p.playQueueIndex(0);
    REQUIRE(waitFor([&p] { return p.positionMs() > 200 && p.state() == 1; }));

    for (const char* preset : {"Rock", "Flat", "Loudness", "Flat"}) {
        p.applyEqPreset(QString::fromLatin1(preset));
        const qint64 before = p.positionMs();
        const bool advancing =
            waitFor([&p, before] { return p.state() == 1 && p.positionMs() > before + 100; });
        REQUIRE(advancing);
    }

    p.stop();
    std::filesystem::remove(a);
}

TEST_CASE("PlayerController persists the chosen EQ preset") {
    ensureApp();
    {
        PlayerController p;
        p.applyEqPreset(QStringLiteral("Rock"));
    } // destructor writes the settings
    PlayerController restored;
    REQUIRE(restored.eqEnabled());
    REQUIRE(restored.eqPreamp() == Catch::Approx(-3.0));
    REQUIRE(restored.eqBand(0) == Catch::Approx(6.0));
    REQUIRE(restored.eqBand(9) == Catch::Approx(5.0));
}

TEST_CASE("PlayerController formatTime pads minutes and hours") {
    ensureApp();
    REQUIRE(PlayerController::formatTime(0) == QStringLiteral("0:00"));
    REQUIRE(PlayerController::formatTime(-100) == QStringLiteral("0:00"));
    REQUIRE(PlayerController::formatTime(5000) == QStringLiteral("0:05"));
    REQUIRE(PlayerController::formatTime(65000) == QStringLiteral("1:05"));
    REQUIRE(PlayerController::formatTime(3600000) == QStringLiteral("1:00:00"));
}

TEST_CASE("PlayerController canGoNext and canGoPrevious follow repeat and queue") {
    ensureApp();
    PlayerController p;
    REQUIRE_FALSE(p.canGoNext());
    REQUIRE_FALSE(p.canGoPrevious());

    const auto a = test::writeSineWav(1);
    const auto b = test::writeSineWav(1, 880);
    p.queue().append(wavRec(a, "A"));
    const auto ub = p.queue().append(wavRec(b, "B"));
    p.playQueueIndex(0);
    REQUIRE(waitFor([&] { return p.hasTrack(); }));
    REQUIRE(p.canGoNext());
    REQUIRE_FALSE(p.canGoPrevious()); // under 3 s, no history
    p.setRepeatMode(1);
    REQUIRE(p.canGoNext());
    p.setRepeatMode(2);
    REQUIRE(p.canGoNext());
    p.setRepeatMode(0);
    p.playQueueIndex(1);
    REQUIRE(waitFor([&] { return p.currentUid() == ub; }));
    REQUIRE_FALSE(p.canGoNext());
    REQUIRE(p.canGoPrevious());
    std::filesystem::remove(a);
    std::filesystem::remove(b);
}

TEST_CASE("PlayerController imports a CUE sheet as a real playlist") {
    ensureApp();
    PlayerController p;
    const auto a = test::writeSineWav(1);
    const auto b = test::writeSineWav(1, 880);
    const auto dir = a.parent_path() / (a.stem().string() + "-cue");
    std::filesystem::create_directories(dir);
    const auto cue = dir / "album.cue";
    {
        std::ofstream out(cue);
        out << "TITLE \"Cue Album\"\n"
            << "FILE \"" << a.string() << "\" WAVE\n"
            << "  TRACK 01 AUDIO\n"
            << "    TITLE \"Wrong title\"\n"
            << "FILE \"" << b.string() << "\" WAVE\n"
            << "  TRACK 02 AUDIO\n";
    }
    p.importPlaylist(QUrl::fromLocalFile(QString::fromStdString(cue.string())));
    REQUIRE(p.currentPlaylistId() > 0);
    auto* tracks = qobject_cast<PlaylistTracksModel*>(p.playlistTracksObject());
    REQUIRE(tracks != nullptr);
    REQUIRE(tracks->count() == 2);
    REQUIRE(tracks->playlistId() == p.currentPlaylistId());
    std::filesystem::remove(a);
    std::filesystem::remove(b);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

TEST_CASE("PlayerController plays the selected path from a filtered playlist") {
    ensureApp();
    PlayerController p;
    const auto a = test::writeSineWav(1);
    const auto b = test::writeSineWav(1, 660);
    const auto c = test::writeSineWav(1, 880);
    const auto dir = a.parent_path() / (a.stem().string() + "-filtered");
    std::filesystem::create_directories(dir);
    const auto alpha = dir / "Alpha.wav";
    const auto beta = dir / "Beta.wav";
    const auto gamma = dir / "Gamma.wav";
    std::filesystem::rename(a, alpha);
    std::filesystem::rename(b, beta);
    std::filesystem::rename(c, gamma);
    const QStringList paths{QString::fromStdString(alpha.string()), QString::fromStdString(beta.string()),
                            QString::fromStdString(gamma.string())};
    const qint64 id = p.createPlaylistAndAdd(QStringLiteral("Filtered"), paths);
    REQUIRE(id > 0);
    p.openPlaylist(id);

    auto* tracks = qobject_cast<PlaylistTracksModel*>(p.playlistTracksObject());
    REQUIRE(tracks != nullptr);
    REQUIRE(tracks->count() == 3);
    tracks->setFilter(QStringLiteral("Gamma"));
    REQUIRE(tracks->count() == 1);
    REQUIRE(tracks->record(0)->path == gamma.string());

    // QML passes the path of the selected visible row, so the raw playlist row stays correct
    // even when the filter hides the preceding entries.
    p.playPlaylistPath(id, QString::fromStdString(tracks->record(0)->path));
    REQUIRE(p.path() == QString::fromStdString(gamma.string()));

    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

TEST_CASE("PlayerController plays a library row after the background query finishes") {
    ensureApp();
    PlayerController p;
    auto* lib = static_cast<LibraryModel*>(p.libraryObject());
    REQUIRE(lib != nullptr);
    const auto a = test::writeSineWav(1, 440);
    const auto b = test::writeSineWav(1, 660);
    const auto dir = a.parent_path() / (a.stem().string() + "-library");
    std::filesystem::create_directories(dir);
    const auto alpha = dir / "Alpha.wav";
    const auto beta = dir / "Beta.wav";
    std::filesystem::rename(a, alpha);
    std::filesystem::rename(b, beta);
    const QString rootQ = QString::fromStdString(dir.string());

    lib->addRoot(QUrl::fromLocalFile(rootQ));
    REQUIRE(waitFor([lib] { return !lib->scanning(); }, 5000));
    REQUIRE(waitFor([lib] { return lib->count() == 2; }));
    lib->setView(LibraryModel::Songs);
    int alphaRow = -1;
    for (int i = 0; i < lib->count(); ++i) {
        const auto* rec = lib->record(i);
        if (rec && rec->path == alpha.string())
            alphaRow = i;
    }
    REQUIRE(alphaRow >= 0);

    p.playLibraryRow(alphaRow);
    // The library query runs on a worker connection; the queue fills and playback starts once
    // the finished signal arrives on the UI thread.
    REQUIRE(waitFor([&p] { return p.queue().count() == 2; }, 5000));
    REQUIRE(waitFor(
        [&p, &alpha] { return p.path() == QString::fromStdString(alpha.string()) && p.state() == 1; }, 5000));
    const auto* first = p.queue().record(0);
    const auto* second = p.queue().record(1);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(first->title == "Alpha");
    REQUIRE(second->title == "Beta");
    p.stop();
    p.queue().clear();
    lib->removeRoot(QUrl::fromLocalFile(rootQ));
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

TEST_CASE("PlayerController removeQueueRow of the current track continues with the next") {
    ensureApp();
    PlayerController p;
    const auto a = test::writeSineWav(1);
    const auto b = test::writeSineWav(1, 880);
    const auto ua = p.queue().append(wavRec(a, "A"));
    const auto ub = p.queue().append(wavRec(b, "B"));
    p.playQueueIndex(0);
    REQUIRE(waitFor([&] { return p.currentUid() == ua; }));
    p.removeQueueRow(0);
    REQUIRE(waitFor([&] { return p.currentUid() == ub; }));
    REQUIRE(p.queue().count() == 1);
    REQUIRE(p.hasTrack());
    REQUIRE(p.title() == QStringLiteral("B"));
    p.removeQueueRow(0);
    REQUIRE(waitFor([&] { return !p.hasTrack(); }));
    REQUIRE(p.queue().count() == 0);
    REQUIRE_FALSE(p.hasTrack());
    std::filesystem::remove(a);
    std::filesystem::remove(b);
}

TEST_CASE("PlayerController exports and imports smart playlists as JSON") {
    ensureApp();
    PlayerController p;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString rules =
        QStringLiteral(R"({"matchAll":true,"children":[{"field":"genre","op":"contains","value":"Jazz"}]})");
    const qint64 id =
        p.createSmartPlaylist(QStringLiteral("Jazz Favoriten"), rules, 5, QStringLiteral("rating"), true);
    REQUIRE(id > 0);

    const QUrl singleUrl = QUrl::fromLocalFile(dir.filePath(QStringLiteral("one.json")));
    REQUIRE(p.exportSmartPlaylist(id, singleUrl));
    REQUIRE(QFileInfo::exists(singleUrl.toLocalFile()));
    REQUIRE(p.deleteSmartPlaylist(id));
    REQUIRE(p.importSmartPlaylists(singleUrl) == 1);

    auto list = p.smartPlaylists();
    REQUIRE(list.size() == 1);
    const auto map = list.first().toMap();
    REQUIRE(map.value(QStringLiteral("name")).toString() == QStringLiteral("Jazz Favoriten"));
    REQUIRE(map.value(QStringLiteral("limit")).toInt() == 5);
    REQUIRE(map.value(QStringLiteral("sortField")).toString() == QStringLiteral("rating"));
    REQUIRE(map.value(QStringLiteral("sortDesc")).toBool());
    auto group = smartRulesFromJson(map.value(QStringLiteral("rulesJson")).toString().toStdString());
    REQUIRE(group.has_value());
    REQUIRE(group->matchAll);
    REQUIRE(group->children.size() == 1);
    REQUIRE(std::holds_alternative<SmartCondition>(group->children[0]));
    const auto& condition = std::get<SmartCondition>(group->children[0]);
    REQUIRE(condition.field == "genre");
    REQUIRE(condition.op == "contains");
    REQUIRE(condition.value == "Jazz");

    // Importing the same file again does not create a duplicate name.
    REQUIRE(p.importSmartPlaylists(singleUrl) == 1);
    list = p.smartPlaylists();
    REQUIRE(list.size() == 2);
    REQUIRE(list.at(1).toMap().value(QStringLiteral("name")).toString() ==
            QStringLiteral("Jazz Favoriten (2)"));
    REQUIRE(p.deleteSmartPlaylist(list.at(1).toMap().value(QStringLiteral("id")).toLongLong()));
    list = p.smartPlaylists();
    REQUIRE(list.size() == 1);

    // The all-playlists export uses an envelope and restores the entry again.
    const QUrl allUrl = QUrl::fromLocalFile(dir.filePath(QStringLiteral("all.json")));
    REQUIRE(p.exportSmartPlaylists(allUrl));
    REQUIRE(p.deleteSmartPlaylist(map.value(QStringLiteral("id")).toLongLong()));
    REQUIRE(p.importSmartPlaylists(allUrl) == 1);
    REQUIRE(p.smartPlaylists().size() == 1);

    // Malformed JSON and invalid entries create nothing.
    QFile bad(dir.filePath(QStringLiteral("bad.json")));
    REQUIRE(bad.open(QIODevice::WriteOnly));
    bad.write("{ not json");
    bad.close();
    REQUIRE(p.importSmartPlaylists(QUrl::fromLocalFile(bad.fileName())) == 0);
    QFile badEntry(dir.filePath(QStringLiteral("bad-entry.json")));
    REQUIRE(badEntry.open(QIODevice::WriteOnly));
    badEntry.write(R"({"format":"cadence-smart-playlist","name":"Ohne Regeln","rules":"nope"})");
    badEntry.close();
    REQUIRE(p.importSmartPlaylists(QUrl::fromLocalFile(badEntry.fileName())) == 0);

    // Created entries are clamped and unknown sort fields fall back to title.
    const qint64 clampedId =
        p.createSmartPlaylist(QStringLiteral("Grenzen"), rules, 5000000, QStringLiteral("bogus"), false);
    REQUIRE(clampedId > 0);
    const auto clamped = p.smartPlaylistInfo(clampedId);
    REQUIRE(clamped.value(QStringLiteral("limit")).toInt() == 1000000);
    REQUIRE(clamped.value(QStringLiteral("sortField")).toString() == QStringLiteral("title"));
    REQUIRE(p.deleteSmartPlaylist(clampedId));

    // A file above the 1 MiB read limit is rejected.
    QFile big(dir.filePath(QStringLiteral("big.json")));
    REQUIRE(big.open(QIODevice::WriteOnly));
    big.write(QByteArray(1024 * 1024 + 1, ' '));
    big.close();
    REQUIRE(p.importSmartPlaylists(QUrl::fromLocalFile(big.fileName())) == 0);

    list = p.smartPlaylists();
    REQUIRE(list.size() == 1);
    for (const QVariant& entry : list)
        p.deleteSmartPlaylist(entry.toMap().value(QStringLiteral("id")).toLongLong());
}
