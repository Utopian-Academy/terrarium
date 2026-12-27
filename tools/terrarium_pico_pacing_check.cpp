#include "terrarium_pico_pacing.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <limits>
static void check(bool ok,const char* why){if(!ok){std::fprintf(stderr,"FAIL Pico pacing: %s\n",why);std::exit(1);}}
constexpr uint64_t Hz=1000000; // microsecond counter, deterministic without SDL
int main(){
  PicoTickPacer p(0,Hz);
  check(p.period(60)==16667,"ceiling period for 60TPS");
  check(p.period(240)==4167,"ceiling period for 240TPS");
  check(p.delayMs(0,1,false)==15,"slow rates cap control poll");
  check(!p.takeDue(16666,60)&&p.takeDue(16667,60),"never early at 60TPS");
  check(p.delayMs(21667,60,false)==12,"sleep remaining under budget");
  check(p.delayMs(33333,60,false)==1,"sub-ms deadline yields");
  check(p.delayMs(67667,60,false)==1,"overrun yields 1ms");
  check(p.takeDue(68667,60)&&!p.takeDue(68667,60),"one tick, no catchup");
  check(!p.takeDue(68668,60),"no immediate duplicate");
  // Change speed using the last tick as anchor, no retroactive credit.
  check(!p.takeDue(78667,30),"slower live rate waits");
  check(p.delayMs(78667,30,false)==15,"idle poll cap on live slowdown");
  check(p.takeDue(78667,120),"faster live rate permits at most one due tick");
  check(!p.takeDue(78667,120),"rate change cannot burst");
  check(p.delayMs(20000000,120,true)==40,"pause/calibration preserve sleep");
  // The caller never takes automatic due ticks when paused. Resume once.
  check(p.takeDue(20000000,120)&&!p.takeDue(20000000,120),"resume no catchup");
  check(p.delayMs(20001000,120,false)==8,"resume sleep remaining");
  // Long uptime and full counter wrap (not a 32-bit SDL millisecond clock).
  PicoTickPacer longRun(4294967296000ull,Hz);
  check(!longRun.takeDue(4294967312666ull,60),"long uptime early tick");
  check(longRun.takeDue(4294967312667ull,60),"long uptime exact deadline");
  const uint64_t mx=std::numeric_limits<uint64_t>::max();
  PicoTickPacer wrap(mx-9999,Hz);
  check(!wrap.takeDue(6666,60)&&wrap.takeDue(6667,60),"64-bit counter wrap");
  check(wrap.delayMs(6667,60,false)==15,"wrapped remaining deadline");
  // Model work observed on the actual board (51ms plus mandatory yield).
  PicoTickPacer slow(0,Hz);uint64_t now=0;int ticks=0;
  for(int i=0;i<100;++i){
    if(slow.takeDue(now,60)){++ticks;now+=51000;}
    uint32_t d=slow.delayMs(now,60,false);check(d>=1&&d<=15,"bounded active sleep");
    now+=uint64_t(d)*1000;
  }
  check(ticks>90&&ticks<=100,"one step per overrun loop");
  // Fast host at maximum rate cannot exceed the configured ticks/second.
  PicoTickPacer fast(0,Hz);now=0;ticks=0;
  while(now<1000000){
    if(fast.takeDue(now,240))++ticks;
    now+=uint64_t(fast.delayMs(now,240,false))*1000;
  }
  check(ticks>0&&ticks<=240,"underbudget maximum rate respected");
  std::printf("PASS Pico deadline pacing: overrun/yield, underbudget, pause, rate, wrap, no catchup, %d ticks in fast 1s\n",ticks);
}
