#pragma once
#include "types.hpp"

#include <QString>

namespace cadence {

/// User-facing, translated text for a stable engine error code.
///
/// The engine only reports codes (`EngineError`) plus a technical detail string, so the message
/// catalog stays in the Qt layer. The translation context is `PlayerController`, which is where
/// these strings were translated before they moved here.
///
/// `detail` is appended in parentheses when it is not empty; it is technical text from FFmpeg or
/// the OS and is deliberately not translated.
QString describeEngineError(EngineError code, const QString& detail = {});

} // namespace cadence
