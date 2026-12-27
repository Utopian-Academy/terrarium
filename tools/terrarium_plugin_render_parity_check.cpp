// Actual pinned DPF standalone PluginExporter, real plugin DSP and
// instance-owned editor frame bridge. No visible DAW window is opened.
#include "src/DistrhoPluginInternal.hpp"
#include "TerrariumShared.hpp"
#include "TerrariumParameterState.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
START_NAMESPACE_DISTRHO
std::shared_ptr<TerrariumInstanceView> acquireTerrariumEditorView(void*);
END_NAMESPACE_DISTRHO
using namespace DISTRHO_NAMESPACE;
static void require(bool b,const char* message){if(!b){std::fprintf(stderr,"FAIL plugin render parity: %s\n",message);std::exit(1);}}
static void mix(uint64_t& h,uint64_t value){h^=value;h*=1099511628211ull;}
struct MidiTrace {
 uint64_t hash=14695981039346656037ull;
 unsigned block=0,count=0;
};
static bool midi(void* context,const MidiEvent& event){
 auto& m=*static_cast<MidiTrace*>(context);
 require(event.frame<512&&event.size==3,"MIDI event bounds");
 mix(m.hash,m.block);mix(m.hash,event.frame);
 for(unsigned i=0;i<event.size;++i)mix(m.hash,event.data[i]);
 ++m.count;return true;
}
static uint64_t pixels(const std::vector<uint32_t>& p){
 uint64_t h=14695981039346656037ull;for(auto v:p)mix(h,v);return h;
}
static uint64_t parameters(PluginExporter& p){
 uint64_t h=14695981039346656037ull;
 for(uint32_t i=0;i<kParamCount;++i){
    float v=p.getParameterValue(i);uint32_t bits;std::memcpy(&bits,&v,sizeof bits);mix(h,bits);
 }
 return h;
}
int main(){
 d_nextBufferSize=512;d_nextSampleRate=48000.;d_nextPluginIsDummy=false;
 for(int biome=0;biome<BIOME_COUNT;++biome){
  uint64_t audioMidi[2]{},paramHash[2]{};
  unsigned midiCount[2]{};
  for(int visible=0;visible<2;++visible){
   MidiTrace m;
   auto dsp=std::make_unique<PluginExporter>(&m,midi,nullptr,nullptr);
   dsp->setParameterValue(kParamTps,30);dsp->setParameterValue(kParamBiome,float(biome));
   auto view=acquireTerrariumEditorView(dsp->getInstancePointer());
   require(bool(view),"actual exporter view");
   TerrariumEditorLease editor(visible?view:nullptr);
   std::vector<uint32_t> frame((size_t)W*H);
   uint32_t sequence=0;unsigned rendered=0;
   float left[512],right[512];float* output[2]={left,right};
   dsp->activate();
   for(unsigned block=0;block<96;++block){
      m.block=block;std::fill_n(left,512,1.f);std::fill_n(right,512,1.f);
      dsp->run(nullptr,output,512);
      for(unsigned i=0;i<512;++i)require(left[i]==0.f&&right[i]==0.f,"MIDI generator audio remains silent");
      if(editor.copyIfNew(frame,sequence)){
        require(visible&&view->frames.biome.load()==biome,"exact rendered biome");
        std::printf("FRAME %d %d %d %016llx\n",biome,view->frames.tick.load(),view->frames.weather.load(),(unsigned long long)pixels(frame));
        ++rendered;
      }
   }
   require((visible&&rendered>=25)||(!visible&&rendered==0),"actual frame bridge viewer gating");
   paramHash[visible]=parameters(*dsp);audioMidi[visible]=m.hash;midiCount[visible]=m.count;
   dsp->deactivate();dsp.reset();require(!editor.alive(),"lease invalidates with DSP destruction");
  }
  require(audioMidi[0]==audioMidi[1]&&paramHash[0]==paramHash[1]&&midiCount[0]==midiCount[1],"editor work cannot change MIDI/parameters");
  std::printf("DSP %d MIDI %u %016llx PARAM %016llx\n",biome,midiCount[0],(unsigned long long)audioMidi[0],(unsigned long long)paramHash[0]);
 }
 std::puts("PASS actual DPF exporter renderer and editor-closed/open MIDI and parameters, all biomes");
}
