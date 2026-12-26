// Headless CLAP two-instance regression. Run once isolated, once --paired
// on the same binary; the first instance's MIDI digest must match exactly.
#include "clap/entry.h"
#include "clap/plugin-factory.h"
#include "clap/ext/params.h"
#include <dlfcn.h>
#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
static void require(bool ok,const char* why){
 if(!ok){std::fprintf(stderr,"FAIL CLAP multi: %s\n",why);std::exit(1);}
}
static const void* ext(const clap_host_t*,const char*){return nullptr;}
static void noop(const clap_host_t*){}
struct Out {
 uint64_t digest=14695981039346656037ull;
 unsigned notes=0,offs=0,cc=0;
 void mix(uint64_t value){digest^=value;digest*=1099511628211ull;}
};
static bool push(const clap_output_events_t* list,const clap_event_header_t* h){
 auto& o=*static_cast<Out*>(list->ctx);
 require(h->time<512,"event offset");
 if(h->space_id!=CLAP_CORE_EVENT_SPACE_ID)return true;
 if(h->type==CLAP_EVENT_MIDI){
  auto m=reinterpret_cast<const clap_event_midi_t*>(h);
  o.mix(h->time);o.mix(m->data[0]);o.mix(m->data[1]);o.mix(m->data[2]);
  switch(m->data[0]&0xf0){case 0x90:++(m->data[2]?o.notes:o.offs);break;case 0x80:++o.offs;break;case 0xb0:++o.cc;break;}
 }else if(h->type==CLAP_EVENT_NOTE_ON||h->type==CLAP_EVENT_NOTE_OFF){
  auto n=reinterpret_cast<const clap_event_note_t*>(h);
  o.mix(h->time);o.mix(h->type);o.mix(n->channel);o.mix(n->key);o.mix(static_cast<uint64_t>(n->velocity*127.+.5));
  ++(h->type==CLAP_EVENT_NOTE_ON?o.notes:o.offs);
 }
 return true;
}
struct In {clap_event_param_value_t param{};bool has=false;};
static uint32_t count(const clap_input_events_t* e){return static_cast<In*>(e->ctx)->has?1:0;}
static const clap_event_header_t* get(const clap_input_events_t* e,uint32_t n){
 auto& i=*static_cast<In*>(e->ctx);return i.has&&!n?&i.param.header:nullptr;
}
struct Instance {
 const clap_plugin_t* p;
 const clap_plugin_params_t* params;
 In input;
 Out output;
 clap_input_events_t in{&input,count,get};
 clap_output_events_t out{&output,push};
 float left[512]{},right[512]{};
 float* channels[2]={left,right};
 clap_audio_buffer_t audio{};
 clap_process_t process{};
 explicit Instance(const clap_plugin_t* plugin):p(plugin) {
  require(p&&p->init(p),"init");
  params=static_cast<const clap_plugin_params_t*>(p->get_extension(p,CLAP_EXT_PARAMS));
  require(params&&params->count(p)==12,"parameters");
  audio.data32=channels;audio.channel_count=2;
  process.frames_count=512;process.audio_outputs=&audio;process.audio_outputs_count=1;
  process.in_events=&in;process.out_events=&out;
 }
 void request(const char* name,double value){
  clap_id id=CLAP_INVALID_ID;
  for(uint32_t n=0;n<params->count(p);++n){
    clap_param_info_t i{};require(params->get_info(p,n,&i),"info");
    if(!std::strcmp(i.name,name))id=i.id;
  }
  require(id!=CLAP_INVALID_ID,"named parameter");
  input.param={};input.param.header.size=sizeof(input.param);
  input.param.header.type=CLAP_EVENT_PARAM_VALUE;input.param.header.space_id=CLAP_CORE_EVENT_SPACE_ID;
  input.param.param_id=id;input.param.note_id=-1;
  input.param.port_index=input.param.channel=input.param.key=-1;
  input.param.value=value;input.has=true;
  params->flush(p,&in,&out);input.has=false;
 }
 void start(){require(p->activate(p,48000,512,512)&&p->start_processing(p),"activate/run");}
 void block(int i) {
  process.steady_time=int64_t(i)*512;
  output.mix(static_cast<uint64_t>(i));
  std::fill_n(left,512,1.f);std::fill_n(right,512,1.f);
  require(p->process(p,&process)!=CLAP_PROCESS_ERROR,"process");
  require(std::all_of(left,left+512,[](float x){return x==0;})&&std::all_of(right,right+512,[](float x){return x==0;}),"silent audio");
 }
 void stop(){p->stop_processing(p);p->deactivate(p);p->destroy(p);}
};
int main(int argc,char** argv){
 require(argc==2 || (argc==3 && (!std::strcmp(argv[2],"--paired") ||
         !std::strcmp(argv[2],"--concurrent") || !std::strcmp(argv[2],"--migrated") ||
         !std::strcmp(argv[2],"--partner-solo"))),
         "artifact [--paired|--concurrent|--migrated|--partner-solo]");
 bool partnerSolo=argc==3&&!std::strcmp(argv[2],"--partner-solo");
 bool migrated=argc==3&&!std::strcmp(argv[2],"--migrated");
 bool paired=argc==3&&!migrated&&!partnerSolo,concurrent=paired&&!std::strcmp(argv[2],"--concurrent");
 void* lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);require(lib,"dlopen");
 auto entry=static_cast<const clap_plugin_entry_t*>(dlsym(lib,"clap_entry"));
 require(entry&&entry->init(argv[1]),"entry");
 auto factory=static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
 require(factory&&factory->get_plugin_count(factory)==1,"factory");
 auto desc=factory->get_plugin_descriptor(factory,0);
 clap_host_t host{CLAP_VERSION,nullptr,"Terrarium multi-instance check","Utopian test","","1",ext,noop,noop,noop};
 auto makePartner=[](Instance& x){x.request("Sim speed",13);x.request("Root key",7);x.request("Biome",5);};
 auto partnerBlock=[](Instance& x,int i){
   if(i==300){x.request("Reseed",1);x.request("Reseed",0);}
   x.block(i);
 };
 auto emit=[](const char* name,const Out& o){
   require(o.notes>0&&o.offs>0&&o.cc>0,"instrument emits MIDI");
   std::printf("%s notes=%u offs=%u CC=%u digest=%016" PRIx64 "\n",name,o.notes,o.offs,o.cc,o.digest);
 };
 Instance a(factory->create_plugin(factory,&host,desc->id));
 if(partnerSolo){
   makePartner(a);a.start();
   for(int i=0;i<600;++i)partnerBlock(a,i);
   emit("partner",a.output);
   a.stop();entry->deinit();dlclose(lib);
   return 0;
 }
 a.request("Sim speed",30);a.start();
 if(paired){
   Instance b(factory->create_plugin(factory,&host,desc->id));
   makePartner(b);b.start();
   if(concurrent){
     std::thread worker([&]{for(int i=0;i<600;++i)partnerBlock(b,i);});
     for(int i=0;i<600;++i)a.block(i);
     worker.join();
   }else{
     for(int i=0;i<600;++i){a.block(i);partnerBlock(b,i);}
   }
   emit("partner",b.output);
   b.stop();
 }else if(migrated) {
   for(int i=0;i<300;++i)a.block(i);
   std::thread worker([&]{for(int i=300;i<600;++i)a.block(i);});
   worker.join();
 }else for(int i=0;i<600;++i)a.block(i);
 // Destruction of the other instance must not alter the first's next pass.
 for(int i=600;i<1200;++i)a.block(i);
 emit("first",a.output);
 a.stop();entry->deinit();dlclose(lib);

}
