// Minimal Linux ABI host smoke, no DAW or playback. Compile with DPF bundled
// CLAP headers: g++ -Iplugin/dpf/distrho/src ... -ldl
#include "clap/entry.h"
#include "clap/plugin-factory.h"
#include "clap/ext/params.h"
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <limits>
#include <cinttypes>
static void check(bool b,const char* m){if(!b){std::fprintf(stderr,"FAIL CLAP: %s\n",m);std::exit(1);}}
struct Events{
 unsigned notes=0,offs=0,cc=0;bool bad=false;
 uint64_t digest=14695981039346656037ull;
 void mix(uint64_t value){digest^=value;digest*=1099511628211ull;}
};
static const void* ext(const clap_host_t*,const char*){return nullptr;}
static void noop(const clap_host_t*){}
static bool push(const clap_output_events_t* e,const clap_event_header_t* h){
  auto& s=*static_cast<Events*>(e->ctx);
  if(h->time>=512)s.bad=true;
  if(h->space_id!=CLAP_CORE_EVENT_SPACE_ID)return true;
  if(h->type==CLAP_EVENT_MIDI){
    auto m=reinterpret_cast<const clap_event_midi_t*>(h);
    s.mix(h->time);s.mix(m->data[0]);s.mix(m->data[1]);s.mix(m->data[2]);
    switch(m->data[0]&0xf0){case 0x90:++(m->data[2]?s.notes:s.offs);break;case 0x80:++s.offs;break;case 0xb0:++s.cc;break;}
  }else if(h->type==CLAP_EVENT_NOTE_ON||h->type==CLAP_EVENT_NOTE_OFF){
    auto n=reinterpret_cast<const clap_event_note_t*>(h);
    s.mix(h->time);s.mix(h->type);s.mix(n->channel);s.mix(n->key);
    s.mix(static_cast<uint64_t>(n->velocity*127.+0.5));
    ++(h->type==CLAP_EVENT_NOTE_ON?s.notes:s.offs);
  }
  return true;
}
struct Inputs{clap_event_param_value_t param{};bool has=false;};
static uint32_t count(const clap_input_events_t* e){return static_cast<Inputs*>(e->ctx)->has?1:0;}
static const clap_event_header_t* get(const clap_input_events_t* e,uint32_t n){
 auto& i=*static_cast<Inputs*>(e->ctx);return i.has&&!n?&i.param.header:nullptr;
}
int main(int argc,char** argv){
 check(argc==2||(argc==3&&!std::strcmp(argv[2],"--burst")),"artifact argument");
 const bool burst=argc==3;
 void* lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!lib){std::fprintf(stderr,"%s\n",dlerror());return 1;}
 auto entry=(const clap_plugin_entry_t*)dlsym(lib,"clap_entry");
 check(entry&&entry->init(argv[1]),"entry");
 auto f=(const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
 check(f&&f->get_plugin_count(f)==1,"factory");
 auto desc=f->get_plugin_descriptor(f,0);check(desc,"descriptor");
 clap_host_t host{CLAP_VERSION,nullptr,"Terrarium ABI smoke","Utopian test","","1",ext,noop,noop,noop};
 auto p=f->create_plugin(f,&host,desc->id);check(p&&p->init(p),"instantiate/init");
 auto params=(const clap_plugin_params_t*)p->get_extension(p,CLAP_EXT_PARAMS);
 check(params&&params->count(p)==12,"12 stable parameters");
 clap_id speed=CLAP_INVALID_ID,reseed=CLAP_INVALID_ID,chaos=CLAP_INVALID_ID,biome=CLAP_INVALID_ID;
 for(uint32_t i=0;i<params->count(p);++i){clap_param_info_t info{};check(params->get_info(p,i,&info),"param info");if(!std::strcmp(info.name,"Sim speed"))speed=info.id;if(!std::strcmp(info.name,"Reseed"))reseed=info.id;if(!std::strcmp(info.name,"Chaos"))chaos=info.id;if(!std::strcmp(info.name,"Biome"))biome=info.id;}
 check(speed!=CLAP_INVALID_ID&&reseed!=CLAP_INVALID_ID&&chaos!=CLAP_INVALID_ID&&biome!=CLAP_INVALID_ID,"stable parameter IDs");
 // A host can pass out-of-range values even when parameters declare ranges.
 // These must never corrupt engine weights or overflow float-to-int casts.
 Events earlyStats;clap_output_events_t earlyOut{&earlyStats,push};
 Inputs earlyInput;clap_input_events_t earlyIn{&earlyInput,count,get};
 auto set=[&](clap_id id,double value){
   earlyInput.has=true;earlyInput.param={};
   earlyInput.param.header.size=sizeof(earlyInput.param);
   earlyInput.param.header.type=CLAP_EVENT_PARAM_VALUE;
   earlyInput.param.header.space_id=CLAP_CORE_EVENT_SPACE_ID;
   earlyInput.param.param_id=id;
   earlyInput.param.note_id=-1;
   earlyInput.param.port_index=earlyInput.param.channel=earlyInput.param.key=-1;
   earlyInput.param.value=value;
   params->flush(p,&earlyIn,&earlyOut);
 };
 auto value=[&](clap_id id){double v=0;check(params->get_value(p,id,&v),"get host parameter");return v;};
 set(chaos,999);check(value(chaos)==2.0,"continuous parameter maximum enforced");
 set(chaos,-999);check(value(chaos)==0.0,"continuous parameter minimum enforced");
 set(chaos,1.25);set(chaos,std::numeric_limits<double>::quiet_NaN());
 check(value(chaos)==1.25,"NaN leaves previous valid continuous value");
 set(chaos,1);
 set(speed,1e30);check(value(speed)==30,"huge integer parameter clamps before cast");
 set(speed,std::numeric_limits<double>::infinity());check(value(speed)==30,"nonfinite integer ignored");
 set(biome,0.0);check(value(biome)==0,"biome default");
 // Trigger and biome messages can arrive before activation: getters expose
 // immediately, then the engine applies the latest request at the next tick.
 set(biome,1.0);check(value(biome)==1,"biome request visible");
 set(biome,0.0);check(value(biome)==0,"latest biome request wins");
 // Equivalent final host request with either one or many automation events
 // before the first simulation tick. Their emitted MIDI must be identical.
 if(burst) for(int i=0;i<64;++i){set(biome,(i%2)?0.0:1.0);set(reseed,1);set(reseed,0);}
 set(reseed,1);set(reseed,0);
 check(p->activate(p,48000,512,512)&&p->start_processing(p),"activate/run");
 float left[512],right[512];float* channels[2]={left,right};
 clap_audio_buffer_t audio{};audio.data32=channels;audio.channel_count=2;
 Events stats;clap_output_events_t out{&stats,push};Inputs input;clap_input_events_t in{&input,count,get};
 clap_process_t data{};data.frames_count=512;data.audio_outputs=&audio;data.audio_outputs_count=1;data.in_events=&in;data.out_events=&out;
 unsigned prior=0;
 for(int i=0;i<1200;++i){
  data.steady_time=int64_t(i)*512;
  input.has=i==0||i==600||i==601;
  if(input.has){input.param={};input.param.header.size=sizeof(input.param);input.param.header.type=CLAP_EVENT_PARAM_VALUE;input.param.header.space_id=CLAP_CORE_EVENT_SPACE_ID;input.param.param_id=i==0?speed:reseed;input.param.note_id=-1;input.param.port_index=input.param.channel=input.param.key=-1;input.param.value=i==0?30:i==600?1:0;}
  if(i==600)prior=stats.notes;
  std::fill_n(left,512,1.f);std::fill_n(right,512,1.f);
  check(p->process(p,&data)!=CLAP_PROCESS_ERROR,"process block");
  check(std::all_of(left,left+512,[](float x){return x==0;})&&std::all_of(right,right+512,[](float x){return x==0;}),"MIDI plugin silent audio");
 }
 check(stats.notes>prior&&prior>0&&stats.offs>0&&stats.cc>0&&!stats.bad,"valid MIDI before/after reseed");
 p->stop_processing(p);p->deactivate(p);p->destroy(p);entry->deinit();dlclose(lib);
 std::printf("PASS CLAP ABI: 1200 blocks, MIDI notes=%u offs=%u CC=%u before reseed=%u, digest=%016" PRIx64 ", silent audio and destruction\n",stats.notes,stats.offs,stats.cc,prior,stats.digest);
}
