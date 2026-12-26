#include "app_icon.hpp"
#include "playback_settings.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <random>

using namespace cadence;

namespace {
QCoreApplication* ensureApp() {
    QCoreApplication::setOrganizationName(QStringLiteral("CadenceTest"));
    QCoreApplication::setApplicationName(QStringLiteral("CadenceTests"));
    if (QCoreApplication::instance())
        return QCoreApplication::instance();
    static int argc = 1;
    static char arg0[] = "cadence_tests";
    static char* argv[] = {arg0, nullptr};
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = QStringLiteral("/tmp/cadence-settings-%1-%2").arg(stamp).arg(rd());
    QDir().mkpath(dir);
    qputenv("XDG_CONFIG_HOME", dir.toUtf8());
    return new QCoreApplication(argc, argv);
}

/// The test settings directory is shared by all test files; remove the keys this file writes
/// again so later test cases start from a clean file.
struct CleanSettings {
    CleanSettings() {
        QSettings s;
        s.clear();
        s.sync();
    }
    ~CleanSettings() {
        QSettings s;
        s.clear();
        s.sync();
    }
};
} // namespace

TEST_CASE("PlaybackSettings round-trips every value through QSettings") {
    ensureApp();
    const CleanSettings clean;
    PlaybackSettings out;
    out.volume = 0.42;
    out.muted = true;
    out.replayGainMode = 1;
    out.replayGainPreamp = -3.5;
    out.eqEnabled = true;
    out.eqPreamp = 2.0;
    for (int i = 0; i < 10; ++i)
        out.eqBands[static_cast<std::size_t>(i)] = -6.0 + i;
    out.eqPreset = QStringLiteral("Custom");
    out.crossfadeEnabled = true;
    out.crossfadeSeconds = 4.5;
    out.shuffle = true;
    out.repeatMode = 2;
    out.theme = 2;
    out.appIcon = 1;
    out.uiScale = 1.25;
    out.autoScan = false;
    out.closeToTray = true;
    out.notifications = false;
    out.save();

    const PlaybackSettings in = PlaybackSettings::load();
    REQUIRE(in.volume == Catch::Approx(0.42));
    REQUIRE(in.muted);
    REQUIRE(in.replayGainMode == 1);
    REQUIRE(in.replayGainPreamp == Catch::Approx(-3.5));
    REQUIRE(in.eqEnabled);
    REQUIRE(in.eqPreamp == Catch::Approx(2.0));
    for (int i = 0; i < 10; ++i)
        REQUIRE(in.eqBands[static_cast<std::size_t>(i)] == Catch::Approx(-6.0 + i));
    REQUIRE(in.eqPreset == QStringLiteral("Custom"));
    REQUIRE(in.crossfadeEnabled);
    REQUIRE(in.crossfadeSeconds == Catch::Approx(4.5));
    REQUIRE(in.shuffle);
    REQUIRE(in.repeatMode == 2);
    REQUIRE(in.theme == 2);
    REQUIRE(in.appIcon == 1);
    REQUIRE(in.uiScale == Catch::Approx(1.25));
    REQUIRE_FALSE(in.autoScan);
    REQUIRE(in.closeToTray);
    REQUIRE_FALSE(in.notifications);

    // An empty preset removes the key instead of storing an empty string.
    out.eqPreset.clear();
    out.save();
    REQUIRE(QSettings().contains(QStringLiteral("audio/eqPreset")) == false);
    REQUIRE(PlaybackSettings::load().eqPreset.isEmpty());
}

TEST_CASE("PlaybackSettings clamps damaged or hand-edited values") {
    ensureApp();
    const CleanSettings clean;
    {
        QSettings s;
        s.setValue(QStringLiteral("audio/volume"), 9.0);
        s.setValue(QStringLiteral("audio/replayGainMode"), -4);
        s.setValue(QStringLiteral("audio/replayGainPreamp"), -99.0);
        s.setValue(QStringLiteral("audio/eqBand3"), 50.0);
        s.setValue(QStringLiteral("audio/crossfadeSeconds"), 0.1);
        s.setValue(QStringLiteral("queue/repeat"), 7);
        s.setValue(QStringLiteral("appearance/theme"), -1);
        s.setValue(QStringLiteral("appearance/appIcon"), 9999);
        s.setValue(QStringLiteral("appearance/scale"), 0.1);
        s.sync();
    }
    const PlaybackSettings in = PlaybackSettings::load();
    REQUIRE(in.volume == 1.0);
    REQUIRE(in.replayGainMode == 0);
    REQUIRE(in.replayGainPreamp == -15.0);
    REQUIRE(in.eqBands[3] == 12.0);
    REQUIRE(in.crossfadeSeconds == 0.5);
    REQUIRE(in.repeatMode == 2);
    REQUIRE(in.theme == 0);
    REQUIRE(in.appIcon == kAppIconCount - 1);
    REQUIRE(in.uiScale == 0.8);

    // NaN/infinity from a damaged config file fall back to the defaults instead of reaching the
    // audio callback as non-finite gain.
    {
        QSettings s;
        s.setValue(QStringLiteral("audio/volume"), QStringLiteral("nan"));
        s.setValue(QStringLiteral("audio/replayGainPreamp"), QStringLiteral("-inf"));
        s.setValue(QStringLiteral("audio/eqBand4"), QStringLiteral("inf"));
        s.sync();
    }
    const PlaybackSettings nonFinite = PlaybackSettings::load();
    REQUIRE(nonFinite.volume == Catch::Approx(0.8));
    REQUIRE(nonFinite.replayGainPreamp == 0.0);
    REQUIRE(nonFinite.eqBands[4] == 0.0);
}
