#pragma once
#include <array>
#include <bitset>
#include <cstdint>

// DPF's writeMidiEvent(false) means no further writes are legal in this
// process block. Drop stale musical events, then release only notes actually
// accepted by the host before resuming. Fixed-size ledger; no allocation or
// retry loop on the audio callback. Not a general hard-RT guarantee.
class TerrariumMidiDelivery {
public:
  template<class Send>
  void beginBlock(std::uint32_t frames, Send&& send) {
    blocked_=frames==0;
    if(blocked_||!recover_)return;
    for(std::uint32_t ch=0;ch<16;++ch) {
      if(held_[ch].none())continue;
      for(std::uint32_t note=0;note<128;++note) {
        if(!held_[ch].test(note))continue;
        if(!send(0,std::uint8_t(0x80|ch),std::uint8_t(note),std::uint8_t(0))) {
          blocked_=true;
          return; // retain unsent releases for next run
        }
        held_[ch].reset(note);
      }
    }
    recover_=false;
  }

  template<class Send>
  void submit(std::uint32_t frame,std::uint8_t status,std::uint8_t d1,
              std::uint8_t d2,Send&& send) {
    if(blocked_)return;
    if(!send(frame,status,d1,d2)) {
      blocked_=recover_=true;
      return;
    }
    const auto channel=status&15;
    const auto type=status&0xf0;
    if(type==0x90&&d2)held_[channel].set(d1&127);
    else if(type==0x80||type==0x90)held_[channel].reset(d1&127);
  }
private:
  std::array<std::bitset<128>,16> held_{};
  bool blocked_=false,recover_=false;
};
