// Actual pinned DPF exporter pointer and real plugin DSP, no display required.
#include "src/DistrhoPluginInternal.hpp"
#include "TerrariumShared.hpp"
#include "TerrariumParameterState.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>
START_NAMESPACE_DISTRHO
std::shared_ptr<TerrariumInstanceView> acquireTerrariumEditorView(void*);
END_NAMESPACE_DISTRHO
using namespace DISTRHO_NAMESPACE;
static void require(bool ok,const char* why){
 if(!ok){std::cerr<<"FAIL DPF editor binding: "<<why<<'\n';std::exit(1);}
}
static bool midi(void*,const MidiEvent&){return true;}
static uint64_t digest(const std::vector<uint32_t>& pixels){
 uint64_t h=14695981039346656037ull;
 for(auto v:pixels){h^=v;h*=1099511628211ull;}
 return h;
}
int main(){
 d_nextBufferSize=512;d_nextSampleRate=48000.;d_nextPluginIsDummy=false;
 auto a=std::make_unique<PluginExporter>(nullptr,midi,nullptr,nullptr);
 auto b=std::make_unique<PluginExporter>(nullptr,midi,nullptr,nullptr);
 a->setParameterValue(kParamTps,30);b->setParameterValue(kParamTps,30);
 a->setParameterValue(kParamBiome,float(CITY));b->setParameterValue(kParamBiome,float(OCEAN));
 auto va=acquireTerrariumEditorView(a->getInstancePointer());
 auto vb=acquireTerrariumEditorView(b->getInstancePointer());
 require(va&&vb&&va!=vb&&!acquireTerrariumEditorView(nullptr),"exact exporter instance binding, no fallback");
 TerrariumEditorLease a1(va),a2(va),b1(vb);
 require(va->frames.viewers.load()==2&&vb->frames.viewers.load()==1,"two windows vs one");
 std::vector<uint32_t> p((size_t)W*H),q(p.size()),r(p.size());
 uint32_t x=0,y=0,z=0;
 float l[512]{},rr[512]{};float* out[2]={l,rr};
 a->activate();b->activate();
 a->run(nullptr,out,512);b->run(nullptr,out,512);
 require(a1.copyIfNew(p,x)&&a2.copyIfNew(q,y)&&b1.copyIfNew(r,z),"actual DSP delivered both distinct frames");
 require(p==q&&digest(p)!=digest(r),"same instance pixels equal; different instances distinct");
 require(va->frames.biome.load()==CITY&&vb->frames.biome.load()==OCEAN,"correct biome metadata");
 const auto oldA=x,oldB=z;
 b->setParameterValue(kParamBiome,float(SKY));
 for(int i=0;i<5;++i)b->run(nullptr,out,512);
 require(b1.copyIfNew(r,z)&&z>oldB&&vb->frames.biome.load()==SKY,"second instance new frame");
 require(!a1.copyIfNew(p,x)&&x==oldA&&va->frames.biome.load()==CITY,"first instance untouched");
 b->deactivate();b.reset();vb.reset();
 require(!b1.alive()&&!b1.copyIfNew(r,z)&&a1.alive(),"DSP destruction cannot dangle editor or affect survivor");
 for(int i=0;i<5;++i)a->run(nullptr,out,512);
 require(a1.copyIfNew(p,x)&&a2.copyIfNew(q,y)&&p==q&&x>oldA,"first survives second teardown");
 a->deactivate();a.reset();va.reset();
 require(!a1.alive()&&!a2.alive(),"editor leases remain safe after DSP teardown");
 std::cout<<"PASS actual DPF instance pointer, three editors, independent frames, reseed and teardown\n";
}
