#include "../firmware/integrated_car/integrated_endpoint.h"
#include "../firmware/integrated_car/steering_pwm.h"
#include "../firmware/integrated_car/receipt_watchdog.h"
#include <cassert>
#include <cstdio>
struct Rig {
 integrated::Endpoint e{42};accel_bench::Feedback f;uint64_t now=1000000;uint32_t seq=0;
 control_wire::Request request(uint8_t action,float a=0,float s=0,uint32_t token=0) {
  control_wire::Request r{};r.action=action;r.boot=42;r.sequence=++seq;r.session=1;r.epoch=1;r.id=seq;
  r.created=now;r.deadline=now+80000;r.acceleration=a;r.steering=s;r.target=token;return r;
 }
 void tick(float speed=0) { now+=10000;f.speed=f.short_speed=speed;f.source_us=f.short_source_us=f.acceleration_source_us=now;f.acceleration_valid=true;e.motor.last_heartbeat=now;e.tick(now,f,true,.01f); }
 void arm() { for(unsigned i=0;i<230;++i)tick();assert(e.receive(request(1),now,f,true,true)==integrated::Installed);assert(e.receive(request(2),now,f,true,true)==integrated::Applied); }
 void drive(float a,float s,uint32_t token,float speed,unsigned count) { for(unsigned i=0;i<count;++i){assert(e.receive(request(3,a,s,token),now,f,true,true)==integrated::Applied);tick(speed);} }
};
int main(){
 assert(steeringPulse(integration_config::steering_max_rad)==1250);
 assert(steeringPulse(-integration_config::steering_max_rad)==1750);
 assert(steeringPulse(0)==1500);
 {
  Rig r;r.arm();r.drive(.2f,.2f,1,.4f,300);
  assert(r.e.armed() && fabsf(r.e.motor.target-.6f)<.001f && fabsf(r.e.steering-.2f)<.001f);
  assert(r.e.receive(r.request(3,.3f,.2f,1),r.now,r.f,true,true)==integrated::BadValue);
  assert(r.e.receive(r.request(3,.2f,.4f,1),r.now,r.f,true,true)==integrated::BadValue);
  r.now+=80000;r.e.tick(r.now,r.f,true,.01f);assert(!r.e.armed() && r.e.code==integrated::Expired && r.e.motor.pulse==1500);
 }
 {
  Rig r;r.arm();r.drive(.2f,0,1,.4f,100);
  r.drive(-.2f,0,2,.4f,100);r.drive(-.2f,.1f,2,0,250);
  assert(!r.e.motor.reverse_selected && r.e.motor.pulse==1500);
  r.drive(-.2f,.1f,3,0,80);r.drive(-.2f,.1f,3,-.2f,40);
  assert(r.e.motor.reverse_verified && r.e.motor.reverse_selected);
  r.drive(-.2f,0,3,-2.5f,1800);
  assert(fabsf(r.e.motor.target+10.0f/3.6f)<.001f && r.e.motor.acceleration<0);
  r.drive(-.2f,0,3,-10.0f/3.6f,1);assert(r.e.motor.acceleration==0);
 }
 {
  Rig r;r.arm();r.drive(.5f,0,1,6,15000);
  assert(r.e.motor.pulse>1650 && r.e.motor.pulse<=2000);
  assert(fabsf(r.e.motor.target-25.0f/3.6f)<.001f);
  r.drive(.5f,0,1,25.0f/3.6f,1);assert(r.e.motor.acceleration==0);
  r.e.trip();assert(!r.e.armed() && r.e.motor.pulse==1500 && r.e.code==integrated::LinkLost);
  r.e.restored();assert(!r.e.armed());
 }
 {
  Rig r;r.arm();auto q=r.request(3,.2f,0,1);
  q.boot=9;assert(r.e.receive(q,r.now,r.f,true,true)==integrated::BadBoot);
  q=r.request(3,.2f,0,1);q.deadline=r.now;assert(r.e.receive(q,r.now,r.f,true,true)==integrated::BadTime);
  q=r.request(3,.2f,0,1);assert(r.e.receive(q,r.now,r.f,true,true)==integrated::Applied);
  assert(r.e.receive(q,r.now,r.f,true,true)==integrated::Replay);
  r.e.tick(r.now+10000,r.f,false,.01f);assert(!r.e.armed());
 }
 {
  endpoint::ReceiptWatchdog w;w.begin(42,1000000,10000);
  assert(!w.queued(1,1010000,1010000));assert(!w.queued(2,1020000,1020000));assert(!w.queued(3,1030000,1030000));assert(w.queued(4,1040000,1040000));
  assert(w.lost() && !w.ready());control_wire::Receipt ack{42,4,1040000};assert(w.acknowledge(ack,1041000));assert(w.ready());
 }
 puts("PASS integrated commands, intent/refresh separation, steering, full PWM range, speed ceilings, deadlines, boot/replay and receipt interlocks");
}
