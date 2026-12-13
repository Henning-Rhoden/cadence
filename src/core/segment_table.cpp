#include "segment_table.hpp"

#include <utility>

namespace cadence {

void SegmentTable::push(TrackUid uid, std::string path, std::int64_t startAbs, std::int64_t durationFrames) {
    std::lock_guard lock(mutex_);
    segments_.push_back({uid, std::move(path), startAbs, durationFrames});
}

void SegmentTable::clear() {
    std::lock_guard lock(mutex_);
    segments_.clear();
}

void SegmentTable::prune(std::uint64_t readCount) {
    std::lock_guard lock(mutex_);
    while (segments_.size() > 1 && static_cast<std::int64_t>(readCount) >= segments_[1].startAbs)
        segments_.pop_front();
}

std::optional<Segment> SegmentTable::at(std::uint64_t readCount) const {
    std::lock_guard lock(mutex_);
    if (segments_.empty())
        return std::nullopt;
    // segments_ is sorted by startAbs: last element whose startAbs <= readCount.
    std::size_t lo = 0;
    std::size_t hi = segments_.size();
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (segments_[mid].startAbs <= static_cast<std::int64_t>(readCount))
            lo = mid + 1;
        else
            hi = mid;
    }
    return segments_[lo == 0 ? 0 : lo - 1];
}

std::size_t SegmentTable::size() const {
    std::lock_guard lock(mutex_);
    return segments_.size();
}

} // namespace cadence
