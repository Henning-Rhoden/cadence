#include "queue_navigator.hpp"

#include <algorithm>

namespace cadence {

QueueNavigator::QueueNavigator(std::uint32_t seed) : rng_(seed) {}

int QueueNavigator::indexOf(const std::vector<TrackUid>& uids, TrackUid uid) {
    const auto it = std::ranges::find(uids, uid);
    return it == uids.end() ? -1 : static_cast<int>(it - uids.begin());
}

void QueueNavigator::reset() {
    played_.clear();
    history_.clear();
}

void QueueNavigator::clearPlayed() {
    played_.clear();
}

void QueueNavigator::setShuffle(bool on, TrackUid current) {
    shuffle_ = on;
    played_.clear();
    if (on && current != 0)
        played_.insert(current);
}

void QueueNavigator::noteChange(TrackUid from, TrackUid to) {
    if (from != 0 && from != to) {
        history_.push_back(from);
        if (history_.size() > kMaxHistory)
            history_.erase(history_.begin(),
                           history_.begin() + static_cast<std::ptrdiff_t>(history_.size() - kMaxHistory));
    }
    if (to != 0)
        played_.insert(to);
}

void QueueNavigator::markPlayed(TrackUid uid) {
    if (uid != 0)
        played_.insert(uid);
}

int QueueNavigator::nextRow(const std::vector<TrackUid>& uids, TrackUid current, int repeatMode) {
    const int n = static_cast<int>(uids.size());
    if (n == 0)
        return -1;
    if (repeatMode == 2)
        return -1; // repeat-one is handled when the track ends
    const int cur = indexOf(uids, current);

    if (!shuffle_) {
        if (cur + 1 < n)
            return cur + 1;
        return repeatMode == 1 ? 0 : -1;
    }

    std::vector<int> pool;
    pool.reserve(uids.size());
    for (int i = 0; i < n; ++i)
        if (i != cur && !played_.contains(uids[static_cast<std::size_t>(i)]))
            pool.push_back(i);
    if (pool.empty()) {
        if (repeatMode != 1)
            return -1;
        played_.clear();
        if (current != 0)
            played_.insert(current);
        for (int i = 0; i < n; ++i)
            if (i != cur)
                pool.push_back(i);
        if (pool.empty())
            return cur; // single track, repeat all
    }
    return pool[std::uniform_int_distribution<std::size_t>(0, pool.size() - 1)(rng_)];
}

int QueueNavigator::peekPreviousRow(const std::vector<TrackUid>& uids, TrackUid current,
                                    int repeatMode) const {
    const int n = static_cast<int>(uids.size());
    if (n == 0)
        return -1;
    for (std::size_t i = history_.size(); i-- > 0;) {
        if (const int row = indexOf(uids, history_[i]); row >= 0)
            return row;
    }
    const int cur = indexOf(uids, current);
    if (cur > 0)
        return cur - 1;
    return repeatMode == 1 ? n - 1 : -1;
}

int QueueNavigator::previousRow(const std::vector<TrackUid>& uids, TrackUid current, int repeatMode) {
    const int n = static_cast<int>(uids.size());
    if (n == 0)
        return -1;
    while (!history_.empty()) {
        const auto uid = history_.back();
        history_.pop_back();
        if (const int row = indexOf(uids, uid); row >= 0)
            return row;
    }
    const int cur = indexOf(uids, current);
    if (cur > 0)
        return cur - 1;
    return repeatMode == 1 ? n - 1 : -1;
}

} // namespace cadence
