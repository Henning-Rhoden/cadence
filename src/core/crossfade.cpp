#include "crossfade.hpp"

#include <algorithm>
#include <cmath>

namespace cadence {

namespace {
constexpr float kHalfPi = 1.5707963267948966F;
constexpr std::size_t kChannels = 2;
} // namespace

void mixEqualPower(const float* a, const float* b, float* out, std::size_t frames, std::int64_t doneBase,
                   std::int64_t total) noexcept {
    if (!out)
        return;
    const float inv = total > 0 ? 1.0F / static_cast<float>(total) : 1.0F;
    for (std::size_t i = 0; i < frames; ++i) {
        const float t =
            std::clamp(static_cast<float>(doneBase + static_cast<std::int64_t>(i)) * inv, 0.0F, 1.0F);
        const float gA = std::cos(t * kHalfPi);
        const float gB = std::sin(t * kHalfPi);
        const float la = a ? a[i * kChannels] : 0.0F;
        const float ra = a ? a[i * kChannels + 1] : 0.0F;
        const float lb = b ? b[i * kChannels] : 0.0F;
        const float rb = b ? b[i * kChannels + 1] : 0.0F;
        out[i * kChannels] = la * gA + lb * gB;
        out[i * kChannels + 1] = ra * gA + rb * gB;
    }
}

} // namespace cadence
