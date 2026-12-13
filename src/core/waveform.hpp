#pragma once
#include <stop_token>
#include <string>
#include <vector>

namespace cadence {

/// Decodes the whole file and returns `buckets` normalised peak values (0..1).
/// Returns an empty vector on failure or cancellation. Blocking: run it off the UI thread.
std::vector<float> computeWaveform(const std::string& path, int buckets, const std::stop_token& stop = {});

/// Reduces an arbitrary block-peak series to `buckets` values (max-pooling) and normalises it.
std::vector<float> reducePeaks(const std::vector<float>& blockPeaks, int buckets);

} // namespace cadence
