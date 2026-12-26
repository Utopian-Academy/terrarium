#include <SDL.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <cstdlib>
static Uint32 clockMs=0;
static unsigned stage=0,frames=0,readFailures=0;
static bool quitting=false;
static const bool noStep=std::getenv("TERRARIUM_PAUSE_NO_STEP")!=nullptr;
extern "C" Uint32 SDL_GetTicks(){return clockMs;}
extern "C" Uint64 SDL_GetTicks64(){return clockMs;}
extern "C" Uint64 SDL_GetPerformanceCounter(){return Uint64(clockMs)*1000000ull;}
extern "C" Uint64 SDL_GetPerformanceFrequency(){return 1000000000ull;}
extern "C" void SDL_Delay(Uint32 ms){clockMs+=ms*100u;}
extern "C" int SDL_PollEvent(SDL_Event* e){
 using F=int(*)(SDL_Event*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_PollEvent");
 static constexpr Uint32 when[]={67500,100000,110000,145000};
 static constexpr SDL_Keycode keys[]={SDLK_SPACE,SDLK_PERIOD,SDLK_SPACE,SDLK_q};
 if(noStep&&stage==1&&clockMs>=when[stage])++stage;
 if(e&&stage<4&&clockMs>=when[stage]){
   std::memset(e,0,sizeof(*e));e->type=SDL_KEYDOWN;e->key.keysym.sym=keys[stage];
   if(stage==3)quitting=true;
   std::fprintf(stderr,"KEY %u %d\n",clockMs,int(keys[stage]));++stage;return 1;
 }
 return real(e);
}
extern "C" void SDL_RenderPresent(SDL_Renderer* r){
 using F=void(*)(SDL_Renderer*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_RenderPresent");
 if(!quitting){
  int w=0,h=0;SDL_GetRendererOutputSize(r,&w,&h);uint64_t d=1469598103934665603ull;
  static std::vector<uint32_t> px,prior;px.resize(size_t(w)*h);
  if(w>0&&h>0&&SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,px.data(),w*4)==0){
   for(uint32_t q:px){d^=q;d*=1099511628211ull;}
   uint64_t diff=0;if(prior.size()==px.size())for(size_t i=0;i<px.size();++i)for(int sh : {0,8,16})diff+=std::abs(int((px[i]>>sh)&255u)-int((prior[i]>>sh)&255u));
   std::fprintf(stderr,"VOYAGE_FRAME %u %016llx meanRGB=%.6f\n",clockMs,(unsigned long long)d,prior.empty()?0.:double(diff)/(px.size()*3.));++frames;prior=px;
  }else ++readFailures;
 }
 real(r);
}
extern "C" void SDL_SetWindowTitle(SDL_Window* w,const char* title){
 using F=void(*)(SDL_Window*,const char*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_SetWindowTitle");
 if(!quitting&&title)std::fprintf(stderr,"TITLE %u %s\n",clockMs,title);real(w,title);
}
__attribute__((destructor)) static void report(){std::fprintf(stderr,"VOYAGE_TEST frames=%u controls=%u read_failures=%u quit=%d\n",frames,stage,readFailures,quitting);}
