// Minimal Linux VST3 ABI audio-processor smoke, no DAW or editor.
// DPF's bundled travesty headers describe the VST3 ABI.
#include "travesty/factory.h"
#include "travesty/component.h"
#include "travesty/audio_processor.h"
#include "travesty/edit_controller.h"
#include "travesty/bstream.h"
#include <vector>
#include <cmath>
#include <cinttypes>
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
static void check(bool b,const char* m){if(!b){std::fprintf(stderr,"FAIL VST3 host backpressure: %s\n",m);std::exit(1);}}
static unsigned ons=0,offs=0,cc=0;static bool bad=false;
static bool held[16][128]{},pending[16][128]{},armed=true,full=false,refused=false,musicBeforeRecovery=false;
static int capacity=-1,refusedCh=-1,refusedPitch=-1;
static unsigned attempts=0,afterRefusal=0;
static unsigned pendingCount(){unsigned n=0;for(auto& c:pending)for(bool v:c)n+=v;return n;}

static uint64_t digest=14695981039346656037ull;
static void mix(uint64_t v){digest^=v;digest*=1099511628211ull;}
static v3_result query(void* self,const v3_tuid iid,void** out){
 if(v3_tuid_match(iid,v3_event_list_iid)||v3_tuid_match(iid,v3_funknown_iid)){*out=self;return V3_OK;}
 *out=nullptr;return V3_NO_INTERFACE;
}
static uint32_t ref(void*){return 1;}
static uint32_t count(void*){return 0;}
static v3_result get(void*,int32_t,v3_event*){return V3_INVALID_ARG;}
static v3_result add(void*,v3_event* e){
 ++attempts;
 if(full||capacity==0){++afterRefusal;return V3_FALSE;}
 if(e->sample_offset<0||e->sample_offset>=512)bad=true;
 if(e->type==V3_EVENT_NOTE_OFF&&armed&&held[e->note_off.channel][e->note_off.pitch]){
   armed=false;full=true;refused=true;refusedCh=e->note_off.channel;refusedPitch=e->note_off.pitch;std::memcpy(pending,held,sizeof(held));return V3_FALSE;
 }
 if(e->type==V3_EVENT_NOTE_OFF){held[e->note_off.channel][e->note_off.pitch]=false;pending[e->note_off.channel][e->note_off.pitch]=false;}
 if(e->type==V3_EVENT_NOTE_ON){if(pendingCount())musicBeforeRecovery=true;held[e->note_on.channel][e->note_on.pitch]=true;}
 if(capacity>0)--capacity;
 mix(e->sample_offset);mix(e->type);
 if(e->type==V3_EVENT_NOTE_ON){++ons;mix(e->note_on.channel);mix(e->note_on.pitch);mix(std::lround(e->note_on.velocity*127));}
 else if(e->type==V3_EVENT_NOTE_OFF){++offs;mix(e->note_off.channel);mix(e->note_off.pitch);mix(std::lround(e->note_off.velocity*127));}
 else if(e->type==V3_EVENT_LEGACY_MIDI_CC_OUT){++cc;mix(e->midi_cc_out.channel);mix(e->midi_cc_out.cc_number);mix(e->midi_cc_out.value);mix(e->midi_cc_out.value2);}
 return V3_OK;
}
// A host supplies parameter-change queues even when no parameters are
// automated; DPF uses them for internal/trigger parameter synchronization.
static v3_param_id queueId=0;
static v3_result paramQuery(void*,const v3_tuid,void** out){*out=nullptr;return V3_NO_INTERFACE;}
static v3_param_id paramId(void*){return queueId;}
static int32_t queueCount(void*){return 0;}
static v3_result paramGet(void*,int32_t,int32_t*,double*){return V3_INVALID_ARG;}
static v3_result paramAdd(void*,int32_t offset,double,int32_t* idx){if(offset<0||offset>=512)bad=true;if(idx)*idx=0;return V3_OK;}
static v3_param_value_queue_cpp queueVT{{paramQuery,ref,ref},{paramId,queueCount,paramGet,paramAdd}};
static auto* queuePtr=&queueVT;
static v3_param_value_queue** noQueue(void*,int32_t){return nullptr;}
static v3_param_value_queue** addQueue(void*,const v3_param_id* id,int32_t* idx){queueId=*id;if(idx)*idx=0;return reinterpret_cast<v3_param_value_queue**>(&queuePtr);}
static bool automation=false;static v3_param_id inputId=0;static double inputValue=0.;
static int32_t inputCount(void*){return automation?1:0;}
static v3_param_id inputParamId(void*){return inputId;}
static int32_t pointCount(void*){return 1;}
static v3_result inputGet(void*,int32_t idx,int32_t* offset,double* value){if(idx)return V3_INVALID_ARG;*offset=0;*value=inputValue;return V3_OK;}
static v3_param_value_queue_cpp inputQueueVT{{paramQuery,ref,ref},{inputParamId,pointCount,inputGet,paramAdd}};
static auto* inputQueuePtr=&inputQueueVT;
static v3_param_value_queue** inputQueue(void*,int32_t idx){return automation&&!idx?reinterpret_cast<v3_param_value_queue**>(&inputQueuePtr):nullptr;}
static v3_param_value_queue** inputAdd(void*,const v3_param_id*,int32_t*){return nullptr;}
static bool titleEquals(const int16_t* title,const char* ascii){while(*ascii&&*title==*ascii){++title;++ascii;}return !*title&&!*ascii;}
int main(int argc,char** argv){
 check(argc==2,"artifact argument");void* lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!lib){std::fprintf(stderr,"%s\n",dlerror());return 1;}
 using Enter=bool(*)(void*);using Exit=bool(*)();using Factory=v3_plugin_factory**(*)();
 auto enter=(Enter)dlsym(lib,"ModuleEntry");auto exit=(Exit)dlsym(lib,"ModuleExit");
 check(!enter||enter(lib),"module entry");
 auto factory=(Factory)dlsym(lib,"GetPluginFactory");check(factory,"factory symbol");
 auto f=factory();check(f,"factory");
 v3_class_info ci{};bool found=false;
 for(int i=0;i<v3_cpp_obj(f)->num_classes(f);++i){
   if(v3_cpp_obj(f)->get_class_info(f,i,&ci)==V3_OK&&std::strcmp(ci.category,"Audio Module Class")==0){found=true;break;}
 }
 check(found,"audio module class");v3_component** comp=nullptr;
 check(v3_cpp_obj(f)->create_instance(f,ci.class_id,v3_component_iid,(void**)&comp)==V3_OK&&comp,"create component");
 check(v3_cpp_obj_initialize(comp,nullptr)==V3_OK,"component initialize");
 auto component=v3_cpp_obj(comp);
 v3_edit_controller** ctrl=nullptr;
 bool separate=v3_cpp_obj_query_interface(comp,v3_edit_controller_iid,&ctrl)!=V3_OK || !ctrl;
 // Existing VST3 controller must remain separate. A global direct-access
 // define would silently change this published class topology.
 check(separate,"existing VST3 separate-controller topology");
 if(separate){
   v3_tuid cid{};check(component->get_controller_class_id(comp,cid)==V3_OK,"controller ID");
   check(v3_cpp_obj(f)->create_instance(f,cid,v3_edit_controller_iid,(void**)&ctrl)==V3_OK&&ctrl,"create controller");
   check(v3_cpp_obj_initialize(ctrl,nullptr)==V3_OK,"controller initialize");
 }
 auto controller=v3_cpp_obj(ctrl);
 v3_param_id speed=0xffffffffu,reseed=0xffffffffu;
 for(int i=0;i<controller->get_parameter_count(ctrl);++i){
   v3_param_info info{};check(controller->get_parameter_info(ctrl,i,&info)==V3_OK,"param info");
   if(titleEquals(info.title,"Sim speed"))speed=info.param_id;
   if(titleEquals(info.title,"Reseed"))reseed=info.param_id;
 }
 check(speed!=0xffffffffu&&reseed!=0xffffffffu,"speed and reseed IDs");

 check(component->get_bus_count(comp,V3_AUDIO,V3_INPUT)==0&&component->get_bus_count(comp,V3_AUDIO,V3_OUTPUT)==1,"audio topology");
 check(component->get_bus_count(comp,V3_EVENT,V3_OUTPUT)==1,"MIDI event output");
 v3_audio_processor** proc=nullptr;check(v3_cpp_obj_query_interface(comp,v3_audio_processor_iid,&proc)==V3_OK&&proc,"audio processor");
 auto processor=v3_cpp_obj(proc);v3_speaker_arrangement stereo=V3_SPEAKER_L|V3_SPEAKER_R;
 check(processor->set_bus_arrangements(proc,nullptr,0,&stereo,1)==V3_OK,"stereo output");
 check(component->activate_bus(comp,V3_AUDIO,V3_OUTPUT,0,true)==V3_OK,"activate audio bus");
 check(component->activate_bus(comp,V3_EVENT,V3_OUTPUT,0,true)==V3_OK,"activate event bus");
 v3_process_setup setup{V3_REALTIME,V3_SAMPLE_32,512,48000.};
 check(processor->setup_processing(proc,&setup)==V3_OK&&component->set_active(comp,true)==V3_OK&&processor->set_processing(proc,true)==V3_OK,"setup/activate");
 v3_event_list_cpp eventVT{{query,ref,ref},{count,get,add}};
 auto* v=&eventVT;auto** outputEvents=(v3_event_list**)&v;
 float l[512],r[512];float* channels[2]={l,r};v3_audio_bus_buffers buffer{};buffer.num_channels=2;buffer.channel_buffers_32=channels;
 v3_param_changes_cpp changesVT{{paramQuery,ref,ref},{queueCount,noQueue,addQueue}};auto* changesPtr=&changesVT;
 v3_param_changes_cpp inputVT{{paramQuery,ref,ref},{inputCount,inputQueue,inputAdd}};auto* inputPtr=&inputVT;
 v3_process_data data{};data.process_mode=V3_REALTIME;data.symbolic_sample_size=V3_SAMPLE_32;data.nframes=512;data.num_output_buses=1;data.outputs=&buffer;data.output_events=outputEvents;data.input_params=reinterpret_cast<v3_param_changes**>(&inputPtr);data.output_params=reinterpret_cast<v3_param_changes**>(&changesPtr);
 auto block=[&](int i){automation=i==0;if(automation){inputId=speed;inputValue=1.;}attempts=0;check(processor->process(proc,&data)==V3_OK,"process block");};
 int i=0;for(;i<1200&&!refused;++i)block(i);
 check(refused&&pendingCount(),"host refused a sounding note release");const auto initial=afterRefusal,oldHeld=pendingCount();
 for(int j=0;j<2;++j){block(i++);check(attempts<=1,"only one refusal per block");}
 full=false;for(int j=0;j<16&&pendingCount();++j){capacity=1;block(i++);}
 std::printf("refused note ch=%d pitch=%d old held=%u after first refusal calls=%u pending=%u\n",refusedCh,refusedPitch,oldHeld,initial,pendingCount());
 check(initial==0,"no writes after host failure");check(!pendingCount()&&!musicBeforeRecovery,"all sounding notes released before new music");
 capacity=-1;unsigned before=ons;for(int j=0;j<600;++j)block(i++);check(ons>before&&!bad,"normal output resumes");
 check(processor->set_processing(proc,false)==V3_OK&&component->set_active(comp,false)==V3_OK,"stop/deactivate");
 if(separate)check(v3_cpp_obj_terminate(ctrl)==V3_OK,"controller terminate");v3_cpp_obj_unref(ctrl);
 v3_cpp_obj_unref(proc);check(v3_cpp_obj_terminate(comp)==V3_OK,"terminate");
 v3_cpp_obj_unref(comp);v3_cpp_obj_unref(f);if(exit)exit();dlclose(lib);
 std::puts("PASS VST3 real host bounded-output note recovery");
}
