#include "playback_settings.hpp"

#include "app_icon.hpp"

#include <algorithm>
#include <cmath>
#include <type_traits>

namespace cadence {

namespace {
template <typename T>
T clamped(QSettings& s, const char* key, T fallback, T low, T high) {
    T value = static_cast<T>(s.value(QString::fromLatin1(key), fallback).template value<T>());
    if constexpr (std::is_floating_point_v<T>) {
        if (!std::isfinite(value))
            value = fallback;
    }
    return std::clamp(value, low, high);
}
} // namespace

PlaybackSettings PlaybackSettings::load() {
    QSettings s;
    PlaybackSettings out;
    out.volume = clamped<qreal>(s, "audio/volume", 0.8, 0.0, 1.0);
    out.muted = s.value(QStringLiteral("audio/muted"), false).toBool();
    out.replayGainMode = clamped<int>(s, "audio/replayGainMode", 2, 0, 2);
    out.replayGainPreamp = clamped<qreal>(s, "audio/replayGainPreamp", 0.0, -15.0, 15.0);
    out.eqEnabled = s.value(QStringLiteral("audio/eqEnabled"), false).toBool();
    out.eqPreamp = clamped<qreal>(s, "audio/eqPreamp", 0.0, -12.0, 12.0);
    for (int i = 0; i < 10; ++i) {
        const QByteArray key = QStringLiteral("audio/eqBand%1").arg(i).toLatin1();
        out.eqBands[static_cast<std::size_t>(i)] = clamped<qreal>(s, key.constData(), 0.0, -12.0, 12.0);
    }
    out.eqPreset = s.value(QStringLiteral("audio/eqPreset")).toString();
    out.crossfadeEnabled = s.value(QStringLiteral("audio/crossfadeEnabled"), false).toBool();
    out.crossfadeSeconds = clamped<qreal>(s, "audio/crossfadeSeconds", 3.0, 0.5, 6.0);
    out.shuffle = s.value(QStringLiteral("queue/shuffle"), false).toBool();
    out.repeatMode = clamped<int>(s, "queue/repeat", 0, 0, 2);
    out.theme = clamped<int>(s, "appearance/theme", 0, 0, 2);
    out.appIcon = clamped<int>(s, "appearance/appIcon", 0, 0, kAppIconCount - 1);
    out.uiScale = clamped<qreal>(s, "appearance/scale", 1.0, 0.8, 1.4);
    out.autoScan = s.value(QStringLiteral("library/autoScan"), true).toBool();
    out.closeToTray = s.value(QStringLiteral("window/closeToTray"), false).toBool();
    out.notifications = s.value(QStringLiteral("window/notifications"), true).toBool();
    return out;
}

void PlaybackSettings::save() const {
    QSettings s;
    s.setValue(QStringLiteral("audio/volume"), volume);
    s.setValue(QStringLiteral("audio/muted"), muted);
    s.setValue(QStringLiteral("audio/replayGainMode"), replayGainMode);
    s.setValue(QStringLiteral("audio/replayGainPreamp"), replayGainPreamp);
    s.setValue(QStringLiteral("audio/eqEnabled"), eqEnabled);
    s.setValue(QStringLiteral("audio/eqPreamp"), eqPreamp);
    for (int i = 0; i < 10; ++i)
        s.setValue(QStringLiteral("audio/eqBand%1").arg(i), eqBands[static_cast<std::size_t>(i)]);
    if (eqPreset.isEmpty())
        s.remove(QStringLiteral("audio/eqPreset"));
    else
        s.setValue(QStringLiteral("audio/eqPreset"), eqPreset);
    s.setValue(QStringLiteral("audio/crossfadeEnabled"), crossfadeEnabled);
    s.setValue(QStringLiteral("audio/crossfadeSeconds"), crossfadeSeconds);
    s.setValue(QStringLiteral("queue/shuffle"), shuffle);
    s.setValue(QStringLiteral("queue/repeat"), repeatMode);
    s.setValue(QStringLiteral("appearance/theme"), theme);
    s.setValue(QStringLiteral("appearance/appIcon"), appIcon);
    s.setValue(QStringLiteral("appearance/scale"), uiScale);
    s.setValue(QStringLiteral("library/autoScan"), autoScan);
    s.setValue(QStringLiteral("window/closeToTray"), closeToTray);
    s.setValue(QStringLiteral("window/notifications"), notifications);
}

} // namespace cadence
