// Actual shared renderer, unscoped original-getter path versus one immutable
// Pico frame scope. No DAW/SDL or wall-clock performance claims.
#include "terrarium_pixelview.hpp"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <thread>
#include <chrono>
#include <vector>
#include <cstring>
namespace fs=std::filesystem;
static void require(bool b,const char* what){if(!b){std::fprintf(stderr,"FAIL frame inputs: %s\n",what);std::exit(1);}}
static uint64_t total(const PixelviewInputCounts& c){
  return c.brightness+c.contrast+c.lift+c.harmony+c.swell+c.bg+c.daylight+c.season+c.weather;
}
struct Frame {std::vector<uint32_t> pixels; PixelviewInputCounts counts;};
static Frame render(World& w,int tick,double t,int panel,bool circle,PixelviewCacheState& cache,bool scoped){
  PixelviewCacheScope bind(cache);Frame f; f.pixels.assign(size_t(panel)*panel,0xff000000u);
  pixelviewInputCounts={};const int ox=(W-panel)/2,oy=(H-panel)/2;
  const float center=float(panel-1)*.5f,rad=float(panel)*.5f;
  auto draw=[&]{
    for(int y=0;y<panel;++y)for(int x=0;x<panel;++x){
      const float dx=float(x)-center,dy=float(y)-center,dist=std::sqrt(dx*dx+dy*dy);
      if(circle&&dist>rad)continue;
      auto c=pixelviewCellColor(w,ox+x,oy+y,tick,t);
      if(circle&&dist>rad-1.5f){const float a=(rad-dist)/1.5f;
        c.r=uint8_t(float(c.r)*a);c.g=uint8_t(float(c.g)*a);c.b=uint8_t(float(c.b)*a);}
      f.pixels[size_t(y)*panel+x]=0xff000000u|(uint32_t(c.r)<<16)|(uint32_t(c.g)<<8)|uint32_t(c.b);
    }
  };
  if(scoped){const PixelviewFrameInputScope inputs(tick);draw();}else draw();
  require(pixelviewFrameInputs==nullptr,"scope leaked");
  f.counts=pixelviewInputCounts;return f;
}
static uint64_t digest(const std::vector<uint32_t>& p){
 uint64_t h=14695981039346656037ull;for(auto x:p){h^=x;h*=1099511628211ull;}return h;
}
static void write(const fs::path& path,const std::string& text){std::ofstream f(path,std::ios::binary);f<<text;require(bool(f),"isolated file write");}
int main(){
 const auto nonce=std::chrono::steady_clock::now().time_since_epoch().count();
 auto home=fs::absolute("pico-frame-input-home-"+std::to_string(nonce));
 require(fs::create_directory(home),"create new isolated config dir");
#ifdef _WIN32
 require(_putenv_s("HOME",home.string().c_str())==0,"isolated HOME");
#else
 require(setenv("HOME",home.string().c_str(),1)==0,"isolated HOME");
#endif
 const std::vector<std::pair<std::string,std::string>> knobs={
  {".terrarium-brightness","0.8\n"},{".terrarium-contrast","1.6\n"},
{".terrarium-harmony","0.7\n"},
  {".terrarium-swell","0.44\n"},{".terrarium-bg","oled\n"},
  {".terrarium-weather","code=73\ncloud=92\nwindspeed=18\nwinddir=180\ntemp=-2\nts="+std::to_string(std::time(nullptr))+"\n"}
 };
 for(auto& k:knobs)write(home/k.first,k.second);
 require(displayBrightness()==.8f&&displayContrast()==1.6f&&displayBgMode()==1,"actual file controls");
 require(liveWeatherNow().valid&&liveWeatherNow().snowing,"actual synthetic live snow");
 std::vector<int> panels={140};if(W>=200&&H>=200)panels.push_back(200);
 unsigned pairs=0,boundaryReruns=0;uint64_t oldCalls=0,newCalls=0,oldCivil=0,newCivil=0,all=0;
 for(int mode=0;mode<2;++mode){
 if(mode){
   write(home/".terrarium-brightness","1.5\n");
   std::this_thread::sleep_for(std::chrono::milliseconds(1100));
   require(displayBrightness()==1.0f&&displayLift()==1.5f,"actual lifted brightness profile");
 }
 for(int biome=0;biome<BIOME_COUNT;++biome)
 for(int weather=0;weather<2;++weather)for(int panel:panels)for(bool circle:{false,true}){
   // Fixed simulated phase, or compare the *same civil second* with daily
   // calendar. A real second boundary intentionally creates a new snapshot.
   bool done=false;
   for(int attempt=0;attempt<5&&!done;++attempt){
     TerrariumCoreState c;TerrariumCoreScope bind(c);
     g_daynightMode=mode?2:1;g_seasonMode=mode?1:0;g_weatherMode=weather;
     Rng rng(992);World a;a.island=(biome==TROPICAL);seedWorld(a,rng,Biome(biome));World b=a;
     PixelviewCacheState ac,bc;ac.prepare();bc.prepare();
     const int tick=mode?100:4200;const double t=7.25;
     const auto second=std::time(nullptr);
     auto x=render(a,tick,t,panel,circle,ac,false);
     auto y=render(b,tick,t,panel,circle,bc,true);
     // Same clock and world; compare the whole actual raster, not averaged color.
     if(mode&&std::time(nullptr)!=second){++boundaryReruns;continue;}
     require(x.pixels==y.pixels,"scoped frame differs from original getter path");
     require(a.water==b.water&&a.terrain==b.terrain&&a.entities==b.entities&&a.overlay==b.overlay&&
             a.visualMotion.revision==b.visualMotion.revision&&a.visualMotion.cloudDistance==b.visualMotion.cloudDistance,
             "scope changed world/visual motion");
     require(y.counts.brightness==1&&y.counts.contrast==1&&y.counts.lift==1&&y.counts.harmony==1&&
       y.counts.swell==1&&y.counts.bg==1&&y.counts.daylight==1&&y.counts.season==1&&y.counts.weather==uint64_t(weather),
       "scoped raw getter count");
     oldCalls+=total(x.counts);newCalls+=total(y.counts);
     if(mode){oldCivil+=x.counts.daylight+x.counts.season;newCivil+=y.counts.daylight+y.counts.season;}
     ++pairs;all^=digest(y.pixels);done=true;
   }
   require(done,"could not sample same civil second in bounded attempts");
 }
 }
 write(home/".terrarium-brightness","0.8\n");
 std::this_thread::sleep_for(std::chrono::milliseconds(1100));
 require(displayBrightness()==.8f&&displayLift()==1.0f,"return to attenuated profile");
 // Distinct incoming voyage tick must have its own independent snapshot;
 // nested scopes restore previous state and a paused repaint keeps phase.
 {
   TerrariumCoreState c;TerrariumCoreScope bind(c);g_daynightMode=1;g_seasonMode=0;g_weatherMode=0;
   Rng ra(3),rb(5);World a,b;seedWorld(a,ra,SKY);seedWorld(b,rb,TROPICAL);
   PixelviewCacheState ac,bc;ac.prepare();bc.prepare();
   auto first=render(a,100,2,140,true,ac,true);
   auto next=render(b,4450,2,140,true,bc,true);
   auto restored=render(a,100,2,140,true,ac,true);
   require(first.pixels==restored.pixels,"paused A-B-A world cache/frame changed");
   require(first.pixels!=next.pixels,"distinct voyage world absent");
   const PixelviewFrameInputScope aInputs(100);
   auto aLight=pixelviewFrameDaylight(100);
   {const PixelviewFrameInputScope bInputs(4450);
    auto bLight=pixelviewFrameDaylight(4450);auto ref=daylightNow(4450);
    require(bLight.level==ref.level&&bLight.warm==ref.warm,"incoming day calculation");}
   require(pixelviewFrameDaylight(100).level==aLight.level,"nested scope restore");
   // Old getters poll at most once/sec. A file change cannot tear active
   // frame; next scope after the same existing interval sees new value.
   write(home/".terrarium-brightness","0.35\n");
   std::this_thread::sleep_for(std::chrono::milliseconds(1100));
   require(pixelviewFrameBrightness()==.8f,"control changed within frame");
   {const PixelviewFrameInputScope refreshed(100);
    require(pixelviewFrameBrightness()==.35f,"next frame missed live control refresh");}
   require(pixelviewFrameBrightness()==.8f,"previous frame snapshot changed");
 }
 require(oldCalls>newCalls*100,"insufficient raw getter reduction");
 std::printf("PASS %dx%d %u equal full cropped frames (9 biomes, square/round, simulated/civil, weather); raw getter calls %llu -> %llu; civil getter invocations %llu -> %llu; %u boundary resamples; digest=%016llx\n",
 W,H,pairs,(unsigned long long)oldCalls,(unsigned long long)newCalls,(unsigned long long)oldCivil,(unsigned long long)newCivil,boundaryReruns,(unsigned long long)all);
 std::puts("PASS independent voyage scopes, paused exact frame, live file sampled once next frame after poll interval");
 for(auto& k:knobs)fs::remove(home/k.first);fs::remove(home);
}
