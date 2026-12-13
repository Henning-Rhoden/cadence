#pragma once
#include "types.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>

namespace cadence {

/// One decoded track inside the ring buffer.
struct Segment {
    TrackUid uid = 0;
    std::string path;
    /// Ring counter value that corresponds to the track's 0:00. Signed on purpose: a load or seek
    /// at an offset starts "in the future" of the current write counter, and the snapshot derives
    /// the reported position from the difference.
    std::int64_t startAbs = 0;
    std::int64_t durationFrames = 0;
};

/// Maps the monotonic ring read counter to the segment that is currently audible.
/// Written by the decode thread, read by the UI thread; internally synchronised.
class SegmentTable {
  public:
    void push(TrackUid uid, std::string path, std::int64_t startAbs, std::int64_t durationFrames);
    void clear();
    /// Drops every segment that is completely behind `readCount`. Keeps at least the newest one.
    void prune(std::uint64_t readCount);
    [[nodiscard]] std::optional<Segment> at(std::uint64_t readCount) const;
    [[nodiscard]] std::size_t size() const;

  private:
    mutable std::mutex mutex_;
    std::deque<Segment> segments_;
};

} // namespace cadence
