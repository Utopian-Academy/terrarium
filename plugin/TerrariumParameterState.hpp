// Host-side parameter mailbox. The setter is called from host audio/control
// threads and must never seed a world, mutate simulation state or allocate.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

// Keep these ordinal values stable: VST3, CLAP and LV2 store them in projects.
enum TerrariumParam : std::uint32_t {
  kParamTps = 0, kParamBiome, kParamChaos, kParamRainChance,
  kParamSpawnChance, kParamMutation, kParamDrift, kParamNoteLen,
  kParamHoldChance, kParamRootKey, kParamScale, kParamReseed, kParamCount
};

class TerrariumParameterState {
public:
  struct Range { float min, max; bool integer; };

  explicit TerrariumParameterState(int biomeCount, int defaultTps)
      : ranges_{{{1,30,true},{0,float(biomeCount-1),true},
                 {0,2,false},{0,2,false},{0,2,false},{0,2,false},{0,2,false},
                 {.1f,2.5f,false},{0,.5f,false},{0,11,true},{0,6,true},{0,1,true}}} {
    constexpr std::array<float,kParamCount> defaults{
      6.f,0.f,1.f,1.f,1.f,1.f,1.f,1.f,.06f,0.f,3.f,0.f};
    for (std::uint32_t i=0;i<kParamCount;++i)
      values_[i].store(defaults[i],std::memory_order_relaxed);
    set(kParamTps,static_cast<float>(defaultTps));
  }
  Range range(std::uint32_t i) const { return ranges_[i]; }
  float get(std::uint32_t i) const {
    if (i>=kParamCount || i==kParamReseed) return 0.f;
    return values_[i].load(std::memory_order_relaxed);
  }
  void set(std::uint32_t i,float value) {
    if (i>=kParamCount || !std::isfinite(value)) return;
    if (i==kParamReseed) {
      if (value>.5f) reseed_.store(true,std::memory_order_release);
      return;
    }
    const auto r=ranges_[i];
    value=std::clamp(value,r.min,r.max);
    if (r.integer) value=std::floor(value+.5f);
    values_[i].store(value,std::memory_order_relaxed);
  }
  // Only the DSP calls this, at a simulation tick. A trigger is sticky until
  // consumed (the host's return to zero does not cancel it). Repeated writes
  // before a tick request one reseed, not one expensive world per message.
  bool takeReseed() { return reseed_.exchange(false,std::memory_order_acq_rel); }
private:
  static_assert(std::atomic<float>::is_always_lock_free,"Host mailbox must be lock-free");
  static_assert(std::atomic<bool>::is_always_lock_free,"Trigger mailbox must be lock-free");
  const std::array<Range,kParamCount> ranges_;
  std::array<std::atomic<float>,kParamCount> values_{};
  std::atomic<bool> reseed_{false};
};
