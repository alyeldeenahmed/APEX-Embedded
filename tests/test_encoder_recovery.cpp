#include <cassert>
#include <vector>
#include "firmware/laptop_encoder_recovery/mt6701_link.h"
struct Bus {
  uint8_t responding=0x06;
  bool idle=true,starts=true,fast_ok=true,require_stop=false,reads_ok=true,probe_nack=false;
  unsigned begins=0,probes=0,high_reads=0,low_reads=0;
  uint32_t hz=0;
  bool recover(){return idle;}
  bool begin(uint32_t value){++begins;hz=value;return starts;}
  void end(){hz=0;}
  bool set_clock(uint32_t value){hz=value;return true;}
  uint8_t probe(uint8_t at){++probes;return !probe_nack&&at==responding?0:2;}
  bool read_reg(uint8_t at,uint8_t reg,uint8_t& value,bool stop){
    assert(reg==3 || reg==4);
    if(!reads_ok || at!=responding || (hz==400000 && !fast_ok) || (require_stop && !stop))return false;
    if(reg==3){++high_reads;value=0xab;}
    else{++low_reads;assert(high_reads>=low_reads);value=0xcc;}
    return true;
  }
};
int main(){
  {Bus b;mt6701_link::Link<Bus> link(b);assert(link.connect(400000));
   assert(link.address==6 && link.state==mt6701_link::Ready && !link.stop_start);
   assert(b.hz==400000 && b.high_reads==2 && b.low_reads==2);
   int raw=-1;assert(link.sample(raw)&&raw==10995);
   b.reads_ok=false;raw=-1;assert(!link.sample(raw)&&raw==-1&&link.state==mt6701_link::ReadFailed);
   link.disconnect();assert(!link.connected&&link.address==0);}
  {Bus b;b.responding=0x46;mt6701_link::Link<Bus> link(b);assert(link.connect(400000)&&link.address==0x46&&b.probes==2);}
  {Bus b;b.probe_nack=true;mt6701_link::Link<Bus> link(b);assert(link.connect(400000));
   int raw=-1;assert(link.sample(raw)&&raw==10995&&link.address==6);}
  {Bus b;b.require_stop=true;mt6701_link::Link<Bus> link(b);assert(link.connect(400000)&&link.stop_start);}
  {Bus b;b.responding=0;mt6701_link::Link<Bus> link(b);assert(!link.connect(400000));
   assert(link.state==mt6701_link::NoAck&&!link.connected&&link.address==0);
   int raw=-1;assert(!link.sample(raw)&&raw==-1);}
  {Bus b;b.idle=false;mt6701_link::Link<Bus> link(b);assert(!link.connect(400000)&&link.state==mt6701_link::LineStuck&&b.begins==0);}
  {Bus b;b.fast_ok=false;mt6701_link::Link<Bus> link(b);assert(!link.connect(400000));
   assert(link.state==mt6701_link::FastReadFailed&&!link.connected&&link.address==0);}
  {Bus b;b.reads_ok=false;mt6701_link::Link<Bus> link(b);assert(!link.connect(400000)&&link.state==mt6701_link::ReadFailed);}
  {Bus b;b.starts=false;mt6701_link::Link<Bus> link(b);assert(!link.connect(400000)&&link.state==mt6701_link::ReadFailed);}
}
