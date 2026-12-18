#pragma once

#include <QIcon>
#include <QString>
#include <QStringList>

namespace cadence {

/// Number of selectable application icons shipped in the QML resources.
inline constexpr int kAppIconCount = 5;

/// Resource path of one selectable app icon; out-of-range values fall back to the default.
[[nodiscard]] QString appIconResource(int index);
[[nodiscard]] QStringList appIconResources();
/// Loads a selectable app icon. The default icon prefers the desktop theme when installed.
[[nodiscard]] QIcon loadAppIcon(int index);

} // namespace cadence
