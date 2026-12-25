// Tests the interaction between the four independent draft lanes together,
// rather than inferring successful integration from their individual tests.
#include "terrarium_core.hpp"
#include "terrarium_pixelview.hpp"
#include "terrarium_patch.hpp"
#include "terrarium_app.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <memory>
#include <chrono>
#include <filesystem>
static void check(bool ok,const char* what){if(!ok){std::fprintf(stderr,"FAIL: %s\n",what);std::exit(1);}}
static uint64_t digest(const World& w,const Rng& r){
  uint64_t h=r.state;
  auto add=[&](uint64_t x){h=(h^x)*1099511628211ull;};
  add(w.worldSeed);add(w.wind.dx);add(w.wind.dy);add(w.wind.strength);
  for(int y=0;y<H;++y)for(int x=0;x<W;++x){add(w.height[y][x]);add(w.water[y][x]);add(w.terrain[y][x]);add(w.entities[y][x]);add(w.moist[y][x]);}
  for(auto p:w.springs){add(p.first);add(p.second);}
  for(auto a:w.agents){add(a.id);add(a.x);add(a.y);add(a.glyph);add(a.species);}
  return h;
}
int main(){
  check(MOD_N==72&&!std::strcmp(g_modName[0],"water_view")&&!std::strcmp(g_modName[69],"sky_wonder")
       &&!std::strcmp(g_modName[70],"soil_moisture")&&!std::strcmp(g_modName[71],"rain_shadow"),"mod IDs retained");
  int cases=0;
  for(int b=0;b<BIOME_COUNT;++b)for(int i=0;i<2;++i)for(int k=0;k<2;++k){
    auto a=std::make_unique<World>(),d=std::make_unique<World>();
    Rng ra(7301u+k),rd(7301u+k);
    a->island=d->island=i;a->watersheds=d->watersheds=true;a->microclimates=d->microclimates=true;
    seedWorld(*a,ra,Biome(b));seedWorld(*d,rd,Biome(b));
    check(digest(*a,ra)==digest(*d,rd),"combined feature seed deterministic");
    bool eligible=b!=CITY&&b!=OCEAN&&b!=SKY;
    check(a->climate.valid()==eligible,"climate eligibility after combined seed");
    std::string banner;
    // Rendering and presentation motion in one world must not change the
    // deterministic simulation or consume RNG compared to its hidden twin.
    // Simulations have legacy global event state; clear after each tick.
    for(int t=1;t<=12;++t){
      step(*a,ra,banner,t);g_stepEvents.clear();
      (void)pixelviewCellColor(*a,W/2,H/2,t,double(t)*.085);
      step(*d,rd,banner,t);g_stepEvents.clear();
      // Shared process globals in the existing engine can affect paired
      // worlds, so compare the RNG immediately across the renderer call
      // below, not claim independent instances are safe.
      auto before=digest(*a,ra);
      for(int y=0;y<H;y+=8)for(int x=0;x<W;x+=8)(void)pixelviewCellColor(*a,x,y,t,double(t)*.085);
      check(before==digest(*a,ra),"rendering leaves simulation and RNG intact");
      updateModPool(*a,t,W,H);
      for(float v:g_modVal)check(std::isfinite(v)&&v>=-1&&v<=1,"all modulation values bounded");
      check(eligible||(!g_modVal[70]&&!g_modVal[71]),"special world new mod values neutral");
    }
    for(int y=0;y<H;++y)for(int x=0;x<W;++x)check(a->water[y][x]<=7,"combined dynamic water bound");
    ++cases;
  }
  auto path=(std::filesystem::temp_directory_path()/("terrarium-integrated-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string();
  int root=4,scale=2;
  g_modMap[0].src=69;g_modMap[1].src=70;g_modMap[2].src=71;
  check(savePatch(path,root,scale),"save combined legacy/new source IDs");
  g_modMap[0].src=g_modMap[1].src=g_modMap[2].src=0;
  check(loadPatch(path,root,scale)&&g_modMap[0].src==69&&g_modMap[1].src==70&&g_modMap[2].src==71,
        "v1 patch roundtrip retains old/new indices");
  std::filesystem::remove(path);
  std::printf("PASS integrated %dx%d: %d combined-world cases, deterministic seeding, render/RNG isolation, 72 finite sources, v1 patch indices.\n",W,H,cases);
}
