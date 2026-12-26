#include <SDL.h>
#include <dlfcn.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
static auto start=std::chrono::steady_clock::now();
static unsigned frames=0,changes=0,locks=0,readFailures=0;static uint64_t oldHash=0;
static bool wrote=false,quit=false,initialTitle=false,changedTitle=false;
extern "C" int SDL_PollEvent(SDL_Event* e){
 using F=int(*)(SDL_Event*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_PollEvent");
 double secs=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
 if(!wrote&&secs>.6){auto p=std::string(std::getenv("HOME"))+"/.terrarium-panel";if(FILE* f=std::fopen(p.c_str(),"w")){std::fputs("128 3 5\n",f);std::fclose(f);wrote=true;}}
 if(!quit&&secs>2.3&&e){std::memset(e,0,sizeof(*e));e->type=SDL_QUIT;quit=true;return 1;}
 return real(e);
}
extern "C" void SDL_SetWindowTitle(SDL_Window* w,const char* title){
 using F=void(*)(SDL_Window*,const char*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_SetWindowTitle");
 if(title){initialTitle|=std::strstr(title,"panel 140 @ 0,0")!=nullptr;changedTitle|=std::strstr(title,"panel 128 @ 3,5")!=nullptr;}real(w,title);
}
extern "C" void SDL_RenderPresent(SDL_Renderer* r){
 using F=void(*)(SDL_Renderer*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_RenderPresent");++frames;
 int w=0,h=0;SDL_GetRendererOutputSize(r,&w,&h);uint64_t d=1469598103934665603ull;
 static std::vector<uint32_t> px;
 if(w>0&&h>0){px.resize(size_t(w)*h);if(SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,px.data(),w*4)==0){for(uint32_t q:px){d^=q;d*=1099511628211ull;}if(d!=oldHash){++changes;oldHash=d;std::fprintf(stderr,"FRAME %dx%d %016llx\n",w,h,(unsigned long long)d);}}else ++readFailures;}
 real(r);
}
extern "C" void SDL_UnlockTexture(SDL_Texture* t){using F=void(*)(SDL_Texture*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_UnlockTexture");++locks;real(t);}
__attribute__((destructor))static void report(){fprintf(stderr,"CAL_TEST frames=%u changes=%u locks=%u read_failures=%u initial=%d changed=%d file=%d quit=%d\n",frames,changes,locks,readFailures,initialTitle,changedTitle,wrote,quit);}
