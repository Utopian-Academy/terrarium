// Actual shared renderer over a fixed water shelf; isolates surf from
// ecology, animals and evolving weather. All RGB values sampled at 1ms.
#include "terrarium_pixelview.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
struct Sample {int x,y,d; PixelviewRGB prior{}; int low=255,high=0;};
static int diff(PixelviewRGB a,PixelviewRGB b){return std::max({std::abs(int(a.r)-int(b.r)),std::abs(int(a.g)-int(b.g)),std::abs(int(a.b)-int(b.b))});}
struct Stats {
 int maxStep=0,maxRange=0,peak=0,x=0,y=0;
 double mean=0,time=0;
 unsigned long long n=0,bright=0;
 uint64_t hash=1469598103934665603ull;
 PixelviewRGB before{},after{};
};
int main(int argc,char** argv){
 const bool verify=argc>3&&std::strcmp(argv[3],"--verify")==0;
 const double start=argc>1?std::strtod(argv[1],nullptr):2.;
 const uint32_t seed=argc>2?uint32_t(std::strtoul(argv[2],nullptr,10)):992u;
 g_daynightMode=0;
 World w;Rng rng(seed);seedWorld(w,rng,MEADOW);
 w.cloudOpacity=0.f;w.wind={1,0,5};w.weather=Weather{};
 constexpr std::array<int,6> depths={1,2,3,4,5,7};
 for(int y=0;y<H;++y)for(int x=0;x<W;++x){
    w.terrain[y][x]='.';w.water[y][x]=depths[std::min<size_t>(5,size_t(y)*6/H)];
    w.entities[y][x]=w.overlay[y][x]=' ';w.height[y][x]=100;
 }
 std::vector<Sample> cells;
 for(int band=0;band<6;++band)for(int y=band*H/6+5;y<(band+1)*H/6-5;y+=7)
    for(int x=8;x<W-8;x+=7)cells.push_back({x,y,depths[band]});
 std::array<Stats,8> stats{};
 const auto before=std::clock();
 for(int k=0;k<=8000;++k){
    double t=start+k*.001;
    for(auto& s:cells){
      auto c=pixelviewCellColor(w,s.x,s.y,200,t);
      auto& v=stats[s.d];
      if(k){int delta=diff(s.prior,c);if(delta>v.maxStep){
         v.maxStep=delta;v.x=s.x;v.y=s.y;v.time=t;v.before=s.prior;v.after=c;
      }}
      s.prior=c;s.low=std::min(s.low,int(c.g));s.high=std::max(s.high,int(c.g));
      for(auto channel:{c.r,c.g,c.b}){v.hash^=channel;v.hash*=1099511628211ull;}
      v.mean+=c.g;v.peak=std::max(v.peak,int(c.g));++v.n;v.bright+=c.g>=145;
    }
 }
 for(const auto& s:cells)stats[s.d].maxRange=std::max(stats[s.d].maxRange,s.high-s.low);
 for(int d:depths){
   auto& v=stats[d];
   std::printf("depth=%d maxStep=%d time=%.3f cell=%d,%d rgb=%d,%d,%d -> %d,%d,%d range=%d meanG=%.4f peakG=%d bright=%llu samples=%llu digest=%016llx\n",
    d,v.maxStep,v.time,v.x,v.y,v.before.r,v.before.g,v.before.b,v.after.r,v.after.g,v.after.b,v.maxRange,v.mean/v.n,v.peak,v.bright,v.n,(unsigned long long)v.hash);
 }
 std::printf("seed=%u start=%.3f cpu_seconds=%.3f\n",seed,start,double(std::clock()-before)/CLOCKS_PER_SEC);
 if(verify){
   for(int d:depths)if(!stats[d].n||stats[d].maxStep>25)return 1;
   for(int d:{3,4})if(stats[d].peak<235||stats[d].maxRange<100||stats[d].bright<100)return 2;
 }
 return 0;
}
