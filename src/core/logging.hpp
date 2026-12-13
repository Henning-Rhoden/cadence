#pragma once
#include <cstdint>
#include <format>
#include <string_view>
#include <utility>

namespace cadence {

/// Minimal Qt-free logging. Everything goes to stderr, prefixed with a timestamp and level.
/// The engine, decoder, database and scanner all report problems here instead of failing silently.
enum class LogLevel : std::uint8_t { Debug, Info, Warning, Error };

void setLogLevel(LogLevel level) noexcept;
[[nodiscard]] LogLevel logLevel() noexcept;
void log(LogLevel level, std::string_view message);

template <typename... Args>
void logf(LogLevel level, std::format_string<Args...> fmt, Args&&... args) {
    log(level, std::format(fmt, std::forward<Args>(args)...));
}

} // namespace cadence
