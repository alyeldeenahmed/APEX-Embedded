#pragma once
#include <stdint.h>
#include "mt6701_core.h"
namespace mt6701_link {
enum State : uint8_t { Waiting=0,Searching=1,Ready=2,LineStuck=3,NoAck=4,ReadFailed=5,FastReadFailed=6 };
template<class Bus> class Link {
public:
  explicit Link(Bus& b):bus_(b) {}
  State state=Waiting;
  uint8_t address=0;
  bool stop_start=false,connected=false;
  void disconnect() { bus_.end();connected=false;address=0; }
  bool connect(uint32_t fast_hz) {
    connected=false;address=0;state=Searching;
    if(!bus_.recover()) { state=LineStuck;return false; }
    if(!bus_.begin(100000)) { state=ReadFailed;return false; }
    bool saw_ack=false,saw_slow_read=false;
    const uint8_t addresses[]={0x06,0x46};
    for(uint8_t candidate:addresses) {
      // Address-only probes are diagnostics, not a prerequisite for a real
      // pointer-write/register-read transaction on the ESP32 driver.
      if(bus_.probe(candidate)==0)saw_ack=true;
      for(unsigned mode=0;mode<2;++mode) {
        int raw=-1;
        if(!read_at(candidate,bool(mode),raw))continue;
        saw_slow_read=true;
        if(bus_.set_clock(fast_hz) && read_at(candidate,bool(mode),raw)) {
          address=candidate;stop_start=bool(mode);connected=true;state=Ready;return true;
        }
        if(!bus_.set_clock(100000)) { bus_.end();state=FastReadFailed;return false; }
      }
    }
    bus_.end();state=saw_slow_read?FastReadFailed:(saw_ack?ReadFailed:NoAck);return false;
  }
  bool sample(int& raw) {
    if(!connected)return false;
    if(!read_at(address,stop_start,raw)) { state=ReadFailed;return false; }
    state=Ready;return true;
  }
private:
  Bus& bus_;
  bool read_at(uint8_t at,bool mode,int& raw) {
    uint8_t high=0,low=0;
    if(!bus_.read_reg(at,0x03,high,mode) || !bus_.read_reg(at,0x04,low,mode))return false;
    raw=mt6701::decode(high,low);return true;
  }
};
}
