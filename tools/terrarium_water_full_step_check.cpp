// Deterministic full engine comparator for the water-copy-only candidate.
// Compile identical fixture against old/new core; no timing measurement.
#include "terrarium_core.hpp"
#include "terrarium_audio.hpp"
#include "terrarium_app.hpp"
#include "terrarium_patch.hpp"
#include "terrarium_pixelview.hpp"
#include <type_traits>
#include <cstring>
#include <tuple>
struct Hash {
 uint64_t n=14695981039346656037ull;
 void add(uint64_t x){n^=x;n*=1099511628211ull;}
 template<class T>void value(T x){
  if constexpr(std::is_same_v<T,float>){uint32_t bits;std::memcpy(&bits,&x,4);add(bits);}
  else if constexpr(std::is_same_v<T,double>){uint64_t bits;std::memcpy(&bits,&x,8);add(bits);}
  else if constexpr(std::is_integral_v<T>||std::is_enum_v<T>)add(uint64_t(x));
  else static_assert(std::is_integral_v<T>,"explicit field serializer required");
 }
 template<class... T>void vals(T... x){(value(x),...);}
 void text(const std::string& s){add(s.size());for(unsigned char x:s)add(x);}
 template<class T>void vec(const std::vector<T>& s){add(s.size());for(auto x:s)value(x);}
 template<class T,size_t N>void arr(const T(&s)[N]){for(auto x:s)value(x);}
 template<class G>void grid(const G& g){add(g.size());for(const auto& row:g){add(row.size());for(unsigned char x:row)add(x);}}
};
static void require(bool pass,const char* why){if(!pass){std::fprintf(stderr,"FAIL %s\n",why);std::exit(1);}}
static void biome(Hash& h,const BiomeWeights& b){h.vals(b.pondDensity,b.stoneChance,b.reedChance,b.fernChance,b.flowerChance,b.bigFlowerChance,b.treeChance,b.mushChance,b.growRate,b.bloomRate,b.fireRate,b.alienRate);}
static uint64_t worldHash(const World& w,const Rng& r,const std::string& banner,int tick){
 Hash h;h.vals(r.state,tick,w.worldSeed,w.island,w.ventX,w.ventY,w.eruptEnd);
 h.text(banner);h.grid(w.terrain);h.grid(w.entities);h.grid(w.water);h.grid(w.height);h.grid(w.overlay);h.grid(w.moist);
 h.vals(w.wind.dx,w.wind.dy,w.wind.strength,w.glyphDriftX,w.glyphDriftY,w.weather.state,w.weather.rainStrength,w.weather.timer,w.weather.lastTickWasRaining);
 const auto& c=w.clouds;h.vec(c.field);h.vec(c.display);h.vals(c.displayOffX,c.displayOffY,c.displayVx,c.displayVy,c.offX,c.offY);
 const auto& m=w.visualMotion;h.vals(m.initialized,m.last,m.seconds,m.cloudDistance,m.streakDistance,m.leafX,m.leafY,m.heading,m.strength,m.length,m.rain,m.headingCos,m.headingSin,m.waveTime,m.waveCos,m.waveSin,m.crossCos,m.crossSin,m.revision);
 h.vals(w.cloudOpacity,w.cloudClimateMean,w.cloudFromMean,w.cloudFromOpacity,w.cloudBias,w.cloudFromBias,w.biome,w.targetBiome,w.biomeFade,w.biomeFadeDir,w.biomeMorphActive,w.biomeMorphT);
 biome(h,w.bwFrom);biome(h,w.bwTo);biome(h,w.bw);
 h.add(w.springs.size());for(auto p:w.springs)h.vals(p.first,p.second);
 h.add(w.agents.size());for(const auto& a:w.agents)h.vals(a.id,a.x,a.y,a.glyph,a.species,a.hunger,a.thirst,a.fatigue,a.stress,a.health,a.mood,a.intent,a.flags);
 return h.n;
}
static uint64_t coreHash(const TerrariumCoreState& c){
 Hash h;h.add(c.stepEvents.size());for(const auto& e:c.stepEvents)h.vals(e.x,e.y,e.dx,e.dy,e.glyph,e.strength);
 h.vals(c.zoom,c.inspectIdx,c.followInspect,c.camX,c.camY);h.add(c.ripples.size());for(const auto& r:c.ripples)h.vals(r.cx,r.cy,r.t,r.amp,r.speed,r.width,r.chaos);
 const auto& a=c.alea;h.vals(a.rainChance,a.spawnChance,a.mutationRate,a.drift,a.chaos,a.noteLen,a.holdChance);h.arr(c.modVal);
 for(const auto& m:c.modMap)h.vals(m.src,m.dest,m.amt,m.smooth,m.state,m.enabled,m.cc);
 h.vals(c.modScroll,c.mmSel,c.mmField,c.cc11Expr,c.cc74Bright,c.pan01);h.arr(c.porta01);h.arr(c.modCC01);h.arr(c.modCCLastSent);
 h.vals(c.daynightMode,c.seasonMode,c.weatherMode,c.prevWater,c.prevPlant,c.prevStress,c.prevHunger,c.prevThirst,c.prevFat,c.prevHealth,c.prevPanic);h.arr(c.prevMod);return h.n;
}
static uint64_t audioHash(const TerrariumAudioState& a,const std::vector<MidiParam>& params,const TelemetrySnapshot& t,int n1,int n2,int n3){
 Hash h;h.vals(n1,n2,n3);for(const auto& v:a.voice)h.vals(v.minNote,v.maxNote,v.program,v.bankMSB,v.bankLSB,v.transpose,v.velMul);
 h.arr(a.lastCC5);h.arr(a.lastCC65);h.arr(a.lastCC11);h.arr(a.lastCC74);h.arr(a.lastCC10);h.arr(a.voiceFader);h.arr(a.voiceAuto);h.arr(a.voiceMute);
 h.vals(a.drumsFader,a.drumsAuto,a.drumsMute,a.noteLenAutoMul,a.holdChanceAutoMul,a.soloRow);h.arr(a.savedVoiceFader);h.vals(a.savedDrumsFader);h.arr(a.savedVoiceMute);h.vals(a.savedDrumsMute);h.arr(a.voiceProgManual);
 std::vector<std::tuple<int,int,int>> positions;for(const auto& p:a.prevAgentPos)positions.emplace_back(p.first,p.second.first,p.second.second);std::sort(positions.begin(),positions.end());h.add(positions.size());for(auto [id,x,y]:positions)h.vals(id,x,y);
 const auto& v=a.prevMetrics;h.vals(v.water01,v.plant01,v.overlay01,v.agent01,v.agentSpeed01,v.ripple01,v.motion01,v.centroidX01);
 for(const auto& n:a.activeNotes)h.vals(n.note,n.offTick,n.on);h.vals(a.previousTick);h.arr(a.lastProg);h.arr(a.lastMSB);h.arr(a.lastLSB);
 h.vals(a.currentProgram,a.nextAutoChangeTick,a.nextTick,a.center,a.lastHeld1,a.holdUntil1,a.holdUntil2,a.rootSmooth,a.rootSmoothSet,a.modeSmooth,a.modeSmoothSet,a.phraseLen,a.phrasePos);h.arr(a.pat);
 h.add(params.size());for(const auto& p:params){h.vals(p.id,p.cc,p.weight,p.rawValue01,p.value01,p.lastSent01);h.text(p.name?p.name:"");}
 h.vals(t.windMag,t.rain01,t.water01,t.flora01,t.fauna01,t.season01,t.biome01);return h.n;
}
struct Sink:MidiSink{
 Hash events;unsigned ons=0,offs=0,ccs=0;int tick=0;
 Sink(){enabled=true;}
 void sendNoteOn(int c,int n,int v)override{++ons;events.vals(tick,1,c,n,v);}
 void sendNoteOff(int c,int n,int v)override{++offs;events.vals(tick,2,c,n,v);}
 void sendCC(int c,int n,int v)override{++ccs;events.vals(tick,3,c,n,v);}
};
static uint64_t frame(const World& w,int tick,double seconds){Hash h;for(int y=0;y<H;++y)for(int x=0;x<W;++x){auto c=pixelviewCellColor(w,x,y,tick,seconds);h.vals(c.r,c.g,c.b);}return h.n;}
int main(){
 unsigned caseCount=0,steps=0,frames=0,pauses=0,notes=0,offs=0,ccs=0;Hash all;
 for(int b=0;b<BIOME_COUNT;++b)for(int island=0;island<2;++island)for(int mode=0;mode<3;++mode){
  TerrariumCoreState c;TerrariumCoreScope cs(c);TerrariumAudioState a;TerrariumAudioScope as(a);PixelviewCacheState p;p.prepare();PixelviewCacheScope ps(p);
  World w;w.island=island;Rng rng(4242u+uint32_t(b)*31u+uint32_t(mode)*911u);seedWorld(w,rng,Biome(b));
  if(mode==1){for(auto& row:w.water)std::fill(row.begin(),row.end(),0);w.springs.clear();}
  if(mode==2){for(int y=0;y<H;++y)for(int x=0;x<W;++x)w.water[y][x]=uint8_t((x+3*y)%8);}
  w.wind.dx=1;w.wind.dy=mode-1;w.wind.strength=mode*2+1;w.weather.state=mode==0?CLEAR:mode==1?RAIN:STORM;w.weather.rainStrength=mode==0?0.f:mode==1?.5f:1.f;w.weather.timer=200;
  c.daynightMode=1;c.seasonMode=0;c.weatherMode=0;
  for(int i=0;i<MOD_SLOTS;++i){auto& m=c.modMap[i];m.enabled=true;m.src=(i*7)%MOD_N;m.dest=DEST_MIDI_CC;m.cc=20+i;m.amt=.5f;m.smooth=.2f;}
  Sink sink;g_midiMirror=&sink;SynthOut synth;auto params=makeDefaultMidiParams();TelemetrySnapshot telemetry{};int n1=-1,n2=-1,n3=-1,tick=0;std::string banner="calm";double time=0.;
  uint64_t lastFrame=frame(w,tick,time);++frames;all.add(lastFrame);
  for(int t=0;t<24;++t){
   if(t==8){w.wind.dx=w.wind.dx==0?-1:-w.wind.dx;w.wind.dy=-w.wind.dy;w.wind.strength=4;} // live direction reversal
   if(t==12){ // repeated actual renderer calls while scheduler is paused: no ecological or musical tick, frozen time.
    const auto before=worldHash(w,rng,banner,tick),coreBefore=coreHash(c),audioBefore=audioHash(a,params,telemetry,n1,n2,n3),midi=sink.events.n;
    lastFrame=frame(w,tick,time);++frames;
    const auto pausedWorld=worldHash(w,rng,banner,tick);
    require(before==pausedWorld,"pause altered world/visual phase");
    for(int z=0;z<2;++z){require(frame(w,tick,time)==lastFrame,"pause changed standard frame");++frames;require(worldHash(w,rng,banner,tick)==pausedWorld&&coreHash(c)==coreBefore&&audioHash(a,params,telemetry,n1,n2,n3)==audioBefore&&sink.events.n==midi,"pause changed simulation/MIDI state");}
    all.vals(pausedWorld,coreBefore,audioBefore,midi,lastFrame);++pauses;std::printf("PAUSE %d %d %d %d %016llx %016llx\n",b,island,mode,tick,(unsigned long long)pausedWorld,(unsigned long long)lastFrame);
   }
   step(w,rng,banner,tick);++steps;tick=wrapTick(tick+1);
   const auto stepState=worldHash(w,rng,banner,tick),stepCore=coreHash(c);
   updateModPool(w,tick,W,H);applyModMatrix();telemetry=collectTelemetry(w,tick);updateTelemetryParams(params,telemetry);
   sink.tick=tick;synthTickMusic(synth,w,rng,tick,n1,n2,n3,0,SCALE_PENTATONIC,params);g_stepEvents.clear();sendModMatrixMidi(sink);
   time+=.2;
   if(t==0||t==5||t==7||t==8||t==9||t==11||t==12||t==17||t==22||t==23){lastFrame=frame(w,tick,time);++frames;}else lastFrame=0;
   const auto state=worldHash(w,rng,banner,tick),core=coreHash(c),audio=audioHash(a,params,telemetry,n1,n2,n3);
   all.vals(stepState,stepCore,state,core,audio,sink.events.n,lastFrame);
   std::printf("STEP %d %d %d %d %016llx %016llx %016llx %016llx %016llx %016llx %016llx %u %u %u\n",b,island,mode,tick,(unsigned long long)stepState,(unsigned long long)stepCore,(unsigned long long)state,(unsigned long long)core,(unsigned long long)audio,(unsigned long long)sink.events.n,(unsigned long long)lastFrame,sink.ons,sink.offs,sink.ccs);
  }
  require(sink.ons>0&&sink.ccs>0,"meaningful engine MIDI");notes+=sink.ons;offs+=sink.offs;ccs+=sink.ccs;++caseCount;
 }
 std::printf("SUMMARY dims=%dx%d cases=%u steps=%u frames=%u pauses=%u ons=%u offs=%u cc=%u digest=%016llx\n",W,H,caseCount,steps,frames,pauses,notes,offs,ccs,(unsigned long long)all.n);
}
