#include "TerrariumMidiDelivery.hpp"
#include <cstdio>
#include <cstdlib>
#include <array>
static void check(bool ok,const char* what){if(!ok){std::fprintf(stderr,"FAIL MIDI delivery: %s\n",what);std::exit(1);}}
int main(){
 TerrariumMidiDelivery delivery;
 int capacity=10,calls=0,accepted=0;bool held[16][128]{};
 auto send=[&](uint32_t frame,uint8_t status,uint8_t note,uint8_t velocity){
   ++calls;check(frame<512,"frame");if(!capacity)return false;--capacity;++accepted;
   if((status&0xf0)==0x90&&velocity)held[status&15][note]=true;
   if((status&0xf0)==0x80||((status&0xf0)==0x90&&!velocity))held[status&15][note]=false;
   return true;
 };
 delivery.beginBlock(512,send);
 delivery.submit(1,0x90,60,90,send);delivery.submit(1,0x91,67,90,send);
 capacity=0;delivery.submit(12,0x80,60,0,send);const int blockedCalls=calls;
 delivery.submit(12,0x81,67,0,send);delivery.submit(12,0x90,61,90,send);
 check(calls==blockedCalls&&held[0][60]&&held[1][67]&&!held[0][61],"one refusal; held notes known, stale on dropped");
 delivery.beginBlock(0,send);check(calls==blockedCalls,"zero-frame block never writes");
 delivery.beginBlock(512,send);check(calls==blockedCalls+1,"zero-capacity retry once");
 capacity=1;delivery.beginBlock(512,send);check(!held[0][60]&&held[1][67],"partial acceptance drains exactly first held note");
 const int partialCalls=calls;delivery.submit(1,0x90,62,90,send);check(calls==partialCalls,"no music during partial release");
 capacity=2;delivery.beginBlock(512,send);check(!held[1][67],"second held note drains");
 delivery.submit(1,0x92,72,80,send);check(held[2][72]&&accepted==5,"new musical output resumes");
 std::puts("PASS fixed-size MIDI delivery: refused note-off, repeated full blocks, zero frames, partial releases, resumed notes");
}
