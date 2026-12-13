#pragma once
#include "types.hpp"

#include <cstddef>
#include <random>
#include <set>
#include <vector>

namespace cadence {

/// Playback order logic (linear, shuffle without repeats, repeat off/all/one, back history).
/// Pure C++ so it can be unit tested without Qt or an audio device.
class QueueNavigator {
  public:
    explicit QueueNavigator(std::uint32_t seed = std::random_device{}());

    void reset();
    void clearPlayed();
    void setShuffle(bool on, TrackUid current);
    void noteChange(TrackUid from, TrackUid to); // records history + marks the new track as played
    void markPlayed(TrackUid uid);
    [[nodiscard]] bool hasPlayed(TrackUid uid) const { return played_.contains(uid); }
    [[nodiscard]] bool hasHistory() const { return !history_.empty(); }
    static constexpr std::size_t kMaxHistory = 128;

    [[nodiscard]] bool shuffle() const { return shuffle_; }

    /// Row chosen by "next", or -1 if playback should stop. Repeat-one is handled by the caller.
    [[nodiscard]] int nextRow(const std::vector<TrackUid>& uids, TrackUid current, int repeatMode);

    /// Row for "previous": history first, then the previous row, then the last row with repeat-all.
    /// Consumes the history entry it returns.
    [[nodiscard]] int previousRow(const std::vector<TrackUid>& uids, TrackUid current, int repeatMode);

    /// Same lookup as previousRow(), but leaves the history untouched (for UI / MPRIS state).
    [[nodiscard]] int peekPreviousRow(const std::vector<TrackUid>& uids, TrackUid current,
                                      int repeatMode) const;

  private:
    static int indexOf(const std::vector<TrackUid>& uids, TrackUid uid);

    bool shuffle_ = false;
    std::set<TrackUid> played_;
    std::vector<TrackUid> history_;
    std::mt19937 rng_;
};

} // namespace cadence
