// Pico wall-clock pacing only. The world advances at most once per loop;
// missed deadlines are not paid back as a burst of ecological ticks.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

class PicoTickPacer {
public:
  PicoTickPacer(uint64_t now, uint64_t frequency) noexcept
      : last_(now), frequency_(std::max<uint64_t>(1, frequency)) {}

  // Ceiling rather than 1000/tps integer truncation: never schedule faster
  // than the requested rational rate on this performance counter.
  uint64_t period(int tps) const noexcept {
    const auto r = uint64_t(std::clamp(tps, 1, 240));
    return frequency_ / r + (frequency_ % r != 0);
  }

  bool takeDue(uint64_t now, int tps) noexcept {
    // Unsigned subtraction also covers a full-width counter wrap once.
    if (now - last_ < period(tps)) return false;
    last_ = now;
    return true;
  }

  uint32_t delayMs(uint64_t now, int tps, bool idle) const noexcept {
    if (idle) return 40u;  // paused/calibration poll, as before
    const uint64_t elapsed = now - last_;
    const uint64_t budget = period(tps);
    // An overrun needs an OS yield, not another 15ms period.
    if (elapsed >= budget) return 1u;
    // Round upward, never busy-spin near the deadline. Capping at 15ms
    // retains the existing control/event/ambient polling responsiveness.
    const double ms = 1000.0 * double(budget - elapsed) / double(frequency_);
    return uint32_t(std::clamp(std::ceil(ms), 1.0, 15.0));
  }

private:
  uint64_t last_;
  uint64_t frequency_;
};
