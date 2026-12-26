// Seasonal continuity and stable desktop palette regression. Runs the actual
// shared pixel renderer and desktop glyph color path without a physical panel.
#include "terrarium_pixelview.hpp"
#include "terrarium_visuals.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
static void check(bool ok,const char* what){if(!ok){std::fprintf(stderr,"FAIL: %s\n",what);std::exit(1);}}
static std::vector<float> frame(World& w,int tick){
 std::vector<float> v;
 for(int y=5;y<H-5;y+=3)for(int x=5;x<W-5;x+=3){auto c=pixelviewCellColor(w,x,y,tick,10.);v.push_back(c.r/255.f);v.push_back(c.g/255.f);v.push_back(c.b/255.f);}
 return v;
}
static float diff(const std::vector<float>& a,const std::vector<float>& b){
 double d=0;check(a.size()==b.size(),"same frame size");for(size_t i=0;i<a.size();++i)d+=std::fabs(a[i]-b[i]);return float(d/a.size());
}
static std::tm date(int year,int month,int day,int hour=0,int min=0,int sec=0){
 std::tm t{};t.tm_year=year-1900;t.tm_mon=month-1;t.tm_mday=day;t.tm_hour=hour;t.tm_min=min;t.tm_sec=sec;return t;
}
static int colorDifference(RGB a,RGB b){return std::abs(int(a.r)-int(b.r))+std::abs(int(a.g)-int(b.g))+std::abs(int(a.b)-int(b.b));}
int main(){
 check(calendarSeasonPosition(date(1970,1,1),1).season==SPRING,"local civil epoch matches UTC day zero");
 auto p=calendarSeasonPosition(date(2026,12,31,23,59,59),1),q=calendarSeasonPosition(date(2027,1,1),1);
 check(q.season==Season((int(p.season)+1)%4)&&p.phase>.999f&&q.phase==0.f,"four-day cycle rolls at local midnight across year");
 p=calendarSeasonPosition(date(2028,2,29,23,59,59),2);q=calendarSeasonPosition(date(2028,3,1),2);
 check(p.season==WINTER&&p.phase>.999f&&q.season==SPRING&&q.phase==0.f,"leap-year calendar boundary");
 check(calendarSeasonPosition(date(2027,2,28,23,59,59),2).phase>.999f,"ordinary February phase at actual end");
 auto m=calendarSeasonPosition(date(2027,4,30,23,59,59),2);
 auto n=calendarSeasonPosition(date(2027,5,1),2);
 check(m.season==SPRING&&n.season==SPRING&&std::fabs(m.phase-n.phase)<.00001f,"month boundaries continuous");
 g_daynightMode=1;float largestWarm=0,largestLevel=0;
 for(int t=1;t<=DAY_TICKS*8;++t){
   auto a=daylightNow(t-1),b=daylightNow(t);
   largestWarm=std::max(largestWarm,std::fabs(a.warm-b.warm));largestLevel=std::max(largestLevel,std::fabs(a.level-b.level));
 }
 check(largestWarm<.01f&&largestLevel<.01f,"full-day level and warmth continuous");
 check(daylightForHour(6.75f).warm==.8f&&daylightForHour(19.75f).warm==1.f,"golden hour peaks unchanged");
 check(std::fabs(daylightForHour(0.f).warm+.6f)<.0001f,"moonlight retained");
 World w;Rng r(1);seedWorld(w,r,MEADOW);
 g_daynightMode=0;
 for(int y=0;y<H;++y)for(int x=0;x<W;++x){w.terrain[y][x]=(x+y)%2?'T':',';w.water[y][x]=0;w.entities[y][x]=' ';w.overlay[y][x]=' ';w.height[y][x]=128;}
 float maxFrame=0,aw=0,ws=0;
 for(int boundary=SEASON_TICKS;boundary<=SEASON_TICKS*4;boundary+=SEASON_TICKS){
   float d=diff(frame(w,boundary-1),frame(w,boundary));
   maxFrame=std::max(maxFrame,d);if(boundary==SEASON_TICKS*3)aw=d;if(boundary==SEASON_TICKS*4)ws=d;
 }
 check(maxFrame<.012f,"actual shared canopy frame continuous at all season edges");
 // Shallow lakes freeze over winter, then retain ice into early spring.
 for(int y=0;y<H;++y)for(int x=0;x<W;++x){w.terrain[y][x]='.';w.water[y][x]=1;}
 float ice=diff(frame(w,3599),frame(w,3600));
 check(ice<.012f,"ice/snow persists into thaw");
 // Same desktop glyph at same world coordinate keeps its hue over a
 // formerly global 12-tick recolor, independently of pan or frame time.
 int changed=0;
 for(int x=0;x<64;++x)for(int y=0;y<24;++y){
   auto a=fgForChar(w,',',SUMMER,.5f,11,x,y),b=fgForChar(w,',',SUMMER,.5f,12,x,y);
   changed+=colorDifference(a,b)!=0;
 }
 check(!changed,"stable flora hue at tick boundary");
 int desktopJump=0;
 for(int s=0;s<4;++s){
   RGB a=fgForChar(w,',',Season(s),1.f,100,3,7);
   RGB b=fgForChar(w,',',Season((s+1)%4),0.f,100,3,7);
   desktopJump=std::max(desktopJump,colorDifference(a,b));
 }
 check(desktopJump<=3,"desktop seasonal RGB tint/light continuous");
 w.wind={1,0,5};float sway0=grassSway01(visualMotionAt(w,20.0),10,10);
 w.wind={-1,0,1};float sway1=grassSway01(visualMotionAt(w,20.01),10,10);
 check(std::fabs(sway0-sway1)<.025f,"grass light sway continuous on reversal");
 // Actual B-key core path: identity at keypress, continuous cloud density,
 // offsets and visual phase, including retargeting while already in motion.
 World b; Rng br(992);seedWorld(b,br,MEADOW);b.wind={1,0,5};
 visualMotionAt(b,100.);
 auto original=b.clouds.field;float bx=b.clouds.offX,by=b.clouds.offY;
 auto randomState=br.state;auto motion=b.visualMotion;
 std::vector<uint8_t> cover;
 for(int y=0;y<H;y+=4)for(int x=0;x<W;x+=4)cover.push_back(adjustedCloudCoverage(b,x,y));
 startBiomeMorph(b);
 check(b.biome==WETLAND && b.clouds.field==original && b.clouds.offX==bx && b.clouds.offY==by && br.state==randomState,"B press preserves cloud field, advective coordinates and RNG");
 check(b.visualMotion.revision==motion.revision && b.visualMotion.cloudDistance==motion.cloudDistance && b.wind.dx==1,"B press preserves visual wind transport");
 size_t k=0;for(int y=0;y<H;y+=4)for(int x=0;x<W;x+=4)check(cover[k++]==adjustedCloudCoverage(b,x,y),"B press preserves all sampled desktop cloud coverage");
 for(int i=0;i<120;++i)visualMotionAt(b,100.+i*.01);
 check(b.biomeMorphT==0.f && b.clouds.field==original,"render-only paused updates cannot advance ecological morph");
 int maxDensity=0;float maxOpacity=0;
 for(int cycle=0;cycle<9;++cycle){
   for(int n=0;n<42;++n){
     auto previous=b.clouds.field;float opacity=b.cloudOpacity;
     advanceBiomeMorph(b);
     for(size_t i=0;i<previous.size();++i)maxDensity=std::max(maxDensity,std::abs(int(previous[i])-int(b.clouds.field[i])));
     maxOpacity=std::max(maxOpacity,std::fabs(opacity-b.cloudOpacity));
   }
   check(!b.biomeMorphActive && b.biomeMorphT==1.f && b.bw.pondDensity==weightsFor(b.biome).pondDensity,"exact morph completion after 42 sim steps");
   auto prior=b.clouds.field;float prevO=b.cloudOpacity,prevBias=b.cloudBias;
   startBiomeMorph(b);
   check(b.clouds.field==prior && b.cloudOpacity==prevO && b.cloudBias==prevBias,"next biome key retains current cloud state");
 }
 check(maxDensity<=2 && maxOpacity<.03f && b.clouds.offX==bx && b.clouds.offY==by,"dense clouds change only gradually and never relocate");
 for(int i=0;i<13;++i)advanceBiomeMorph(b);
 auto partial=b.clouds.field;float opacity=b.cloudOpacity,bias=b.cloudBias,mean=b.cloudClimateMean;
 startBiomeMorph(b);
 check(b.clouds.field==partial && b.cloudOpacity==opacity && b.cloudBias==bias && b.cloudClimateMean==mean,"rapid key retarget starts from current climate");
 std::string banner;float previous=b.biomeMorphT;
 step(b,br,banner,1);
 check(b.biomeMorphT>previous,"real simulation step advances morph");
 std::printf("PASS B-key cloud sample jump 0/255; max per-morph-tick density delta %d/255, opacity %.5f; paused render and repeated key continuity.\n",maxDensity,maxOpacity);
 std::printf("PASS %dx%d, RGB edge autumn/winter %.5f winter/spring %.5f max %.5f, ice %.5f; dawn/dusk max %.5f; desktop palette 0 changed, max season RGB step %d, local calendar.\n",W,H,aw,ws,maxFrame,ice,largestWarm,desktopJump);
}
