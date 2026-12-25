// Minimal Linux LV2 ABI smoke using DPF bundled LV2 headers.
#include "lv2/lv2.h"
#include "lv2/urid.h"
#include "lv2/atom.h"
#include "lv2/atom-util.h"
#include "lv2/options.h"
#include "lv2/buf-size.h"
#include "lv2/midi.h"
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <map>
#include <string>
#include <cstdint>
static void check(bool b,const char* m){if(!b){std::fprintf(stderr,"FAIL LV2: %s\n",m);std::exit(1);}}
struct Map{std::map<std::string,LV2_URID> uris;};
static LV2_URID mapUri(LV2_URID_Map_Handle handle,const char* uri){
 auto& m=static_cast<Map*>(handle)->uris;
 auto it=m.find(uri);if(it!=m.end())return it->second;
 auto id=LV2_URID(m.size()+1);m.emplace(uri,id);return id;
}
int main(int argc,char** argv){
 check(argc==2,"artifact argument");void* lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!lib){std::fprintf(stderr,"%s\n",dlerror());return 1;}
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
