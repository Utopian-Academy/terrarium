#include <SDL.h>
#include <dlfcn.h>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <cstdint>
static Uint64 clockMs=0;
static unsigned stage=0,frames=0,failures=0;
static const bool voyage=std::getenv("TEST_VOYAGE_GEOM")!=nullptr;
static const bool injectFailure=std::getenv("TEST_PRESENT_FAILURE")!=nullptr;
static const bool failOnExpose=std::getenv("TEST_PRESENT_EXPOSE")!=nullptr;
static const bool injectClear=std::getenv("TEST_PRESENT_CLEAR")!=nullptr;
static unsigned lockFailures=0,copyFailures=0,clearFailures=0,badPresent=0;
static bool operationFailed=false;
static bool failedLockThisFrame=false,failedCopyThisFrame=false;
static const bool noEdit=std::getenv("TEST_NO_GEOM")!=nullptr;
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
extern "C" void SDL_Delay(Uint32 ms){clockMs+=ms*(voyage?100:10);}
static void geometry(const char* line){
 if(noEdit)return;
 std::string dir=std::getenv("HOME"),temp=dir+"/panel-new",target=dir+"/.terrarium-panel";
 FILE* f=std::fopen(temp.c_str(),"w");if(!f){++failures;return;}
 std::fputs(line,f);std::fclose(f);if(std::rename(temp.c_str(),target.c_str())!=0)++failures;
 std::fprintf(stderr,"EDIT %llu %s",(unsigned long long)clockMs,line);
}
extern "C" int SDL_PollEvent(SDL_Event* e){
 using F=int(*)(SDL_Event*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_PollEvent");
 if(e&&stage==0&&clockMs>=(voyage?67500:300)){++stage;std::memset(e,0,sizeof(*e));e->type=SDL_KEYDOWN;e->key.keysym.sym=SDLK_SPACE;std::fprintf(stderr,"PAUSE %llu\n",(unsigned long long)clockMs);return 1;}
 if(stage==1&&clockMs>=(voyage?75000:1100)){++stage;geometry("128 3 5\n");}
 if(stage==2&&clockMs>=(voyage?90000:2600)){++stage;geometry("140 0 0\n");}
 if(e&&stage==3&&clockMs>=(voyage?100000:4100)){++stage;std::memset(e,0,sizeof(*e));e->type=SDL_WINDOWEVENT;e->window.event=SDL_WINDOWEVENT_EXPOSED;std::fprintf(stderr,"EXPOSE %llu\n",(unsigned long long)clockMs);return 1;}
 if(e&&stage==4&&clockMs>=(voyage?106000:5000)){++stage;std::memset(e,0,sizeof(*e));e->type=SDL_QUIT;return 1;}
 return real(e);
}
extern "C" int SDL_LockTexture(SDL_Texture* texture,const SDL_Rect* rect,void** pixels,int* pitch){
 using F=int(*)(SDL_Texture*,const SDL_Rect*,void**,int*);
 static auto real=(F)dlsym(RTLD_NEXT,"SDL_LockTexture");
 operationFailed=false;failedLockThisFrame=failedCopyThisFrame=false;
 if(injectFailure&&stage==2&&!lockFailures){
  ++lockFailures;operationFailed=failedLockThisFrame=true;
  std::fprintf(stderr,"FAULT lock %llu\n",(unsigned long long)clockMs);
  return SDL_SetError("intentional lock failure");
 }
 return real(texture,rect,pixels,pitch);
}
extern "C" int SDL_RenderClear(SDL_Renderer* renderer){
 using F=int(*)(SDL_Renderer*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_RenderClear");
 if(injectFailure&&injectClear&&stage==3&&!clearFailures){
  ++clearFailures;operationFailed=true;
  std::fprintf(stderr,"FAULT clear %llu\n",(unsigned long long)clockMs);
  return SDL_SetError("intentional clear failure");
 }
 return real(renderer);
}
extern "C" int SDL_RenderCopy(SDL_Renderer* renderer,SDL_Texture* texture,const SDL_Rect* src,const SDL_Rect* dst){
 using F=int(*)(SDL_Renderer*,SDL_Texture*,const SDL_Rect*,const SDL_Rect*);
 static auto real=(F)dlsym(RTLD_NEXT,"SDL_RenderCopy");
 if(injectFailure&&stage==(failOnExpose?4u:3u)&&!copyFailures){
  ++copyFailures;operationFailed=failedCopyThisFrame=true;
  std::fprintf(stderr,"FAULT copy %llu\n",(unsigned long long)clockMs);
  return SDL_SetError("intentional copy failure");
 }
 return real(renderer,texture,src,dst);
}
extern "C" void SDL_RenderPresent(SDL_Renderer* r){
 using F=void(*)(SDL_Renderer*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_RenderPresent");
 if(operationFailed){++badPresent;std::fprintf(stderr,"FAULT presented %llu %s\n",(unsigned long long)clockMs,failedLockThisFrame?"lock":failedCopyThisFrame?"copy":"clear");}
 int w=0,h=0;SDL_GetRendererOutputSize(r,&w,&h);static std::vector<uint32_t> px;px.resize(size_t(w)*h);
 if(w>0&&h>0&&SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,px.data(),w*4)==0){
  uint64_t d=1469598103934665603ull;for(uint32_t q:px){d^=q;d*=1099511628211ull;}
  std::fprintf(stderr,"FRAME %llu %dx%d %016llx\n",(unsigned long long)clockMs,w,h,(unsigned long long)d);++frames;
 }else ++failures;
 real(r);
}
extern "C" void SDL_SetWindowTitle(SDL_Window* w,const char* title){
 using F=void(*)(SDL_Window*,const char*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_SetWindowTitle");
 if(title)std::fprintf(stderr,"TITLE %llu %s\n",(unsigned long long)clockMs,title);real(w,title);
}
__attribute__((destructor)) static void report(){std::fprintf(stderr,"GEOMETRY_TEST frames=%u stages=%u failures=%u\n",frames,stage,failures);if(injectFailure)std::fprintf(stderr,"FAULT_SUMMARY lock=%u clear=%u copy=%u bad_present=%u\n",lockFailures,clearFailures,copyFailures,badPresent);}
