#include "terrarium_core.hpp"
#include "terrarium_pixelview.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
int main(int argc,char** argv){
 if(argc!=5){fprintf(stderr,"usage: biome seed warm frames\n");return 2;}
 int b=-1;for(int i=0;i<BIOME_COUNT;i++)if(std::string(biomeName(Biome(i)))==argv[1])b=i; if(b<0)return 2;
 uint32_t seed=std::strtoul(argv[2],nullptr,10);
 int warm=std::atoi(argv[3]),frames=std::atoi(argv[4]);
 g_daynightMode=0;g_weatherMode=0;
 Rng rng(seed);World world;seedWorld(world,rng,Biome(b));
 std::string banner;
 for(int k=0;k<warm;k++){step(world,rng,banner,k);g_stepEvents.clear();}
 for(int i=0;i<frames;i++){
   int tick=warm+i;
   step(world,rng,banner,tick);g_stepEvents.clear();
   const PixelviewFrameInputScope inputs(tick);
   double visualT=12.0 + i/12.0;
   for(int y=0;y<H;y++)for(int x=0;x<W;x++){
     auto c=pixelviewCellColor(world,x,y,tick,visualT);
     uint8_t a[]={c.r,c.g,c.b};fwrite(a,1,3,stdout);
   }
 }
 fprintf(stderr,"native pixelview %s seed %u warm %d frames %d size %dx%d @12fps\n",argv[1],seed,warm,frames,W,H);
}
