// Native trajectory and full-frame regressions for wind and clock continuity.
#include "terrarium_pixelview.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cmath>
#include <chrono>
static void check(bool ok,const char* msg){if(!ok){std::fprintf(stderr,"FAIL %s\n",msg);std::exit(1);}}
static float distance(const std::vector<float>& a,const std::vector<float>& b){
  check(a.size()==b.size(),"equal frame sizes");double d=0;
  for(size_t i=0;i<a.size();++i)d+=std::fabs(a[i]-b[i]);
  return float(d/a.size());
}
static std::vector<float> swell(World& w,double t){
  std::vector<float> result;
  for(int y=0;y<H;y+=3)for(int x=0;x<W;x+=3)result.push_back(pixelviewSwell(w,x,y,t,nullptr));
  return result;
}
static std::vector<float> frame(World& w,double t){
  std::vector<float> result;result.reserve(size_t(W)*H*3);
  for(int y=0;y<H;++y)for(int x=0;x<W;++x){
    auto c=pixelviewCellColor(w,x,y,100,t);result.push_back(c.r/255.f);result.push_back(c.g/255.f);result.push_back(c.b/255.f);
  }
  return result;
}
int main(){
  World w;Rng r(123);seedWorld(w,r,SKY);w.wind={1,0,4};
  double t=1500.;
  auto a=pixelviewSkyFieldAt(w,t).d[1];
  auto s=swell(w,t);
  auto oldFrame=frame(w,t);
  auto before=w.visualMotion;
  w.wind={-1,0,1};
  t+=.01;
  auto b=pixelviewSkyFieldAt(w,t).d[1];
  float dc=distance(a,b),ds=distance(s,swell(w,t));
  float df=distance(oldFrame,frame(w,t));
  check(dc<.01f&&ds<.02f&&df<.025f,"10ms reversal cannot teleport cloud/wave or full frame");
  check(w.visualMotion.heading!=before.heading&&std::abs(w.visualMotion.heading-before.heading)<.002f,"heading moves at bounded rate");
  check(w.visualMotion.cloudDistance>before.cloudDistance,"clouds still travel");
  auto stable=w.visualMotion;
  frame(w,t);check(w.visualMotion.revision==stable.revision,"same frame does not integrate per cell");
  w.wind={0,1,5};w.weather.rainStrength=1.f;
  t+=.085;auto c=pixelviewSkyFieldAt(w,t).d[1];
  check(distance(b,c)<.03f&&w.visualMotion.rain<.1f,"strength/rain/heading transition bounded");
  // Independent worlds during a voyage; same seed and time must not share
  // another world's cached directional cloud buffers.
  World other;Rng r2(123);seedWorld(other,r2,SKY);other.wind={0,-1,5};
  auto otherField=pixelviewSkyFieldAt(other,t).d[1];
  check(distance(c,otherField)>.01f,"same-seed worlds retain distinct motion/cache");
  auto restored=pixelviewSkyFieldAt(w,t).d[1];check(distance(c,restored)==0.f,"voyage A-B-A cache deterministic");
  auto oldS=swell(w,t);
  auto oldC=pixelviewSkyFieldAt(w,t).d[1];auto oldMotion=w.visualMotion;
  // A decreasing timestamp models plugin tick wrap or render-clock reset.
  check(distance(oldS,swell(w,2.0))==0.f,"wave phase survives clock wrap");
  check(distance(oldC,pixelviewSkyFieldAt(w,2.0).d[1])==0.f,"cloud coordinates survive clock wrap");
  check(w.visualMotion.cloudDistance==oldMotion.cloudDistance,"no backward travel");
  check(w.visualMotion.seconds==oldMotion.seconds,"no phase jump");
  auto afterWrap=pixelviewSkyFieldAt(w,2.085).d[1];check(distance(oldC,afterWrap)<.04f&&distance(oldC,afterWrap)>0.f,"movement resumes smoothly");
  // An enormous wall-clock gap cannot produce a giant travel step.
  auto start=w.visualMotion;visualMotionAt(w,1000000.);
  check(w.visualMotion.seconds-start.seconds<=.250001,"large time gap bounded");
  // Simulated desktop shallow decorations track integrated tick displacement.
  World land;Rng rl(27);seedWorld(land,rl,MEADOW);land.wind={1,0,1};std::string banner;
  for(int k=1;k<=18;++k)step(land,rl,banner,k);
  check(land.glyphDriftX==18,"desktop shallow pattern tracks traveled distance");
  land.wind={-1,0,1};step(land,rl,banner,19);
  check(land.glyphDriftX==17,"desktop wind reversal backs up one tick, not whole elapsed time");
  // Verify shared periodic cloud interpolation at wrap and within one cell.
  Clouds grid;for(int y=0;y<CH;++y)for(int x=0;x<CW;++x)grid.field[y*CW+x]=uint8_t((x*31+y*17)%256);
  grid.offX=float(CW)-.001f;auto p=sampleCloudCell(grid,0,0);
  grid.offX=.001f;auto q=sampleCloudCell(grid,0,0);
  check(std::abs(int(p)-int(q))<=1,"cloud seam interpolation continuous");
  grid.offX=.99f;p=sampleCloudCell(grid,0,0);grid.offX=1.01f;q=sampleCloudCell(grid,0,0);
  check(std::abs(int(p)-int(q))<=2,"fractional cloud sample does not jump at cell boundary");
  // The first ordinary 23-tick blur used to remove 71/255 from an
  // individual displayed sample instantaneously (mean ~15.6/255).
  // Compare the *real shared rendering sampler* at identical phase.
  World cloudLand;Rng rc(992);seedWorld(cloudLand,rc,MEADOW);
  check(cloudLand.clouds.field==cloudLand.clouds.display,"seeded cloud appearance exactly matches the simulation");
  double largestMean=0;int largestDelta=0;float largestVelocityStep=0;
  for(int k=0;k<100;++k){
    auto old=cloudLand.clouds;
    step(cloudLand,rc,banner,k);g_stepEvents.clear();
    old.displayOffX=cloudLand.clouds.displayOffX;
    old.displayOffY=cloudLand.clouds.displayOffY;
    double sum=0;int count=0;
    for(int y=0;y<H;y+=4)for(int x=0;x<W;x+=4){
      const int d=std::abs(int(sampleCloudCell(old,x,y))-int(sampleCloudCell(cloudLand.clouds,x,y)));
      sum+=d;++count;largestDelta=std::max(largestDelta,d);
    }
    largestMean=std::max(largestMean,sum/count);
    largestVelocityStep=std::max(largestVelocityStep,std::fabs(old.displayVx-cloudLand.clouds.displayVx));
  }
  check(largestMean<5.0 && largestDelta<=20,"coarse cloud evolution no longer flashes the entire pattern");
  check(largestVelocityStep<.04f,"visual advection speed varies gradually");
  // Artificially hold the weather's target field after an ordinary step.
  // The display catches up rather than accumulating a permanent fog lag.
  for(int k=0;k<16;++k){cloudLand.wind={0,0,0};step(cloudLand,rc,banner,1);g_stepEvents.clear();}
  check(cloudLand.clouds.display==cloudLand.clouds.field,"cloud display converges to a stationary target");
  for(int k=0;k<20;++k){cloudLand.wind={1,0,5};step(cloudLand,rc,banner,1);g_stepEvents.clear();}
  float preReverse=cloudLand.clouds.displayVx;
  cloudLand.wind={-1,0,5};step(cloudLand,rc,banner,1);g_stepEvents.clear();
  check(preReverse>0 && cloudLand.clouds.displayVx>0 && cloudLand.clouds.displayVx<preReverse,"ground cloud reversal decelerates smoothly");
  for(int k=0;k<12;++k){cloudLand.wind={-1,0,5};step(cloudLand,rc,banner,1);g_stepEvents.clear();}
  check(cloudLand.clouds.displayVx<-.04f,"ground cloud drift follows the new wind after easing");
  cloudLand.clouds.displayOffX=float(CW)-.001f; p=sampleCloudCell(cloudLand.clouds,0,0);
  cloudLand.clouds.displayOffX=.001f; q=sampleCloudCell(cloudLand.clouds,0,0);
  check(std::abs(int(p)-int(q))<=1,"presented cloud advection wraps without a seam");
  std::printf("PASS cloud morphology maximum mean %.3f/255, maximum sample %d/255; convergent density, continuous reversal.\n",largestMean,largestDelta);
  // Actual open-water frame over a reverse-wind change.
  World ocean;Rng ro(55);seedWorld(ocean,ro,OCEAN);ocean.wind={1,0,5};
  auto of=frame(ocean,1500.);ocean.wind={-1,0,1};float od=distance(of,frame(ocean,1500.01));
  check(od<.025f,"open-water color frame survives reversal");
  // Actual river pixels, not a synthetic sine-only check: freeze the
  // ecology and weather on a winding three-cell river with genuine gradient.
  // The old whitewater threshold caused a 55/255 RGB jump in a single ms.
  World river;Rng rr(992);seedWorld(river,rr,MEADOW);
  river.cloudOpacity=0.f;g_daynightMode=0;
  for(int y=0;y<H;++y)for(int x=0;x<W;++x){
    river.terrain[y][x]='.';river.water[y][x]=0;
    river.entities[y][x]=' ';river.overlay[y][x]=' ';
    river.height[y][x]=uint8_t(std::max(0,240-y));
  }
  std::vector<std::pair<int,int>> riverCells;
  for(int y=10;y<std::min(H-10,220);++y){
    int cx=std::clamp(W/2+int(12*std::sin(y*.05)),2,W-3);
    for(int x=cx-1;x<=cx+1;++x){river.water[y][x]=2;riverCells.emplace_back(x,y);}
  }
  check(!riverCells.empty(),"river fixture has flowing cells");
  std::vector<PixelviewRGB> prior(riverCells.size());
  std::vector<int> lo(riverCells.size(),255),hi(riverCells.size(),0);
  int maxRiverJump=0,maxRiverRange=0;
  for(int k=0;k<1200;++k){
    double t=2.+k*.001;
    for(size_t i=0;i<riverCells.size();++i){
      auto [x,y]=riverCells[i];
      auto c=pixelviewCellColor(river,x,y,200,t);
      if(k)maxRiverJump=std::max({maxRiverJump,std::abs(int(c.r)-int(prior[i].r)),
                                std::abs(int(c.g)-int(prior[i].g)),std::abs(int(c.b)-int(prior[i].b))});
      prior[i]=c;lo[i]=std::min(lo[i],int(c.g));hi[i]=std::max(hi[i],int(c.g));
    }
  }
  for(size_t i=0;i<lo.size();++i)maxRiverRange=std::max(maxRiverRange,hi[i]-lo[i]);
  check(maxRiverJump<=3,"millisecond river whitewater highlights remain continuous");
  check(maxRiverRange>=40,"whitewater remains bright and dynamic instead of being suppressed");
  std::printf("PASS actual river maximum 1ms channel step %d/255, maximum green motion range %d/255.\n",maxRiverJump,maxRiverRange);
  // Isolate the shared deep-water shading path with no offshore
  // cast, foliage, weather or creatures: meadow containing deep open water
  // uses precisely the same swell/sun-glitter branch as the offshore sea.
  World openWater;Rng rw(992);seedWorld(openWater,rw,MEADOW);
  openWater.cloudOpacity=0.f;openWater.wind={1,0,2};openWater.weather=Weather{};
  for(int y=0;y<H;++y)for(int x=0;x<W;++x){
    openWater.terrain[y][x]='.';openWater.water[y][x]=7;
    openWater.entities[y][x]=' ';openWater.overlay[y][x]=' ';openWater.height[y][x]=100;
  }
  std::vector<std::pair<int,int>> deepCells;
  for(int y=H/4;y<3*H/4;y+=3)for(int x=W/4;x<3*W/4;x+=3)deepCells.emplace_back(x,y);
  std::vector<PixelviewRGB> openPrior(deepCells.size());
  std::vector<int> greenLo(deepCells.size(),255),greenHi(deepCells.size(),0);
  int maxOpenJump=0,maxOpenRange=0,brightSamples=0;
  for(int k=0;k<=1000;++k){
    const double t=10.+k*.001;
    for(size_t i=0;i<deepCells.size();++i){
      auto [x,y]=deepCells[i];auto c=pixelviewCellColor(openWater,x,y,200,t);
      if(k)maxOpenJump=std::max({maxOpenJump,std::abs(int(c.r)-int(openPrior[i].r)),
                               std::abs(int(c.g)-int(openPrior[i].g)),std::abs(int(c.b)-int(openPrior[i].b))});
      openPrior[i]=c;greenLo[i]=std::min(greenLo[i],int(c.g));greenHi[i]=std::max(greenHi[i],int(c.g));
      brightSamples+=c.g>=145;
    }
  }
  for(size_t i=0;i<greenLo.size();++i)maxOpenRange=std::max(maxOpenRange,greenHi[i]-greenLo[i]);
  check(maxOpenJump<25,"open-water glitter cannot instantly flash across many RGB levels");
  check(maxOpenRange>=70&&brightSamples>100,"open-water sun glitter keeps visibly bright peaks");
  std::printf("PASS actual open-water maximum 1ms channel step %d/255, green motion range %d/255, bright samples %d.\n",maxOpenJump,maxOpenRange,brightSamples);
  using Clock=std::chrono::steady_clock;auto begin=Clock::now();
  for(int k=0;k<8;++k)frame(w,1000000.+.085*(k+1));
  double ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count()/8.;
  std::printf("PASS %dx%d: reversal cloud %.5f swell %.5f sky frame %.5f ocean frame %.5f; wrap, voyage, bilinear seam. Headless sky %.2f ms/frame\n",W,H,dc,ds,df,od,ms);
}
