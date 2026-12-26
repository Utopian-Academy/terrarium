#include "TerrariumParameterState.hpp"
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <thread>

static void require(bool ok,const char* why) {
  if(!ok){std::cerr<<"FAIL parameter mailbox: "<<why<<'\n';std::exit(1);}
}
int main() {
  TerrariumParameterState state(9,6);
  require(kParamCount==12 && kParamReseed==11 && kParamScale==10,"stable ABI indices");
  require(state.get(kParamTps)==6 && state.get(kParamScale)==3,"default values");
  for (std::uint32_t i=0;i<kParamReseed;++i) {
    const auto r=state.range(i);
    state.set(i,std::numeric_limits<float>::max());
    require(state.get(i)==r.max,"clamp before cast");
    state.set(i,-std::numeric_limits<float>::max());
    require(state.get(i)==r.min,"clamp negative");
    state.set(i,std::numeric_limits<float>::quiet_NaN());
    state.set(i,std::numeric_limits<float>::infinity());
    require(state.get(i)==r.min,"ignore nonfinite");
    state.set(i,r.min+.33f);
    auto expect=r.integer?std::floor(std::clamp(r.min+.33f,r.min,r.max)+.5f):std::clamp(r.min+.33f,r.min,r.max);
    require(state.get(i)==expect,"round only integer parameters");
  }
  state.set(999,1.f);
  require(state.get(999)==0.f,"unknown index");
  for (int i=0;i<100000;++i) {
    state.set(kParamBiome,static_cast<float>(i%9));
    state.set(kParamReseed,1.f);
  }
  state.set(kParamReseed,0.f);
  require(state.get(kParamBiome)==0 && state.get(kParamReseed)==0,"latest biome and momentary trigger");
  require(state.takeReseed() && !state.takeReseed(),"all pending reseeds coalesce once");
  state.set(kParamReseed,std::numeric_limits<float>::quiet_NaN());
  require(!state.takeReseed(),"invalid trigger ignored");
  std::atomic<bool> done{false};
  std::thread producer([&]{
    for(int i=0;i<100000;++i) {
      state.set(kParamRootKey,static_cast<float>(i%12));
      state.set(kParamReseed,1.f);
    }
    done.store(true,std::memory_order_release);
  });
  int consumed=0;
  while(!done.load(std::memory_order_acquire)) {
    float v=state.get(kParamRootKey);
    require(v>=0 && v<=11 && std::floor(v)==v,"concurrent readback bounded");
    if(state.takeReseed())++consumed;
  }
  producer.join();
  if(state.takeReseed())++consumed;
  require(consumed>0 && consumed<=100000 && state.get(kParamRootKey)==3,"concurrent requests");
  require(!state.takeReseed(),"no phantom trigger");
  std::cout<<"PASS plugin parameter mailbox: all bounds, invalid values, trigger coalescing and concurrent readback\n";
}
