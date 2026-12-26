#include "terrarium_pixelview.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cmath>
#include <algorithm>
static std::vector<float> swell(World& w,double t){std::vector<float> v;for(int y=0;y<H;y+=3)for(int x=0;x<W;x+=3)v.push_back(pixelviewSwell(w,x,y,t,nullptr));return v;}
static float delta(const std::vector<float>& a,const std::vector<float>& b,float& maxd){double d=0;maxd=0;for(size_t i=0;i<a.size();++i){float v=std::fabs(a[i]-b[i]);d+=v;maxd=std::max(maxd,v);}return float(d/a.size());}
int main(){
 constexpr double period=6283.185307179586;
 for(int cycles:{1,10,100,700}){
  World sea;Rng r(55);seedWorld(sea,r,OCEAN);sea.wind={1,0,5};
  double t=period*cycles-.005;auto a=swell(sea,t);auto b=swell(sea,t+.01);float maxd;float mean=delta(a,b,maxd);
  std::printf("wave wrap after %.2f hours: mean %.6f max %.6f\n",t/3600,mean,maxd);
  if(mean>.02f||maxd>.1f)return 1;
 }
 for(double t:{3600.,86400.,4294967.296}){
  World sky;Rng r(998);seedWorld(sky,r,SKY);sky.wind={1,0,5};visualMotionAt(sky,t);
  sky.visualMotion.cloudDistance=t*1.35;sky.visualMotion.streakDistance=t*1.7;
  auto a=pixelviewSkyFieldAt(sky,t).d[1];
  sky.wind={-1,0,2};auto b=pixelviewSkyFieldAt(sky,t+.01).d[1];float maxd;float mean=delta(a,b,maxd);
  std::printf("cloud reversal after %.2f hours: mean %.6f max %.6f\n",t/3600,mean,maxd);
  if(mean>.02f||maxd>.1f)return 1;
 }
}
