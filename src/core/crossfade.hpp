#pragma once

#include <cstddef>
#include <cstdint>

namespace cadence {

/// Equal-power crossfade of two interleaved stereo buffers into `out`.
///
/// `a` and `b` may be null; a null side is treated as silence, which is what the engine uses when
/// one decoder ends before the fade window is over. `doneBase` is the number of frames already
/// mixed and `total` the full fade length, so callers can run the fade in chunks while keeping one
/// continuous gain curve.
///
/// RT-safe: no allocation, no locks, no branches beyond the null checks.
void mixEqualPower(const float* a, const float* b, float* out, std::size_t frames, std::int64_t doneBase,
                   std::int64_t total) noexcept;

} // namespace cadence
