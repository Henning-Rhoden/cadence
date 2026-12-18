#pragma once

#include <QByteArray>
#include <QtGlobal>
#include <optional>

class QIODevice;
class QNetworkReply;

namespace cadence {

// Upper bounds for data read from the network or from user-supplied text files. A broken or
// hostile server must not be able to exhaust memory.
inline constexpr qint64 kMaxJsonBytes = 2 * 1024 * 1024;
inline constexpr qint64 kMaxFeedBytes = 8 * 1024 * 1024;
inline constexpr qint64 kMaxCoverBytes = 12 * 1024 * 1024;
inline constexpr qint64 kMaxLyricsBytes = 1024 * 1024;

/// Reads all bytes from `device`, but stops as soon as more than `maxBytes` arrive.
/// Returns nullopt when the data exceeds the limit. An empty device returns an empty array.
[[nodiscard]] std::optional<QByteArray> readBounded(QIODevice* device, qint64 maxBytes);

/// True when the reply either has no Content-Length header or declares a size within the limit.
[[nodiscard]] bool declaredSizeWithin(QNetworkReply* reply, qint64 maxBytes);

} // namespace cadence
