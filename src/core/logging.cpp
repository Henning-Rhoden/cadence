#include "logging.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>

namespace cadence {

namespace {
std::atomic<LogLevel> gLevel{LogLevel::Info};
std::mutex gMutex;

const char* levelName(LogLevel l) noexcept {
    switch (l) {
    case LogLevel::Debug:
        return "debug";
    case LogLevel::Info:
        return "info";
    case LogLevel::Warning:
        return "warn";
    case LogLevel::Error:
        return "error";
    }
    return "?";
}

std::string timestamp() {
    using clock = std::chrono::system_clock;
    const auto now = clock::now();
    const std::time_t secs = clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &secs);
#else
    localtime_r(&secs, &tm);
#endif
    char buf[32]{};
    std::snprintf(buf, sizeof buf, "%02d:%02d:%02d.%03d", tm.tm_hour, tm.tm_min, tm.tm_sec,
                  static_cast<int>(ms.count()));
    return buf;
}
} // namespace

void setLogLevel(LogLevel level) noexcept {
    gLevel.store(level, std::memory_order_relaxed);
}

LogLevel logLevel() noexcept {
    return gLevel.load(std::memory_order_relaxed);
}

void log(LogLevel level, std::string_view message) {
    if (level < logLevel())
        return;
    const std::string line = std::format("[{}] {:<5} {}\n", timestamp(), levelName(level), message);
    std::lock_guard lock(gMutex);
    std::fwrite(line.data(), 1, line.size(), stderr);
    std::fflush(stderr);
}

} // namespace cadence
