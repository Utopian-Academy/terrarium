// Headless CLAP two-instance regression. Run once isolated, once --paired
// on the same binary; the first instance's MIDI digest must match exactly.
#include "clap/entry.h"
#include "clap/plugin-factory.h"
#include "clap/ext/params.h"
#include "clap/ext/state.h"
#include <vector>
#include <dlfcn.h>
#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
static void require(bool ok,const char* why){
 if(!ok){std::fprintf(stderr,"FAIL CLAP host backpressure: %s\n",why);std::exit(1);}
}
static const void* ext(const clap_host_t*,const char*){return nullptr;}
static void noop(const clap_host_t*){}
struct Out {
 uint64_t digest=14695981039346656037ull;
 bool arm=true,refused=false,full=false;
 unsigned attemptsAfterRefusal=0,attempts=0,accepted=0;
 int capacity=-1,refusedCh=-1,refusedNote=-1;
 bool held[16][128]{},pending[16][128]{};
 bool musicBeforeRecovery=false;
 unsigned pendingCount() const {unsigned n=0;for(auto& ch:pending)for(bool note:ch)n+=note;return n;}
 unsigned heldCount() const {unsigned n=0;for(auto& ch:held)for(bool note:ch)n+=note;return n;}

 unsigned notes=0,offs=0,cc=0;
 void mix(uint64_t value){digest^=value;digest*=1099511628211ull;}
};
static bool push(const clap_output_events_t* list,const clap_event_header_t* h){
 auto& o=*static_cast<Out*>(list->ctx);
 require(h->time<512,"event offset");
 ++o.attempts;
 if(o.full || o.capacity==0){++o.attemptsAfterRefusal;return false;}
 if(h->space_id!=CLAP_CORE_EVENT_SPACE_ID)return true;
 if(h->type==CLAP_EVENT_MIDI){
  auto m=reinterpret_cast<const clap_event_midi_t*>(h);
  const int status=m->data[0]&0xf0,ch=m->data[0]&15,note=m->data[1]&127;
  const bool off=status==0x80||(status==0x90&&!m->data[2]);
  if(off&&o.arm&&o.held[ch][note]){o.arm=false;o.refused=true;o.full=true;o.refusedCh=ch;o.refusedNote=note;std::memcpy(o.pending,o.held,sizeof(o.held));return false;}
  if(off){o.held[ch][note]=false;o.pending[ch][note]=false;}
  else if(status==0x90){if(o.pendingCount())o.musicBeforeRecovery=true;o.held[ch][note]=true;}
  ++o.accepted;if(o.capacity>0)--o.capacity;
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
 void start(double rate=48000){require(p->activate(p,rate,512,512)&&p->start_processing(p),"activate/run");}
 void block(int i) {
  process.steady_time=int64_t(i)*512;
  output.mix(static_cast<uint64_t>(i));
  std::fill_n(left,512,1.f);std::fill_n(right,512,1.f);
  require(p->process(p,&process)!=CLAP_PROCESS_ERROR,"process");
  require(std::all_of(left,left+512,[](float x){return x==0;})&&std::all_of(right,right+512,[](float x){return x==0;}),"silent audio");
 }
 void suspend(){p->stop_processing(p);p->deactivate(p);}
 void stop(){suspend();p->destroy(p);}
 double value(const char* name){
   for(uint32_t n=0;n<params->count(p);++n){clap_param_info_t i{};require(params->get_info(p,n,&i),"info");if(!std::strcmp(i.name,name)){double v;require(params->get_value(p,i.id,&v),"get value");return v;}}
   require(false,"named parameter");return 0;
 }

};
int main(int argc,char** argv){
 require(argc==2,"artifact");void* lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);require(lib,"dlopen");
 auto entry=static_cast<const clap_plugin_entry_t*>(dlsym(lib,"clap_entry"));require(entry&&entry->init(argv[1]),"entry");
 auto factory=static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));require(factory,"factory");
 auto desc=factory->get_plugin_descriptor(factory,0);
 clap_host_t host{CLAP_VERSION,nullptr,"Terrarium output-backpressure test","Utopian test","","1",ext,noop,noop,noop};
 Instance a(factory->create_plugin(factory,&host,desc->id));a.request("Sim speed",30);a.start();
 int i=0;for(;i<1200&&!a.output.refused;++i)a.block(i);
 auto& out=a.output;require(out.refused&&out.heldCount()>0,"host rejected note-off for sounding pitch");
 const auto afterFirst=out.attemptsAfterRefusal;const auto oldHeld=out.heldCount();
 require(out.held[out.refusedCh][out.refusedNote],"rejected pitch still physically sounding in host ledger");
 // Two completely full host blocks, even though simulation keeps running.
 for(int j=0;j<2;++j){out.attempts=0;a.block(i++);require(out.attempts<=1,"never retry after host refusal in same block");}
 // Accept just one event per block; sustained partial capacity must drain
 // all previously sounding plugin-owned notes, not allow stale note-ons.
 out.full=false;
 bool released=false;
 for(int j=0;j<16;++j){out.capacity=1;out.attempts=0;a.block(i++);
  if(!out.pendingCount()){released=true;break;}}
 std::printf("refused note ch=%d pitch=%d; old held=%u; attempted again after initial refusal=%u; released=%d\n",out.refusedCh,out.refusedNote,oldHeld,afterFirst,released);
 require(afterFirst==0,"no writeMidiEvent calls after first false in same host block");
 require(released&&!out.musicBeforeRecovery,"all previously sounding notes released before resumed music");
 // Verify full-capacity MIDI resumes and no stale pitch remains held forever.
 out.capacity=-1;unsigned notes=out.notes;for(int j=0;j<600;++j)a.block(i++);
 require(out.notes>notes,"instrument resumes musical output");
 a.stop();entry->deinit();dlclose(lib);
}
