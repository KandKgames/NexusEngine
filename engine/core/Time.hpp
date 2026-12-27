#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
namespace nexus {
/// Fixed 60 Hz simulation. Clamp stalls to 250 ms to limit catch-up work.
class Time {
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous = Clock::now();
    double remainder{};
    std::uint64_t ticks{};

  public:
    static constexpr double step = 1.0 / 60;
    double sample() {
        auto now = Clock::now();
        double dt = std::chrono::duration<double>(now - previous).count();
        previous = now;
        return dt;
    }
    template <class F> void advance(double dt, F&& update) {
        remainder += std::clamp(dt, 0., 0.25);
        while (remainder >= step) {
            remainder -= step;
            ++ticks;
            update(static_cast<float>(step));
        }
    }
    double alpha() const { return remainder / step; }
    std::uint64_t count() const { return ticks; }
};
} // namespace nexus
