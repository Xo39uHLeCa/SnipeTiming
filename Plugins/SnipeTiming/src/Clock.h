// Clock.h - one monotonic millisecond clock for the timer, the bind timeout and
// the status pill. steady_clock maps to QueryPerformanceCounter on Windows.
#pragma once

#include <chrono>
#include <cstdint>

namespace SnipeTiming {

inline uint64_t NowMs() {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

}  // namespace SnipeTiming
