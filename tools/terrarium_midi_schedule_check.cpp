#include "terrarium_audio.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
struct Sink:MidiSink{
 std::array<int,16> active{};int ons=0,offs=0,orphan=0,overlap=0;
 Sink(){enabled=true;active.fill(-1);}
 void sendNoteOn(int c,int n,int)override{if(active[c]>=0)++overlap;active[c]=n;++ons;}
 void sendNoteOff(int c,int n,int)override{if(active[c]!=n)++orphan;else active[c]=-1;++offs;}
 void sendCC(int,int,int)override{}
};
static void check(bool ok,const char* what){if(!ok){std::fprintf(stderr,"FAIL: %s\n",what);std::exit(1);}}
int main(){
 World world;Rng r(12345);seedWorld(world,r,MEADOW);
 Sink sink;g_midiMirror=&sink;SynthOut synth;int a=-1,b=-1,c=-1;
 std::vector<MidiParam> params;
 // No physical/host audio or copyrighted music needed; remember only MIDI
 // protocol ownership of generated note-on and note-off pairs.
 for(int t=0;t<1500;++t){synthTickMusic(synth,world,r,t,a,b,c,0,SCALE_PENTATONIC,params);}
 int before=sink.ons;
 a=b=c=-1;
 synthTickMusic(synth,world,r,0,a,b,c,0,SCALE_PENTATONIC,params);
 check(sink.ons>before,"new world/clock restart immediately schedules new notes");
 for(int t=1;t<300;++t)synthTickMusic(synth,world,r,t,a,b,c,0,SCALE_PENTATONIC,params);
 check(sink.orphan==0&&sink.overlap==0,"note-on/off ownership exact per MIDI channel");
 before=sink.ons;
 synthTickMusic(synth,world,r,999999999,a,b,c,0,SCALE_PENTATONIC,params);
 synthTickMusic(synth,world,r,wrapTick(1000000000),a,b,c,0,SCALE_PENTATONIC,params);
 check(sink.ons>before,"clock wrap does not suppress scheduling");
 check(sink.orphan==0&&sink.overlap==0,"wrap releases prior notes without cross-channel events");
 std::printf("PASS %d note-ons, %d note-offs, zero unmatched/overlapped notes through reset and wrap\n",sink.ons,sink.offs);
}
