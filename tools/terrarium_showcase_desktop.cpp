#include "terrarium_render.hpp"
#include "terrarium_core.hpp"
#include "terrarium_app.hpp"
#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <string>
int main(int argc,char** argv){
 if(argc!=5 && argc!=6)return 2;bool menu=argc==6;int b=-1;for(int i=0;i<BIOME_COUNT;i++)if(std::string(biomeName(Biome(i)))==argv[1])b=i;if(b<0)return 2;
 uint32_t seed=std::strtoul(argv[2],nullptr,10);int warm=std::atoi(argv[3]),frames=std::atoi(argv[4]);g_daynightMode=0;g_weatherMode=0;
 Rng rng(seed);World world;seedWorld(world,rng,Biome(b));std::string banner;
 for(int k=0;k<warm;k++){step(world,rng,banner,k);g_stepEvents.clear();}
 SDL_SetMainReady();if(SDL_Init(0)!=0)return 3;
 SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,menu?1920:W*8,menu?1080:H*8,32,SDL_PIXELFORMAT_RGBA32);
 if(!surface)return 4;SDL_Renderer* ren=SDL_CreateSoftwareRenderer(surface);if(!ren)return 5;
 GlyphCache worldGlyphs,textGlyphs;textGlyphs.textMode=true;
 Layout layout=computeLayout(ren,menu);
 std::vector<MidiParam> params=makeDefaultMidiParams();
 if(menu){g_modMap[0]={0,DEST_CC74_BRIGHT,.45f,.35f,0.f,true,74};g_modMap[1]={16,DEST_PAN,.30f,.22f,0.f,true,10};g_modMap[2]={19,DEST_CC11_EXPR,.40f,.45f,0.f,true,11};}
 for(int i=0;i<frames;i++){
  int tick=warm+i;step(world,rng,banner,tick);g_stepEvents.clear();
  render(ren,layout,world,worldGlyphs,textGlyphs,tick,menu,8,params,0,false,"",UI_EN);
  for(int y=0;y<surface->h;y++){const auto* p=(const uint8_t*)surface->pixels+y*surface->pitch;for(int x=0;x<surface->w;x++)fwrite(p+4*x,1,3,stdout);}
 }
 fprintf(stderr,"native SDL software glyph %s, seed %u warm %d frames %d size %dx%d\n",argv[1],seed,warm,frames,surface->w,surface->h);
 worldGlyphs.destroy();textGlyphs.destroy();SDL_DestroyRenderer(ren);SDL_FreeSurface(surface);SDL_Quit();
}
