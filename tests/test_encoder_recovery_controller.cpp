#include "../firmware/laptop_encoder_recovery/integrated_endpoint.h"
#include <cassert>
#include <cstdio>
struct Rig {
 integrated::Endpoint e{42};accel_bench::Feedback f;uint64_t now=1000000;uint32_t seq=0;
 control_wire::Request request(uint8_t action,float a=0,float s=0,uint32_t intent=0) {
  control_wire::Request r{};r.action=action;r.boot=42;r.sequence=++seq;r.session=1;r.epoch=1;r.id=seq;r.created=0;r.deadline=1;r.acceleration=a;r.steering=s;r.target=intent;return r;
 }
 void tick(float speed=0,bool fresh=true){now+=10000;if(fresh){f.speed=f.short_speed=speed;f.source_us=f.short_source_us=f.acceleration_source_us=now;f.acceleration_valid=true;}e.tick(now,f,false,.01f);}
 void arm(){for(unsigned i=0;i<250;++i)tick();assert(e.receive(request(1),now,f,false,false)==integrated::Installed);assert(e.receive(request(2),now,f,false,false)==integrated::Applied);}
 void set(float a,float s=0,uint32_t intent=1){assert(e.receive(request(3,a,s,intent),now,f,false,false)==integrated::Applied);}
};
int main(){
 {
  Rig r;r.arm();r.set(.2f,.1f);
  // No ACK, heartbeat, valid command deadline, or command refresh for five minutes.
  for(unsigned i=0;i<30000;++i)r.tick(.4f);
  assert(r.e.armed() && r.e.motor.armed && r.e.motor.pulse>1500 && !r.e.expired(r.now));
  assert(fabsf(r.e.steering-.1f)<.001f);
  const float pulse=r.e.motor.pulse;
  for(unsigned i=0;i<300;++i)r.tick(0,false);
  assert(r.e.armed() && r.e.motor.pulse==pulse && !strcmp(r.e.motor.fault,"ENCODER_STALE"));
  r.tick(.4f);r.f.acceleration_valid=false;r.now+=10000;r.f.source_us=r.f.short_source_us=r.now;r.e.tick(r.now,r.f,false,.01f);
  assert(r.e.armed() && r.e.motor.pulse==pulse && !strcmp(r.e.motor.fault,"ACCELERATION_FEEDBACK_STALE"));
  auto attach=r.request(1);attach.session=2;
  assert(r.e.receive(attach,r.now,r.f,false,false)==integrated::Installed);
  assert(r.e.armed() && r.e.motor.pulse==pulse); // Reconnect never neutralizes.
  auto stop=r.request(5);stop.session=2;
  assert(r.e.receive(stop,r.now,r.f,false,false)==integrated::Revoked);
  assert(!r.e.armed() && r.e.motor.pulse==1500);
 }
 {
  Rig r;r.arm();r.set(.2f);for(unsigned i=0;i<400;++i)r.tick(.4f);
  const float pulse=r.e.motor.pulse;r.tick(-.4f);
  assert(r.e.armed() && r.e.motor.pulse==pulse && !strcmp(r.e.motor.fault,"WRONG_DIRECTION"));
  r.tick(9);assert(r.e.armed()); // No overspeed disarm; normal target control remains.
 }
 {
  Rig r;r.arm();r.set(-.2f);
  for(unsigned i=0;i<1000;++i)r.tick(0);
  assert(r.e.armed() && r.e.motor.manual_hold && r.e.motor.pulse==1400);
  assert(!strcmp(r.e.motor.fault,"REVERSE_ENTRY_NO_RESPONSE"));
 }
 {
  Rig r;r.arm();r.set(.2f);for(unsigned i=0;i<500;++i)r.tick(.4f);
  r.set(-.2f,0,2);
  for(unsigned i=0;i<1500;++i)r.tick(.4f);
  assert(r.e.armed()); // No brake-response timeout.
 }
 {
  Rig r;r.arm();r.set(.2f);for(unsigned i=0;i<500;++i)r.tick(0);
  const float before=r.e.motor.pulse;
  for(unsigned i=0;i<500;++i)r.tick(0);
  assert(r.e.armed() && !r.e.motor.manual_hold && r.e.motor.pulse>before);
 }
 {
  Rig r;r.arm();r.tick(6.7f);r.e.motor.pulse=1702;
  r.set(.2f);r.tick(6.7f);const float before=r.e.motor.pulse;
  r.set(-.1f,0,2);
  assert(fabsf(r.e.motor.pulse-before)<.001f);
  for(unsigned i=0;i<10;++i)r.tick(6.7f);
  assert(fabsf(r.e.motor.pulse-before)<2); // No 50 us reset on gentle braking.
  r.set(0,0,3);const float held=r.e.motor.pulse;r.tick(6.7f);
  assert(fabsf(r.e.motor.pulse-held)<1);
 }
 {
  Rig r;r.arm();r.set(.2f);
  for(unsigned i=0;i<100;++i)r.tick(0);
  assert(r.e.motor.target==0 && r.e.motor.pulse<=1564.1f && r.e.armed());
  r.tick(.05f);const float pickup=r.e.motor.pulse;r.tick(.05f);
  assert(!strcmp(r.e.motor.state,"STARTUP_HANDOFF") && r.e.motor.target==.05f);
  assert(fabsf(r.e.motor.pulse-pickup)<.001f);
 }
 {
  Rig r;r.arm();r.tick(.4f);r.set(.2f);const float start=r.e.motor.target;
  for(unsigned i=0;i<100;++i) {
    r.now+=10000;r.f.speed=.4f;r.f.short_speed=-.5f;
    r.f.source_us=r.f.short_source_us=r.f.acceleration_source_us=r.now;
    r.e.tick(r.now,r.f,false,.01f);
  }
  assert(fabsf(r.e.motor.target-start-.2f)<.001f);
  assert(!strcmp(r.e.motor.fault,"SHORT_DIRECTION_NOISE") && r.e.armed());
 }
 {
  Rig r;r.arm();r.set(-.2f);
  for(unsigned i=0;i<80;++i)r.tick(0);
  for(unsigned i=0;i<30;++i)r.tick(-.2f);
  assert(r.e.motor.reverse_selected && r.e.motor.reverse_verified);
  r.tick(-2.4f);r.e.motor.pulse=1350;
  r.set(.2f,0,2);const float before=r.e.motor.pulse;
  for(unsigned i=0;i<10;++i)r.tick(-2.4f);
  assert(fabsf(r.e.motor.pulse-before)<3); // Reverse slowdown also preserves output.
 }
 puts("PASS manual-only profile: five-minute no-refresh run, missing feedback holds PWM, no ACK/deadline/sensor disarm, reconnect preserves output, explicit revoke stops");
}
