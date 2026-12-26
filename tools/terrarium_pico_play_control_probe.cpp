#include <SDL.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <vector>
static Uint32 clockMs=0;
static unsigned stage=0,frames=0,readFailures=0;
static bool quitting=false;
static const bool voyage=std::getenv("TERRARIUM_TEST_VOYAGE")!=nullptr;
static const bool renderOnly=std::getenv("TERRARIUM_TEST_RENDER_ONLY")!=nullptr;
extern "C" Uint32 SDL_GetTicks(){return clockMs;}
extern "C" Uint64 SDL_GetTicks64(){return clockMs;}
extern "C" Uint64 SDL_GetPerformanceCounter(){return Uint64(clockMs)*1000000ull;}
extern "C" Uint64 SDL_GetPerformanceFrequency(){return 1000000000ull;}
extern "C" void SDL_Delay(Uint32 ms){clockMs+=ms*(voyage?100u:1u);}
extern "C" int SDL_PollEvent(SDL_Event* e){
 using F=int(*)(SDL_Event*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_PollEvent");
 if(voyage||renderOnly){if(e&&clockMs>=(voyage?96000u:6000u)&&!quitting){std::memset(e,0,sizeof(*e));e->type=SDL_QUIT;stage=1;quitting=true;return 1;}return real(e);}
 static constexpr Uint32 when[]={300,500,680,900,1100,1400};
 static constexpr SDL_Keycode keys[]={SDLK_SPACE,SDLK_PERIOD,SDLK_SPACE,SDLK_b,SDLK_r,SDLK_q};
 if(e&&stage<6&&clockMs>=when[stage]){
   std::memset(e,0,sizeof(*e));e->type=SDL_KEYDOWN;e->key.keysym.sym=keys[stage];
   if(stage==5)quitting=true;
   std::fprintf(stderr,"KEY %u %d\n",clockMs,int(keys[stage]));
   ++stage;return 1;
 }
 return real(e);
}
extern "C" void SDL_RenderPresent(SDL_Renderer* r){
 using F=void(*)(SDL_Renderer*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_RenderPresent");
 if(!quitting){
  int w=0,h=0;SDL_GetRendererOutputSize(r,&w,&h);uint64_t d=1469598103934665603ull;
  static std::vector<uint32_t> px;px.resize(size_t(w)*h);
  if(w>0&&h>0&&SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,px.data(),w*4)==0){
   for(uint32_t q:px){d^=q;d*=1099511628211ull;}
   std::fprintf(stderr,"PLAY_FRAME %u %dx%d %016llx\n",clockMs,w,h,(unsigned long long)d);++frames;
  }else ++readFailures;
 }
 real(r);
}
extern "C" void SDL_SetWindowTitle(SDL_Window* w,const char* title){
 using F=void(*)(SDL_Window*,const char*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_SetWindowTitle");
 if(!quitting&&title)std::fprintf(stderr,"TITLE %s\n",title);real(w,title);
}
__attribute__((destructor)) static void report(){std::fprintf(stderr,"PLAY_TEST frames=%u controls=%u read_failures=%u quit=%d\n",frames,stage,readFailures,quitting);}
