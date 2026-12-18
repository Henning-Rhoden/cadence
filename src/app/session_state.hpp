#pragma once

#include "metadata.hpp"

#include <QSettings>
#include <QString>

#include <cstdint>
#include <optional>
#include <vector>

namespace cadence::session {

/// Queue snapshot stored in QSettings between runs.
struct RestoredQueue {
    std::vector<TrackRecord> tracks;
    int currentRow = -1;
    qint64 positionMs = 0;
};

/// Persists the queue paths, the current row and the playback position.
/// An empty queue removes the stored keys instead of writing "[]".
void saveQueue(QSettings& settings, const std::vector<TrackRecord>& tracks, int currentRow,
               qint64 positionMs);

/// Updates only the stored playback position. The queue items stay untouched, so periodic
/// position saves do not serialize and rewrite a large queue.
void saveQueuePosition(QSettings& settings, qint64 positionMs);

/// Reads the snapshot back. Returns nullopt when nothing is stored or the JSON is broken.
[[nodiscard]] std::optional<RestoredQueue> loadQueue(QSettings& settings);

/// Removes every stored queue key (used when the queue is cleared).
void clearQueue(QSettings& settings);

} // namespace cadence::session
