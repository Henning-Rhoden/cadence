#include "waveform.hpp"

#include "decoder.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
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

std::mutex gDirMutex;
std::string gCacheDir;

constexpr char kCacheMagic[4] = {'C', 'W', 'F', '1'};

std::string cacheKey(const std::string& path, int buckets) {
    std::error_code ec;
    const auto mtime = std::filesystem::last_write_time(path, ec);
    const auto stamp = ec ? 0 : static_cast<std::int64_t>(mtime.time_since_epoch().count());
    return path + '|' + std::to_string(stamp) + '|' + std::to_string(buckets);
}

std::uint64_t fnv1a(const std::string& text) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (const unsigned char c : text) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::string hex64(std::uint64_t value) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i) {
        out[static_cast<std::size_t>(i)] = digits[value & 0xF];
        value >>= 4;
    }
    return out;
}

std::string diskPath(const std::string& key) {
    std::string dir;
    {
        std::lock_guard lock(gDirMutex);
        dir = gCacheDir;
    }
    if (dir.empty())
        return {};
    return dir + "/" + hex64(fnv1a(key)) + ".wfp";
}

std::vector<float> readDisk(const std::string& file, int buckets) {
    if (file.empty() || buckets <= 0)
        return {};
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return {};
    char magic[4]{};
    std::int32_t count = 0;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
    if (!in || std::memcmp(magic, kCacheMagic, 4) != 0 || count != buckets)
        return {};
    std::vector<float> peaks(static_cast<std::size_t>(buckets));
    in.read(reinterpret_cast<char*>(peaks.data()),
            static_cast<std::streamsize>(peaks.size() * sizeof(float)));
    if (!in)
        return {};
    // A damaged file must never produce nonsense bars; anything outside 0..1 is ignored.
    for (const float v : peaks)
        if (!(v >= 0.0F && v <= 1.0001F))
            return {};
    return peaks;
}

void writeDisk(const std::string& file, const std::vector<float>& peaks) {
    if (file.empty() || peaks.empty())
        return;
    const auto parent = std::filesystem::path(file).parent_path();
    std::error_code ec;
    if (!parent.empty())
        std::filesystem::create_directories(parent, ec);
    // Unique temp name per call: several decode workers can finish different tracks at once.
    static std::atomic<std::uint64_t> counter{0};
    const std::string temp = file + ".tmp" + std::to_string(counter.fetch_add(1));
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out)
            return;
        const auto count = static_cast<std::int32_t>(peaks.size());
        out.write(kCacheMagic, 4);
        out.write(reinterpret_cast<const char*>(&count), sizeof(count));
        out.write(reinterpret_cast<const char*>(peaks.data()),
                  static_cast<std::streamsize>(peaks.size() * sizeof(float)));
        if (!out) {
            out.close();
            std::filesystem::remove(temp, ec);
            return;
        }
    }
    std::filesystem::rename(temp, file, ec);
    if (ec) {
        // Windows cannot rename over an existing file; replace it explicitly.
        ec.clear();
        std::filesystem::remove(file, ec);
        ec.clear();
        std::filesystem::rename(temp, file, ec);
        if (ec)
            std::filesystem::remove(temp, ec);
    }
}

void remember(const std::string& key, const std::vector<float>& peaks) {
    std::lock_guard lock(gCacheMutex);
    gCache.push_back({key, peaks});
    while (gCache.size() > kCacheEntries)
        gCache.pop_front();
}
} // namespace

void setWaveformCacheDir(const std::string& dir) {
    std::lock_guard lock(gDirMutex);
    gCacheDir = dir;
}

void clearWaveformMemoryCache() {
    std::lock_guard lock(gCacheMutex);
    gCache.clear();
}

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
    const auto file = diskPath(key);
    if (auto cached = readDisk(file, buckets); !cached.empty()) {
        remember(key, cached);
        return cached;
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
        writeDisk(file, peaks);
        remember(key, peaks);
    }
    return peaks;
}

} // namespace cadence
