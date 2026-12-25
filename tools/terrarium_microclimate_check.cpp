// Headless climate dynamics and append-only modulation contract.
#include "terrarium_core.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <chrono>
#include <cstring>
using namespace terrarium::microclimate;
static void check(bool ok,const char* what){if(!ok){std::fprintf(stderr,"FAIL %s\n",what);std::exit(1);}}
static uint64_t digest(const World& w,const Rng& r){
 uint64_t h=r.state;
 auto add=[&](uint64_t v){h=(h^v)*1099511628211ull;};
 for(int y=0;y<H;++y)for(int x=0;x<W;++x){add(w.height[y][x]);add(w.water[y][x]);add(w.terrain[y][x]);add(w.moist[y][x]);}
 return h;
}
int main(){
 check(MOD_N==72&&!std::strcmp(g_modName[69],"sky_wonder")&&!std::strcmp(g_modName[70],"soil_moisture")&&!std::strcmp(g_modName[71],"rain_shadow"),"append only");
 std::vector<std::vector<uint8_t>> z(9,std::vector<uint8_t>(25,70)),water=z;
 for(auto& r:water)for(auto& v:r)v=0;
 auto flat=build(z,water,25,9);
 for(auto& m:flat.rain)for(auto v:m)check(v==0,"flat land neutral");
 for(auto& r:z)for(int x=0;x<25;++x)r[x]=uint8_t(70+std::max(0,100-std::abs(x-12)*20));
 const auto c=build(z,water,25,9);
 check(c.rain[0][4*25+9]>0 && c.rain[0][4*25+15]<0,"windward lift and lee shadow");
 check(c.rain[1][4*25+9]<0 && c.rain[1][4*25+15]>0,"wind reversal swaps sides");
 check(exposure(c,0,4*25+15,0)==0 && exposure(c,0,4*25+15,5)<0,"calm neutral/full wind strongest");
 check(thermalOffset(20)>thermalOffset(128)&&thermalOffset(128)>thermalOffset(240),"altitude cooling");
 float lo[2]={2,2},hi[2]={-2,-2};double enabled=0,legacy=0;
 int active=0,distinct=0;
 for(int b=0;b<BIOME_COUNT;++b)for(int k=0;k<2;++k){
   using clock=std::chrono::steady_clock;
   auto a=std::make_unique<World>(),v=std::make_unique<World>(),v2=std::make_unique<World>();
   Rng ra(998+k),rv(998+k),r2(998+k);v->microclimates=v2->microclimates=true;
   seedWorld(*a,ra,Biome(b));seedWorld(*v,rv,Biome(b));seedWorld(*v2,r2,Biome(b));
   bool supported=b!=CITY&&b!=OCEAN&&b!=SKY;
   check(v->climate.valid()==supported&&!a->climate.valid(),"opt-in eligible biomes only");
   check(digest(*v,rv)==digest(*v2,r2),"climate seed independent deterministic");
   if(!supported){check(digest(*a,ra)==digest(*v,rv),"nonland exact fallback");continue;}
   ++active;distinct+=digest(*a,ra)!=digest(*v,rv);
   std::string banner;auto t=clock::now();
   for(int tick=0;tick<24;++tick){step(*a,ra,banner,tick);g_stepEvents.clear();updateModPool(*a,tick,W,H);}
   legacy+=std::chrono::duration<double,std::milli>(clock::now()-t).count();
   t=clock::now();
   for(int tick=0;tick<24;++tick){
     // Exercise calm/rain and wind reversal without requiring an external forecast.
     v->weather.state=RAIN;v->weather.rainStrength=0.9f;v->wind={tick<12?1:-1,0,5};
     step(*v,rv,banner,tick+1);g_stepEvents.clear();updateModPool(*v,tick,W,H);
     for(int i=0;i<2;++i){float q=g_modVal[70+i];check(q>=-1&&q<=1,"bounded modulation");lo[i]=std::min(lo[i],q);hi[i]=std::max(hi[i],q);}
   }
   enabled+=std::chrono::duration<double,std::milli>(clock::now()-t).count();
   for(int y=0;y<H;++y)for(int x=0;x<W;++x)check(v->water[y][x]<=7,"water bounded");
   updateModPool(*a,5,W,H);check(g_modVal[70]==0&&g_modVal[71]==0,"disabled new sources neutral");
 }
 check(active==12&&distinct==12,"all supported land seeds differentiated");
 check(hi[0]-lo[0]>.12f&&hi[1]-lo[1]>.12f,"both modulations actually vary");
 std::printf("PASS %dx%d, 12 land cases, soil %.3f..%.3f shadow %.3f..%.3f, avg tick+mods legacy %.3fms / opt-in %.3fms (rain + strong wind forced; not like-for-like)\n",W,H,lo[0],hi[0],lo[1],hi[1],legacy/(active*24),enabled/(active*24));
}
