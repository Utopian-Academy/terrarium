#include "terrarium_patch.hpp"
#include "terrarium_app.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <chrono>
static void check(bool ok,const char* what){if(!ok){std::fprintf(stderr,"FAIL: %s\n",what);std::exit(1);}}
int main(){
 auto d=std::filesystem::temp_directory_path()/("terrarium-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 std::filesystem::create_directory(d);
 auto path=(d/"patch.txt").string();
 int root=4,scale=2;
 g_alea.chaos=.45f;g_voice[0].velMul=.7f;g_voiceFader[0]=.4f;g_modMap[0].src=MOD_N-1;g_modMap[0].amt=.25f;
 check(savePatch(path,root,scale),"save valid patch");
 g_alea.chaos=1;g_voice[0].velMul=1;g_voiceFader[0]=1;g_modMap[0].src=0;g_modMap[0].amt=0;
 check(loadPatch(path,root,scale),"load saved patch");
 check(g_alea.chaos==.45f&&g_voice[0].velMul==.7f&&g_voiceFader[0]==.4f&&g_modMap[0].src==MOD_N-1&&g_modMap[0].amt==.25f,"roundtrip sonic patch and last source");
 #ifndef _WIN32
 check(!savePatch("/dev/full",root,scale),"write failure cannot report success");
 #endif
 auto bad=(d/"bad.txt").string();
 {std::ofstream f(bad);f<<"terrarium-patch 1\nalea nan 1\nvoice 0 0 0 0 0 127 0 nan 1\nmixer 0 nan 1\ndrums nan 1\nslot 0 0 0 nan nan 1 0\n";}
 check(loadPatch(bad,root,scale),"recognized patch format");
 check(g_alea.chaos==.45f&&g_voice[0].velMul==.7f&&g_voiceFader[0]==.4f&&g_modMap[0].amt==.25f,"bad fields leave previous state untouched");
 {std::ofstream f(bad);f<<"terrarium-patch 99\nalea 2 2 2 2 2 2 0.5\n";}
 check(!loadPatch(bad,root,scale)&&g_alea.chaos==.45f,"unknown format rejected without mutation");
 // Existing valid file remains intact when destination cannot be replaced.
 check(!savePatch(d.string(),root,scale),"directory not a save target");
 check(loadPatch(path,root,scale),"valid original remains");
 World w;Rng r(4);float last=-1;
 for(int b=0;b<BIOME_COUNT;++b){
   seedWorld(w,r,Biome(b));auto t=collectTelemetry(w,0);
   check(t.biome01>last&&t.biome01>=0&&t.biome01<=1,"all biome telemetry identities unique and bounded");
   last=t.biome01;
 }
 check(last==1.f,"last biome reaches unity");
 std::filesystem::remove_all(d);std::puts("PASS patch roundtrip, nonfinite rejection, failed save, unknown version, all biome telemetry.");
}
