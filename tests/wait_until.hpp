#pragma once

#include <chrono>
#include <thread>
#include <utility>

namespace testutil {

/// Waits until `ready()` returns true, or `timeout` runs out. Returns the final result of
/// `ready()`.
///
/// The engine and the scanner work on their own threads, so a test can only poll for a state.
/// Centralising the poll loop keeps every test on the same (generous) timeout instead of the
/// hand-tuned retry counts that used to differ per test case.
template <typename Ready>
bool waitUntil(Ready&& ready, std::chrono::milliseconds timeout = std::chrono::milliseconds(10000),
               std::chrono::milliseconds step = std::chrono::milliseconds(10)) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    for (;;) {
        if (std::forward<Ready>(ready)())
            return true;
        if (std::chrono::steady_clock::now() >= deadline)
            return false;
        std::this_thread::sleep_for(step);
    }
}

} // namespace testutil
