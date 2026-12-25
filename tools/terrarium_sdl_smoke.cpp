#include <SDL.h>
#include <dlfcn.h>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
static unsigned frames=0,changed=0,locks=0,targets=0;
static uint64_t prev=0;
static bool requested=false;
static auto start=std::chrono::steady_clock::now();
extern "C" void SDL_RenderPresent(SDL_Renderer* r){
 using F=void(*)(SDL_Renderer*);
 static auto real=(F)dlsym(RTLD_NEXT,"SDL_RenderPresent");
 ++frames;
 if((frames%5)==0){
  int w=0,h=0;SDL_GetRendererOutputSize(r,&w,&h);
  if(w>=32&&h>=32){
   uint32_t px[32*32];SDL_Rect rect{w/2-16,h/2-16,32,32};
   if(SDL_RenderReadPixels(r,&rect,SDL_PIXELFORMAT_ARGB8888,px,32*4)==0){
    uint64_t digest=1469598103934665603ull;for(auto q:px){digest^=q;digest*=1099511628211ull;}
    if(digest!=prev){++changed;prev=digest;}
   }
  }
 }
 real(r);
 if(!requested&&std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()>2.5){
  SDL_Event e{};e.type=SDL_QUIT;SDL_PushEvent(&e);requested=true;
 }
}
extern "C" void SDL_UnlockTexture(SDL_Texture* t){using F=void(*)(SDL_Texture*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_UnlockTexture");++locks;real(t);}
extern "C" int SDL_SetRenderTarget(SDL_Renderer* r,SDL_Texture* t){using F=int(*)(SDL_Renderer*,SDL_Texture*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_SetRenderTarget");if(t)++targets;return real(r,t);}
__attribute__((destructor)) static void report(){std::fprintf(stderr,"SDL_SMOKE frames=%u sampled_changes=%u texture_unlocks=%u target_renders=%u graceful_quit_posted=%d\n",frames,changed,locks,targets,requested);}
