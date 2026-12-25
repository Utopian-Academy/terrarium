// Bridge between plugin DSP (owns/steps World) and UI. Never wait for the
// editor on the DSP side: when the editor is copying, skip a visual frame.
// The engine remains process-global, one instance per host process.
// CLAP/VST3 share this single module; LV2's separate UI is still unconnected.
#pragma once
#include "terrarium_core.hpp"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>
#include <algorithm>

struct TerrariumViewBridge {
  explicit TerrariumViewBridge(size_t cells):pixels(cells,0xFF000000u){}
  std::mutex mutex;
  // Allocate at module initialization, never inside DSP callback.
  std::vector<uint32_t> pixels;
  std::atomic<uint32_t> sequence{0};
  std::atomic<int> viewers{0};
  std::atomic<int> tick{0};
  std::atomic<int> biome{0};
  std::atomic<int> weather{0};

  template<class Draw>
  bool tryPublish(Draw draw,int t,int b,int w){
    std::unique_lock<std::mutex> lk(mutex,std::try_to_lock);
    if(!lk.owns_lock())return false;
    draw(pixels);
    tick.store(t,std::memory_order_relaxed);
    biome.store(b,std::memory_order_relaxed);
    weather.store(w,std::memory_order_relaxed);
    sequence.fetch_add(1,std::memory_order_release);
    return true;
  }
  // Editor-only operation. Each viewer tracks its own generation: no
  // destructive dirty flag, so two editor windows don't consume one frame.
  bool copyIfNew(std::vector<uint32_t>& local,uint32_t& seen){
    std::lock_guard<std::mutex> lk(mutex);
    uint32_t current=sequence.load(std::memory_order_relaxed);
    if(current==seen||local.size()!=pixels.size())return false;
    std::copy(pixels.begin(),pixels.end(),local.begin());
    seen=current;
    return true;
  }
};
inline TerrariumViewBridge g_terrariumView(size_t(W)*H);
