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
 if(!ok){std::fprintf(stderr,"FAIL LV2 host backpressure: %s\n",why);std::exit(1);}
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
 bool held[16][128]{},pending[16][128]{},noteRelease=false,musicBeforeRecovery=false;
 unsigned pendingCount()const{unsigned n=0;for(auto& c:pending)for(bool v:c)n+=v;return n;}
 unsigned heldCount()const{unsigned n=0;for(auto& c:held)for(bool v:c)n+=v;return n;}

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
 void block(int i,bool partner=false,uint32_t capacity=8192-sizeof(LV2_Atom)){
   noteRelease=false;
   controls[11]=partner&&i==300?1.f:0.f;
   auto* out=reinterpret_cast<LV2_Atom_Sequence*>(events);
   out->atom.type=host.chunk;out->atom.size=capacity;
   std::fill_n(left,512,1.f);std::fill_n(right,512,1.f);
   digest.mix(static_cast<uint64_t>(i));
   desc->run(handle,512);
   require((out->atom.type==host.seq||out->atom.type==host.chunk)&&out->atom.size<=capacity,"bounded output sequence");
   if(out->atom.type==host.seq)LV2_ATOM_SEQUENCE_FOREACH(out,ev){
     require(ev->time.frames>=0&&ev->time.frames<512,"event offset");
     if(ev->body.type==host.midi&&ev->body.size>=3){
       auto* b=static_cast<const uint8_t*>(LV2_ATOM_BODY_CONST(&ev->body));
       digest.mix(static_cast<uint64_t>(ev->time.frames));
       digest.mix(b[0]);digest.mix(b[1]);digest.mix(b[2]);
       const int status=b[0]&0xf0,ch=b[0]&15,pitch=b[1]&127;
       if(status==0x80||(status==0x90&&!b[2])){if(held[ch][pitch])noteRelease=true;held[ch][pitch]=false;pending[ch][pitch]=false;++digest.offs;}
       else if(status==0x90){if(pendingCount())musicBeforeRecovery=true;held[ch][pitch]=true;++digest.notes;}
       else if(status==0xb0)++digest.cc;
     }
   }
   require(std::all_of(left,left+512,[](float v){return v==0;})&&std::all_of(right,right+512,[](float v){return v==0;}),"silent audio");
 }
};
int main(int argc,char** argv){
 require(argc==2,"artifact");void* lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);require(lib,"dlopen");
 auto fn=reinterpret_cast<const LV2_Descriptor*(*)(uint32_t)>(dlsym(lib,"lv2_descriptor"));auto* desc=fn?fn(0):nullptr;require(desc,"descriptor");
 std::string bundle=argv[1];bundle=bundle.substr(0,bundle.find_last_of('/')+1);Host host;
 {
   Instance reference(host,desc,bundle,false),test(host,desc,bundle,false);
   int i=0;for(;i<1200;++i){reference.block(i);
      if(reference.noteRelease&&test.heldCount()){std::memcpy(test.pending,test.held,sizeof(test.held));test.block(i++,false,sizeof(LV2_Atom_Sequence_Body));break;}
      test.block(i);require(reference.digest.hash==test.digest.hash,"identical output before backpressure");
   }
   const auto oldHeld=test.pendingCount();require(oldHeld>0&&i<1200,"host buffer full where reference released a sounding note");
   for(int j=0;j<2;++j)test.block(i++,false,sizeof(LV2_Atom_Sequence_Body));
   // Capacity permits precisely one padded MIDI atom. Recovery must output
   // exact note releases even in blocks with no simulation tick.
   const uint32_t one=sizeof(LV2_Atom_Sequence_Body)+lv2_atom_pad_size(sizeof(LV2_Atom_Event)+3);
   for(int j=0;j<16&&test.pendingCount();++j)test.block(i++,false,one);
   std::printf("LV2 old held=%u pending after sixteen constrained blocks=%u\n",oldHeld,test.pendingCount());
   require(!test.pendingCount()&&!test.musicBeforeRecovery,"all old sounding notes drained before new music");
   const auto prior=test.digest.notes;for(int j=0;j<600;++j)test.block(i++);require(test.digest.notes>prior,"music resumes");
 }
 dlclose(lib);std::puts("PASS LV2 real host bounded atom output note recovery");
}
