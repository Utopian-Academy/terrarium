// Diagnostic proposal, uncompiled until an exclusive verification window.
// Compile this same fixture against OLD and NEW exact core.cpp include paths.
// The included production TU exposes its static stepWater without a new ABI.
#include <cstddef>
#include <cstdlib>
#include <new>
#include <cstdio>
#include <cstring>
namespace allocation_probe {
thread_local bool enabled=false;
thread_local size_t calls=0,bytes=0;
}
void* operator new(std::size_t size){
 if(allocation_probe::enabled){++allocation_probe::calls;allocation_probe::bytes+=size;}
 if(void* p=std::malloc(size?size:1))return p;
 throw std::bad_alloc();
}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete[](void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
void operator delete[](void* p,std::size_t) noexcept {std::free(p);}
#include "terrarium_core.cpp"

static void require(bool ok,const char* message){if(!ok){std::fprintf(stderr,"FAIL %s\n",message);std::exit(1);}}
static void mix(uint64_t& h,uint64_t n){h^=n;h*=1099511628211ull;}
static uint64_t digest(const World& w,const Rng& r){
 uint64_t h=14695981039346656037ull;
 mix(h,r.state);mix(h,uint64_t(w.biome));mix(h,w.island);
 // Value-based ordered hashes: no object padding or allocator addresses.
 for(int y=0;y<H;++y)for(int x=0;x<W;++x){
  mix(h,w.water[y][x]);mix(h,w.moist[y][x]);mix(h,w.height[y][x]);
  mix(h,uint8_t(w.terrain[y][x]));mix(h,uint8_t(w.entities[y][x]));mix(h,uint8_t(w.overlay[y][x]));
 }
 for(const auto& s:w.springs){mix(h,uint64_t(s.first));mix(h,uint64_t(s.second));}
 return h;
}
int main(int argc,char** argv){
 bool requireZero=argc==2&&std::strcmp(argv[1],"--require-zero")==0;
 require(argc==1||requireZero,"argument");
 uint64_t aggregate=14695981039346656037ull;size_t counts=0,bytes=0,steps=0;
 // All biomes, island/ordinary, three seeds and distinct water states.
 // Force varying weather/wind to exercise each branch, but never alter
 // the matched source RNG schedule inside the measured function.
 for(int b=0;b<BIOME_COUNT;++b)for(int island=0;island<2;++island)for(int mode=0;mode<3;++mode){
  const uint32_t seed=4242u+uint32_t(b)*31u+uint32_t(mode)*911u;
  TerrariumCoreState context;TerrariumCoreScope bind(context);World w;w.island=island!=0;
  Rng rng(seed);seedWorld(w,rng,Biome(b));
  if(mode==1){for(auto& row:w.water)std::fill(row.begin(),row.end(),0);w.springs.clear();}
  if(mode==2){for(int y=0;y<H;++y)for(int x=0;x<W;++x)w.water[y][x]=uint8_t((x+3*y)%8);}
  w.wind.dx=mode-1;w.wind.dy=1;w.wind.strength=mode*2;
  w.weather.state=mode==0?CLEAR:mode==1?RAIN:STORM;w.weather.rainStrength=mode==0?0.f:mode==1?.5f:1.f;
  const auto terrain=w.terrain,entities=w.entities,overlay=w.overlay;const auto height=w.height;const auto springs=w.springs;
  for(int t=0;t<12;++t){
   allocation_probe::calls=allocation_probe::bytes=0;allocation_probe::enabled=true;
   stepWater(w,rng);
   allocation_probe::enabled=false;
   const size_t c=allocation_probe::calls,mem=allocation_probe::bytes;
   if(requireZero)require(c==0,"ordinary C++ allocation in optimized stepWater");
   require(w.terrain==terrain&&w.entities==entities&&w.overlay==overlay&&w.height==height&&w.springs==springs,"non-water input changed");
   for(const auto& row:w.water)for(auto d:row)require(d<=7,"depth bound");
   const uint64_t h=digest(w,rng);mix(aggregate,h);counts+=c;bytes+=mem;++steps;
   std::printf("STATE %d %d %d %d %016llx\n",b,island,mode,t,(unsigned long long)h);
   std::printf("ALLOC %d %d %d %d %zu %zu\n",b,island,mode,t,c,mem);
  }
 }
 std::printf("SUMMARY dims=%dx%d steps=%zu digest=%016llx allocations=%zu bytes=%zu\n",W,H,steps,(unsigned long long)aggregate,counts,bytes);
}
