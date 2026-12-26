// Test actual LV2 wrappers, not a mock MIDI sink. Separate host runs must
// produce identical per-instrument MIDI and sample offsets with a second
// instance interleaved, concurrently processed, reseeded and destroyed.
#include "lv2/lv2.h"
#include "lv2/urid.h"
#include "lv2/atom.h"
#include "lv2/atom-util.h"
#include "lv2/options.h"
#include "lv2/buf-size.h"
#include "lv2/midi.h"
#include <dlfcn.h>
#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
static void require(bool ok,const char* why){
 if(!ok){std::fprintf(stderr,"FAIL LV2 multi: %s\n",why);std::exit(1);}
}
struct Map{std::map<std::string,LV2_URID> uris;std::mutex lock;};
static LV2_URID mapUri(LV2_URID_Map_Handle handle,const char* uri){
 auto& m=*static_cast<Map*>(handle);std::lock_guard<std::mutex> guard(m.lock);
 auto it=m.uris.find(uri);if(it!=m.uris.end())return it->second;
 auto id=LV2_URID(m.uris.size()+1);m.uris.emplace(uri,id);return id;
}
struct Host{
 Map m; LV2_URID_Map map{&m,mapUri};
 LV2_URID atomInt=mapUri(&m,LV2_ATOM__Int),chunk=mapUri(&m,LV2_ATOM__Chunk),
          seq=mapUri(&m,LV2_ATOM__Sequence),midi=mapUri(&m,LV2_MIDI__MidiEvent);
 int32_t block=512;
 LV2_Options_Option opts[3]={
   {LV2_OPTIONS_INSTANCE,0,mapUri(&m,LV2_BUF_SIZE__nominalBlockLength),sizeof(block),atomInt,&block},
   {LV2_OPTIONS_INSTANCE,0,mapUri(&m,LV2_BUF_SIZE__maxBlockLength),sizeof(block),atomInt,&block},{}};
 LV2_Feature mapF{LV2_URID__map,&map},optionF{LV2_OPTIONS__options,opts},bounded{LV2_BUF_SIZE__boundedBlockLength,nullptr};
 const LV2_Feature* features[4]={&mapF,&optionF,&bounded,nullptr};
};
struct Digest{
 uint64_t hash=14695981039346656037ull;
 unsigned notes=0,offs=0,cc=0;
 void mix(uint64_t v){hash^=v;hash*=1099511628211ull;}
};
struct Instance{
 Host& host;
 const LV2_Descriptor* desc;
 LV2_Handle handle;
 float left[512]{},right[512]{};
 alignas(8) uint8_t events[8192]{};
 float controls[12]={30,0,1,1,1,1,1,1,.06f,0,3,0};
 Digest digest;
 explicit Instance(Host& s,const LV2_Descriptor* d,const std::string& bundle,bool partner)
   :host(s),desc(d),handle(d->instantiate(d,48000,bundle.c_str(),s.features)){
   require(handle,"instantiate");
   if(partner){controls[0]=13;controls[1]=5;controls[9]=7;}
   d->connect_port(handle,0,left);d->connect_port(handle,1,right);
   d->connect_port(handle,2,events);
   for(uint32_t i=0;i<12;++i)d->connect_port(handle,3+i,&controls[i]);
   if(d->activate)d->activate(handle);
 }
 ~Instance(){if(desc->deactivate)desc->deactivate(handle);desc->cleanup(handle);}
 Instance(const Instance&)=delete;Instance& operator=(const Instance&)=delete;
 void resume(){if(desc->deactivate)desc->deactivate(handle);if(desc->activate)desc->activate(handle);}
 void block(int i,bool partner=false){
   controls[11]=partner&&i==300?1.f:0.f;
   auto* out=reinterpret_cast<LV2_Atom_Sequence*>(events);
   out->atom.type=host.chunk;out->atom.size=sizeof(events)-sizeof(LV2_Atom);
   std::fill_n(left,512,1.f);std::fill_n(right,512,1.f);
   digest.mix(static_cast<uint64_t>(i));
   desc->run(handle,512);
   require((out->atom.type==host.seq||out->atom.type==host.chunk)&&out->atom.size<=sizeof(events)-sizeof(LV2_Atom),"bounded output sequence");
   if(out->atom.type==host.seq)LV2_ATOM_SEQUENCE_FOREACH(out,ev){
     require(ev->time.frames>=0&&ev->time.frames<512,"event offset");
     if(ev->body.type==host.midi&&ev->body.size>=3){
       auto* b=static_cast<const uint8_t*>(LV2_ATOM_BODY_CONST(&ev->body));
       digest.mix(static_cast<uint64_t>(ev->time.frames));
       digest.mix(b[0]);digest.mix(b[1]);digest.mix(b[2]);
       switch(b[0]&0xf0){case 0x90:++(b[2]?digest.notes:digest.offs);break;case 0x80:++digest.offs;break;case 0xb0:++digest.cc;break;}
     }
   }
   require(std::all_of(left,left+512,[](float v){return v==0;})&&std::all_of(right,right+512,[](float v){return v==0;}),"silent audio");
 }
};
static void emit(const char* name,const Digest& d){
 require(d.notes>0&&d.offs>0&&d.cc>0,"instrument emits MIDI");
 std::printf("%s notes=%u offs=%u CC=%u digest=%016" PRIx64 "\n",name,d.notes,d.offs,d.cc,d.hash);
}
int main(int argc,char** argv){
 require(argc==2||argc==3,"artifact [--paired|--concurrent|--migrated|--partner-solo|--suspended]");
 std::string mode=argc==3?argv[2]:"";
 require(mode.empty()||mode=="--paired"||mode=="--concurrent"||mode=="--migrated"||mode=="--partner-solo"||mode=="--suspended","valid mode");
 void* lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);require(lib,"dlopen");
 auto fn=reinterpret_cast<const LV2_Descriptor*(*)(uint32_t)>(dlsym(lib,"lv2_descriptor"));
 auto* desc=fn?fn(0):nullptr;
 require(desc&&std::strcmp(desc->URI,"https://github.com/utopian-academy/terrarium")==0,"stable URI");
 std::string bundle=argv[1];bundle=bundle.substr(0,bundle.find_last_of('/')+1);
 Host host;
 {
   if(mode=="--partner-solo"){
     Instance b(host,desc,bundle,true);
     for(int i=0;i<600;++i)b.block(i,true);
     emit("partner",b.digest);
   }else{
     Instance a(host,desc,bundle,false);
     if(mode=="--paired"||mode=="--concurrent"){
       Instance b(host,desc,bundle,true);
       struct DirectAccess{void*(*get_instance_pointer)(LV2_Handle);};
       auto* direct=static_cast<const DirectAccess*>(desc->extension_data("urn:distrho:direct-access"));
       if(direct){
         auto* p1=direct->get_instance_pointer(a.handle),*p2=direct->get_instance_pointer(b.handle);
         require(p1&&p2&&p1!=p2,"actual LV2 distinct direct-access instances");
       }
       if(mode=="--concurrent"){
         std::thread worker([&]{for(int i=0;i<600;++i)b.block(i,true);});
         for(int i=0;i<600;++i)a.block(i);
         worker.join();
       }else for(int i=0;i<600;++i){a.block(i);b.block(i,true);}
       emit("partner",b.digest);
     }else if(mode=="--migrated"){
       for(int i=0;i<300;++i)a.block(i);
       std::thread worker([&]{for(int i=300;i<600;++i)a.block(i);});
       worker.join();
     }else for(int i=0;i<600;++i){if(mode=="--suspended"&&(i==173||i==359))a.resume();a.block(i);}
     // Partner already stopped/destroyed; A must continue unchanged.
     for(int i=600;i<1200;++i)a.block(i);
     emit("first",a.digest);
   }
 }
 dlclose(lib);
}
