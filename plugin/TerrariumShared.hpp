// Bridge between plugin DSP (owns/steps World) and UI. Never wait for the
// editor on the DSP side: when the editor is copying, skip a visual frame.
// This bridge is used per instance in direct-editor formats, and also as
// the conservative single-instrument fallback in legacy formats.
#pragma once
#include "terrarium_core.hpp"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <memory>
#include <vector>
#include <algorithm>

struct TerrariumViewBridge {
  explicit TerrariumViewBridge(size_t cells)
    :pixels(cells,0xFF000000u),back_(cells,0xFF000000u){}
  std::mutex mutex;
  // Both complete frame buffers are allocated before callback activity.
  std::vector<uint32_t> pixels;
  std::atomic<uint32_t> sequence{0};
  std::atomic<int> viewers{0};
  // A UI cannot obtain its own plugin pointer in the legacy bridge.
  // Keep only the one unambiguous live instrument's identifier. Registry
  // locking/allocation occurs at construction/destruction, never in run().
  uint32_t registerDsp(){
    std::lock_guard<std::mutex> lk(registryMutex_);
    do {++nextId_;} while(nextId_==0||std::find(live_.begin(),live_.end(),nextId_)!=live_.end());
    const auto id=nextId_;
    live_.push_back(id);
    sole_.store(live_.size()==1?id:0,std::memory_order_release);
    return id;
  }
  void unregisterDsp(uint32_t id){
    std::lock_guard<std::mutex> lk(registryMutex_);
    live_.erase(std::remove(live_.begin(),live_.end(),id),live_.end());
    sole_.store(live_.size()==1?live_.front():0,std::memory_order_release);
  }
  uint32_t displayOwner() const {return sole_.load(std::memory_order_acquire);}
  std::atomic<int> tick{0};
  std::atomic<int> biome{0};
  std::atomic<int> weather{0};

  template<class Draw>
  bool tryPublish(Draw draw,int t,int b,int w,uint32_t owner=0){
    // Exactly one producer owns the scratch frame. Legacy owner handoff
    // can overlap a callback; a competing producer must skip, never wait.
    if(writer_.test_and_set(std::memory_order_acquire))return false;
    struct ReleaseWriter {
      std::atomic_flag& flag;
      ~ReleaseWriter(){flag.clear(std::memory_order_release);}
    } release{writer_};
    {
      // Skip early if the editor is already copying.
      std::unique_lock<std::mutex> probe(mutex,std::try_to_lock);
      if(!probe.owns_lock()||(owner!=0&&displayOwner()!=owner))return false;
    }
    // Draw a COMPLETE frame into the private buffer, outside the read
    // mutex. The editor can copy the prior complete frame immediately.
    draw(back_);
    std::unique_lock<std::mutex> lk(mutex,std::try_to_lock);
    if(!lk.owns_lock()||(owner!=0&&displayOwner()!=owner))return false;
    // Do not allocate or copy at publication. Metadata and pixels become
    // visible together; if the UI is copying, this completed frame drops.
    pixels.swap(back_);
    publishedOwner_=owner;
    tick.store(t,std::memory_order_relaxed);
    biome.store(b,std::memory_order_relaxed);
    weather.store(w,std::memory_order_relaxed);
    sequence.fetch_add(1,std::memory_order_release);
    return true;
  }
  // Editor-only operation. Each viewer tracks its own generation: no
  // destructive dirty flag, so two editor windows don't consume one frame.
  bool copyIfNew(std::vector<uint32_t>& local,uint32_t& seen,uint32_t owner=0){
    std::lock_guard<std::mutex> lk(mutex);
    uint32_t current=sequence.load(std::memory_order_relaxed);
    if(current==seen||local.size()!=pixels.size())return false;
    seen=current;
    if(owner!=0&&(publishedOwner_!=owner||displayOwner()!=owner))return false;
    std::copy(pixels.begin(),pixels.end(),local.begin());
    return true;
  }
private:
  std::vector<uint32_t> back_;
  std::atomic_flag writer_=ATOMIC_FLAG_INIT;
  std::mutex registryMutex_;
  std::vector<uint32_t> live_;
  uint32_t nextId_=0,publishedOwner_=0;
  static_assert(std::atomic<uint32_t>::is_always_lock_free,"Editor owner lookup must not lock DSP");
  std::atomic<uint32_t> sole_{0};
};
inline TerrariumViewBridge g_terrariumView(size_t(W)*H);


// A UI retains the frame bridge, not the owning DSP or its mutable World.
// Reference counts change in UI and plugin construction/destruction, not run.
struct TerrariumInstanceView {
  explicit TerrariumInstanceView(size_t cells):frames(cells){}
  TerrariumViewBridge frames;
  std::atomic<bool> producerAlive{true};
};
class TerrariumEditorLease {
public:
  explicit TerrariumEditorLease(std::shared_ptr<TerrariumInstanceView> view={})
    : view_(std::move(view)){
    if(view_)view_->frames.viewers.fetch_add(1,std::memory_order_release);
  }
  ~TerrariumEditorLease(){
    if(view_)view_->frames.viewers.fetch_sub(1,std::memory_order_release);
  }
  TerrariumEditorLease(const TerrariumEditorLease&)=delete;
  TerrariumEditorLease& operator=(const TerrariumEditorLease&)=delete;
  bool alive() const {return view_&&view_->producerAlive.load(std::memory_order_acquire);}
  uint32_t generation() const {return view_?view_->frames.sequence.load(std::memory_order_acquire):0;}
  bool copyIfNew(std::vector<uint32_t>& local,uint32_t& seen){
    return alive()&&view_->frames.copyIfNew(local,seen);
  }
private:
  std::shared_ptr<TerrariumInstanceView> view_;
};
