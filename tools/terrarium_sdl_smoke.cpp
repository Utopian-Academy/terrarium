#include <SDL.h>
#include <dlfcn.h>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
static unsigned frames=0,changed=0,locks=0,targets=0;
static uint64_t prev=0;
static bool requested=false;
static const bool biomeTest=std::getenv("TERRARIUM_SDL_BIOME_TEST")!=nullptr;
static int stage=0, pausedTick=-1, latestTick=-1;
static bool sawWetland=false, stepped=false,resumed=false, pausedStable=true;
static void key(SDL_Keycode k){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=k;SDL_PushEvent(&e);}
extern "C" void SDL_SetWindowTitle(SDL_Window* w,const char* title){
 using F=void(*)(SDL_Window*,const char*);
 static auto real=(F)dlsym(RTLD_NEXT,"SDL_SetWindowTitle");
 if(biomeTest && title){
   if(auto q=std::strstr(title," | tick "))std::sscanf(q," | tick %d",&latestTick);
   bool paused=std::strstr(title," | PAUSED |")!=nullptr;
   bool wetland=std::strstr(title," | biome wetland |")!=nullptr;
   if(stage==1&&paused)pausedTick=latestTick;
   if(stage==2&&paused&&wetland){sawWetland=true;pausedStable &= latestTick==pausedTick;}
   if(stage==3&&paused&&wetland&&latestTick==pausedTick+1)stepped=true;
   if(stage==4&&!paused&&wetland&&latestTick>pausedTick+1)resumed=true;
 }
 real(w,title);
}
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
 double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
 if(biomeTest){
   if(stage==0&&elapsed>.4){key(SDLK_SPACE);stage=1;}
   else if(stage==1&&pausedTick>=0&&elapsed>.8){key(SDLK_b);stage=2;}
   else if(stage==2&&sawWetland&&elapsed>1.2){key(SDLK_PERIOD);stage=3;}
   else if(stage==3&&stepped&&elapsed>1.6){key(SDLK_SPACE);stage=4;}
 }
 if(!requested&&elapsed>2.5){
  SDL_Event e{};e.type=SDL_QUIT;SDL_PushEvent(&e);requested=true;
 }
}
extern "C" void SDL_UnlockTexture(SDL_Texture* t){using F=void(*)(SDL_Texture*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_UnlockTexture");++locks;real(t);}
extern "C" int SDL_SetRenderTarget(SDL_Renderer* r,SDL_Texture* t){using F=int(*)(SDL_Renderer*,SDL_Texture*);static auto real=(F)dlsym(RTLD_NEXT,"SDL_SetRenderTarget");if(t)++targets;return real(r,t);}
__attribute__((destructor)) static void report(){std::fprintf(stderr,"SDL_SMOKE frames=%u sampled_changes=%u texture_unlocks=%u target_renders=%u graceful_quit_posted=%d\n",frames,changed,locks,targets,requested);
 if(biomeTest)std::fprintf(stderr,"SDL_BIOME paused=%d wetland=%d stable=%d stepped=%d resumed=%d\n",pausedTick>=0,sawWetland,pausedStable,stepped,resumed);
}
