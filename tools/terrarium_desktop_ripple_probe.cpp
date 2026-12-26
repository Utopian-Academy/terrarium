#include <SDL.h>
#include <dlfcn.h>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cstdint>
static Uint64 clockMs=0;
static unsigned stage=0,frames=0,readFailures=0;
static const bool morph=std::getenv("TEST_MORPH")!=nullptr;
static const bool noClick=std::getenv("TEST_CLEAN")!=nullptr;
extern "C" int clock_gettime(clockid_t id, struct timespec* tp) noexcept {
 if(id==CLOCK_REALTIME||id==CLOCK_MONOTONIC){
   tp->tv_sec=(id==CLOCK_REALTIME?1700000000:1000)+clockMs/1000;
   tp->tv_nsec=(clockMs%1000)*1000000;return 0;
 }
 using F=int(*)(clockid_t,timespec*);static auto real=(F)dlsym(RTLD_NEXT,"clock_gettime");return real(id,tp);
}
extern "C" Uint32 SDL_GetTicks(){return Uint32(clockMs);}
extern "C" Uint64 SDL_GetTicks64(){return clockMs;}
extern "C" Uint64 SDL_GetPerformanceCounter(){return clockMs*1000000ull;}
extern "C" Uint64 SDL_GetPerformanceFrequency(){return 1000000000ull;}
extern "C" void SDL_Delay(Uint32){clockMs+=100;}
extern "C" int SDL_PollEvent(SDL_Event* e){
 using F=int(*)(SDL_Event*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_PollEvent");
 if(morph){
  static constexpr Uint64 when[]={0,0,100,200,1800,2200,3800};
  static constexpr SDL_Keycode keys[]={SDLK_SPACE,SDLK_F1,SDLK_b,SDLK_SPACE,SDLK_r,SDLK_SPACE,SDLK_ESCAPE};
  if(e&&stage<7&&clockMs>=when[stage]){std::memset(e,0,sizeof(*e));e->type=SDL_KEYDOWN;e->key.keysym.sym=keys[stage];++stage;return 1;}
  return real(e);
 }
 if(e&&stage<4){
  if(stage==0||stage==1){std::memset(e,0,sizeof(*e));e->type=SDL_KEYDOWN;e->key.keysym.sym=stage==0?SDLK_SPACE:SDLK_F1;++stage;return 1;}
  if(stage==2&&frames>=1){++stage;if(!noClick){std::memset(e,0,sizeof(*e));e->type=SDL_MOUSEBUTTONDOWN;e->button.button=SDL_BUTTON_LEFT;e->button.x=55;e->button.y=55;std::fprintf(stderr,"CLICK %llu\n",(unsigned long long)clockMs);return 1;}}
  if(stage==3&&clockMs>=3800){++stage;std::memset(e,0,sizeof(*e));e->type=SDL_QUIT;return 1;}
 }
 return real(e);
}
extern "C" void SDL_RenderPresent(SDL_Renderer* r){
 using F=void(*)(SDL_Renderer*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_RenderPresent");
 int w=0,h=0;SDL_GetRendererOutputSize(r,&w,&h);static std::vector<uint32_t> px;px.resize(size_t(w)*h);
 if(w>0&&h>0&&SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,px.data(),w*4)==0){
  uint64_t d=1469598103934665603ull;for(uint32_t q:px){d^=q;d*=1099511628211ull;}
  static std::vector<uint32_t> clean;if(frames==0)clean=px;
  uint64_t changed=0;for(size_t i=0;i<px.size();++i)if(px[i]!=clean[i])++changed;
  std::fprintf(stderr,"DESKTOP_FRAME %llu %016llx changed=%llu\n",(unsigned long long)clockMs,(unsigned long long)d,(unsigned long long)changed);++frames;
 }else ++readFailures;
 real(r);
}
extern "C" void SDL_SetWindowTitle(SDL_Window* w,const char* title){
 using F=void(*)(SDL_Window*,const char*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_SetWindowTitle");
 if(title)std::fprintf(stderr,"TITLE %llu %s\n",(unsigned long long)clockMs,title);real(w,title);
}
__attribute__((destructor)) static void report(){std::fprintf(stderr,"DESKTOP_TEST frames=%u controls=%u read_failures=%u\n",frames,stage,readFailures);}
