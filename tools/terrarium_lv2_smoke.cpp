// Minimal Linux LV2 ABI smoke using DPF bundled LV2 headers.
#include "lv2/lv2.h"
#include "lv2/urid.h"
#include "lv2/atom.h"
#include "lv2/atom-util.h"
#include "lv2/options.h"
#include "lv2/buf-size.h"
#include "lv2/midi.h"
#include "lv2/ui.h"
#include "lv2/data-access.h"
#include "lv2/instance-access.h"
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <map>
#include <string>
#include <cstdint>
static void check(bool b,const char* m){if(!b){std::fprintf(stderr,"FAIL LV2: %s\n",m);std::exit(1);}}
// Observe the actual UI descriptor's direct-access request without a
// display server. Deliberately return null after recording the exact LV2
// handle so DPF safely stops before constructing a native window.
struct DirectAccess {void*(*get_instance_pointer)(LV2_Handle);};
static LV2_Handle observedInstance=nullptr;
static unsigned instanceRequests=0;
static void* observeInstance(LV2_Handle handle){
 observedInstance=handle;++instanceRequests;return nullptr;
}
static const void* observeExtension(const char* uri){
 static const DirectAccess bridge{observeInstance};
 return !std::strcmp(uri,"urn:distrho:direct-access")?&bridge:nullptr;
}
struct Map{std::map<std::string,LV2_URID> uris;};
static LV2_URID mapUri(LV2_URID_Map_Handle handle,const char* uri){
 auto& m=static_cast<Map*>(handle)->uris;
 auto it=m.find(uri);if(it!=m.end())return it->second;
 auto id=LV2_URID(m.size()+1);m.emplace(uri,id);return id;
}
int main(int argc,char** argv){
 const bool direct=argc==3&&!std::strcmp(argv[2],"--direct");
 check(argc==2||direct,"artifact argument [--direct]");void* lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!lib){std::fprintf(stderr,"%s\n",dlerror());return 1;}
 using Descriptor=const LV2_Descriptor*(*)(uint32_t);
 auto fn=(Descriptor)dlsym(lib,"lv2_descriptor");auto d=fn?fn(0):nullptr;check(d&&d->URI,"descriptor");
 Map m;LV2_URID_Map map{&m,mapUri};
 auto atomInt=mapUri(&m,LV2_ATOM__Int);auto chunk=mapUri(&m,LV2_ATOM__Chunk);auto seq=mapUri(&m,LV2_ATOM__Sequence);auto midi=mapUri(&m,LV2_MIDI__MidiEvent);
 int32_t block=512;
 LV2_Options_Option opts[]={{LV2_OPTIONS_INSTANCE,0,mapUri(&m,LV2_BUF_SIZE__nominalBlockLength),sizeof(block),atomInt,&block},
 {LV2_OPTIONS_INSTANCE,0,mapUri(&m,LV2_BUF_SIZE__maxBlockLength),sizeof(block),atomInt,&block},{}};
 LV2_Feature mapF{LV2_URID__map,&map},optionF{LV2_OPTIONS__options,opts},bounded{LV2_BUF_SIZE__boundedBlockLength,nullptr};
 const LV2_Feature* features[]={&mapF,&optionF,&bounded,nullptr};
 std::string bundle=argv[1];bundle=bundle.substr(0,bundle.find_last_of('/')+1);
 auto h=d->instantiate(d,48000,bundle.c_str(),features);check(h,"instantiate");
 // Production DPF extension used by LV2UI::instantiate. Two host handles
 // must identify different real DSP instances without any global lookup.
 const auto* access=static_cast<const DirectAccess*>(d->extension_data("urn:distrho:direct-access"));
 if(direct){
   auto ui=reinterpret_cast<const LV2UI_Descriptor*(*)(uint32_t)>(dlsym(lib,"lv2ui_descriptor"));
   check(access&&ui&&ui(0),"monolithic direct-access and UI descriptor");
   check(std::strcmp(d->URI,"https://github.com/utopian-academy/terrarium")==0,"stable LV2 URI");
   auto h2=d->instantiate(d,48000,bundle.c_str(),features);check(h2,"second LV2 handle");
   auto p1=access->get_instance_pointer(h);auto p2=access->get_instance_pointer(h2);
   check(p1&&p2&&p1!=p2,"distinct actual LV2 plugin instance pointers");
   LV2_Extension_Data_Feature observer{observeExtension};
   LV2_Feature dataFeature{LV2_DATA_ACCESS_URI,&observer};
   LV2_Feature instanceFeature{LV2_INSTANCE_ACCESS_URI,h};
   const LV2_Feature* editorFeatures[]={&mapF,&optionF,&bounded,&dataFeature,&instanceFeature,nullptr};
   for (LV2_Handle expected:{h,h2}) {
     observedInstance=nullptr;const auto count=instanceRequests;
     instanceFeature.data=expected;
     LV2UI_Widget ignored=nullptr;
     auto result=ui(0)->instantiate(ui(0),d->URI,bundle.c_str(),nullptr,nullptr,&ignored,editorFeatures);
     check(!result&&instanceRequests==count+1&&observedInstance==expected,
           "actual UI descriptor requests exact host instance then rejects unavailable pointer");
   }
   d->cleanup(h2);
   // A host lacking the required data/instance-access feature must fail
   // before UI/window creation rather than guess a different instance.
   LV2UI_Widget widget=nullptr;
   auto denied=ui(0)->instantiate(ui(0),d->URI,bundle.c_str(),nullptr,nullptr,&widget,features);
   check(!denied,"missing direct-access features rejected without guessing");
   std::puts("PASS LV2 monolithic UI ABI: exact requested DSP handles, distinct real pointers, missing access fails safely");
 }else check(!access,"default LV2 direct-access extension remains absent");

 float left[512],right[512];alignas(8) uint8_t events[8192]{};
 auto* output=(LV2_Atom_Sequence*)events;
 float control[12]={30,0,1,1,1,1,1,1,.06f,0,2,0};
 d->connect_port(h,0,left);d->connect_port(h,1,right);d->connect_port(h,2,events);
 for(uint32_t i=0;i<12;++i)d->connect_port(h,3+i,&control[i]);
 if(d->activate)d->activate(h);
 unsigned ons=0,offs=0,cc=0,prior=0;
 for(int k=0;k<1200;++k){
   if(k==600)prior=ons;control[11]=k==600?1.f:0.f;
   // Hosts advertise writable capacity as Chunk; if plugin writes no
   // events, the unchanged Chunk is not a sequence of old MIDI.
   output->atom.type=chunk;output->atom.size=sizeof(events)-sizeof(LV2_Atom);
   std::fill_n(left,512,1.f);std::fill_n(right,512,1.f);
   d->run(h,512);
   check((output->atom.type==seq||output->atom.type==chunk)&&output->atom.size<=sizeof(events)-sizeof(LV2_Atom),"bounded event sequence");
   if(output->atom.type==seq) LV2_ATOM_SEQUENCE_FOREACH(output,ev){
     check(ev->time.frames>=0&&ev->time.frames<512,"event offset");
     if(ev->body.type==midi&&ev->body.size>=3){const uint8_t* b=(const uint8_t*)LV2_ATOM_BODY_CONST(&ev->body);
       switch(b[0]&0xf0){case 0x90:++(b[2]?ons:offs);break;case 0x80:++offs;break;case 0xb0:++cc;break;}
     }
   }
   check(std::all_of(left,left+512,[](float x){return x==0;})&&std::all_of(right,right+512,[](float x){return x==0;}),"silent audio");
 }
 check(prior>0&&ons>prior&&offs>0&&cc>0,"MIDI before/after reseed");
 if(d->deactivate)d->deactivate(h);d->cleanup(h);dlclose(lib);
 std::printf("PASS LV2 ABI: 1200 blocks MIDI notes=%u offs=%u CC=%u before reseed=%u, silent audio and cleanup\n",ons,offs,cc,prior);
}
