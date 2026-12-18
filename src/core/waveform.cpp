#include "waveform.hpp"

#include "decoder.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <filesystem>
#include <mutex>

namespace cadence {

namespace {
// Two WaveformItems show the same track (player bar + now playing). Decoding it twice wastes
// CPU and disk, so a small process-wide cache keeps the most recent results.
struct WaveformCacheEntry {
    std::string key;
    std::vector<float> peaks;
};
std::mutex gCacheMutex;
std::deque<WaveformCacheEntry> gCache;
constexpr std::size_t kCacheEntries = 6;

std::string cacheKey(const std::string& path, int buckets) {
    std::error_code ec;
    const auto mtime = std::filesystem::last_write_time(path, ec);
    const auto stamp = ec ? 0 : static_cast<std::int64_t>(mtime.time_since_epoch().count());
    return path + '|' + std::to_string(stamp) + '|' + std::to_string(buckets);
}
} // namespace

std::vector<float> reducePeaks(const std::vector<float>& blockPeaks, int buckets) {
    if (blockPeaks.empty() || buckets <= 0)
        return {};
    std::vector<float> out(static_cast<std::size_t>(buckets), 0.0F);
    const auto n = blockPeaks.size();
    for (std::size_t i = 0; i < n; ++i) {
        const auto b = std::min(out.size() - 1, i * out.size() / n);
        out[b] = std::max(out[b], blockPeaks[i]);
    }
    // Only when there are fewer blocks than buckets are the empty buckets padding, not silence.
    if (n < out.size())
        for (std::size_t i = 1; i < out.size(); ++i)
            if (out[i] == 0.0F)
                out[i] = out[i - 1];
    const float mx = *std::ranges::max_element(out);
    if (mx > 0.0F)
        for (auto& v : out)
            v = std::sqrt(v / mx); // sqrt: perceptually nicer, quiet parts stay visible
    return out;
}

std::vector<float> computeWaveform(const std::string& path, int buckets, const std::stop_token& stop) {
    if (stop.stop_requested())
        return {};
    // Streams have no finite waveform. Decoding an HTTP stream here would open a second
    // connection to a live source and read forever.
    if (path.starts_with("http://") || path.starts_with("https://"))
        return {};
    const auto key = cacheKey(path, buckets);
    {
        std::lock_guard lock(gCacheMutex);
        for (const auto& entry : gCache)
            if (entry.key == key)
                return entry.peaks;
    }
    auto dec = Decoder::open(path);
    if (!dec)
        return {};
    constexpr std::size_t kBlock = 1024; // frames per peak block
    std::vector<float> blocks;
    std::vector<float> chunk;
    float cur = 0.0F;
    std::size_t inBlock = 0;

    for (;;) {
        if (stop.stop_requested())
            return {};
        chunk.clear();
        const auto st = (*dec)->readInto(chunk);
        for (std::size_t i = 0; i + 1 < chunk.size(); i += 2) {
            cur = std::max({cur, std::abs(chunk[i]), std::abs(chunk[i + 1])});
            if (++inBlock == kBlock) {
                blocks.push_back(cur);
                cur = 0.0F;
                inBlock = 0;
            }
        }
        if (st == Decoder::Status::Eof || st == Decoder::Status::Error)
            break;
    }
    if (inBlock > 0)
        blocks.push_back(cur);
    auto peaks = reducePeaks(blocks, buckets);
    if (!peaks.empty()) {
        std::lock_guard lock(gCacheMutex);
        gCache.push_back({key, peaks});
        while (gCache.size() > kCacheEntries)
            gCache.pop_front();
    }
    return peaks;
}

} // namespace cadence
