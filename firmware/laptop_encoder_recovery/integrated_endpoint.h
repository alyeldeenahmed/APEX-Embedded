#pragma once
#include "command_protocol.h"
#include "acceleration_control.h"
namespace integrated {
enum Code:uint8_t { Idle,Installed,Accepted,Applied,Simulated,Cancelled,Revoked,
  BadBoot,Replay,BadContext,BadTime,BadValue,NotReady,NotArmed,UnknownTarget,Fault,Expired,LinkLost };
class Endpoint {
  uint32_t boot_,session_=0,epoch_=0,sequence_=0;
  bool seen_=false,installed_=false,armed_=false;
  uint64_t queued_at_=0;
  uint64_t deadline_=0;
public:
  accel_bench::Controller motor;
  Code code=Idle;
  uint32_t response_id=0,held_id=0,intent=0;
  float requested_acceleration=0,requested_steering=0,steering=0;
  uint64_t applied_at=0;
  bool pending_acceleration=false;
  explicit Endpoint(uint32_t boot):boot_(boot) {}
  uint32_t boot() const { return boot_; }
  bool armed() const { return armed_; }
  bool expired(uint64_t) const { return false; }
  void stop(const char* reason="DISARMED") {
    motor.stop(strcmp(motor.fault,"NONE")?"FAULT":reason);
    armed_=false; deadline_=0; pending_acceleration=false; requested_acceleration=0; requested_steering=steering=0;
  }
  void restored() { if(code==LinkLost) code=Idle; }
  Code receive(const control_wire::Request& r,uint64_t now,const accel_bench::Feedback& f,bool ready,bool receipt_ready) {
    response_id=r.id;
    if(r.boot!=boot_) return code=BadBoot;
    if(seen_ && (!uint32_t(r.sequence-sequence_) || uint32_t(r.sequence-sequence_)>=0x80000000u)) return code=Replay;
    sequence_=r.sequence; seen_=true;
    if(r.action<1 || r.action>5 || !r.id || !isfinite(r.steering) || !isfinite(r.acceleration)) return code=BadValue;
    // Manual laptop commands persist. Wire timestamps are logged, not enforced.
    if(r.action!=control_wire::Set && (r.steering!=0 || r.acceleration!=0)) return code=BadValue;
    (void)ready;(void)receipt_ready;
    if(r.action==control_wire::Install) {
      if(!r.session || !r.epoch || (session_ && (r.session<session_ || (r.session==session_ && r.epoch<=epoch_)))) return code=BadContext;
      session_=r.session; epoch_=r.epoch; installed_=true;held_id=0; // Attach without changing existing outputs.
      return code=Installed;
    }
    if(!installed_ || r.session!=session_ || r.epoch!=epoch_) return code=BadContext;
    if(r.action==control_wire::Revoke) { stop(); installed_=false; return code=Revoked; }
    if(r.action==control_wire::Cancel) {
      if(armed_ && held_id && r.target==held_id) { stop(); return code=Revoked; }
      return code=UnknownTarget;
    }

    if(r.action==control_wire::Arm) {
      if(armed_) return code=BadValue;
      motor.last_heartbeat=now;
      motor.manual_arm(now);
      armed_=true; deadline_=r.deadline; held_id=r.id; applied_at=now;
      return code=Applied;
    }
    if(!armed_) return code=NotArmed;
    if(fabsf(r.steering)>integration_config::steering_max_rad || fabsf(r.acceleration)>accel_bench::max_acceleration) return code=BadValue;
    // SET.target is a proposed explicit acceleration-intent token. A periodic
    // refresh or steering-only edit must retain it, so it cannot trigger reverse.
    if(intent && (!r.target || uint32_t(r.target-intent)>=0x80000000u)) return code=BadValue;
    const bool new_intent=r.target && r.target!=intent;
    if(r.target && r.target==intent && r.acceleration!=requested_acceleration) return code=BadValue;
    const bool changed=r.acceleration!=requested_acceleration;
    bool accepted=true;
    if(new_intent) {
      pending_acceleration=false;
      if(!accel_bench::Controller::fresh(f,now) || !f.acceleration_valid) {
        pending_acceleration=true;queued_at_=now;accepted=true;
      } else accepted=motor.request_direct(r.acceleration,f,now);
      if(!accepted && !strcmp(motor.rejection,"WAIT_TWO_SECONDS_AT_NEUTRAL")) {
        pending_acceleration=true;queued_at_=now;accepted=true;
      }
    }
    else if(changed) {
      // Legacy target=0 can decelerate or drive forward, but cannot select reverse.
      if(!motor.reverse_selected && r.acceleration<0 && fabsf(f.speed)<accel_bench::stationary_speed) accepted=false;
      else accepted=motor.request_direct(r.acceleration,f,now);
    }
    if(!accepted) return code=BadValue;
    requested_acceleration=r.acceleration; requested_steering=r.steering;
    if(new_intent) intent=r.target;
    deadline_=r.deadline; held_id=r.id; applied_at=now;
    return code=Applied;
  }
  void tick(uint64_t now,const accel_bench::Feedback& f,bool healthy,float dt) {
    (void)healthy;
    if(armed_ && pending_acceleration) {

      if(accel_bench::Controller::fresh(f,now) && f.acceleration_valid && motor.ready_to_change_direction(now)) {
        pending_acceleration=false;
        if(!motor.request_direct(requested_acceleration,f,now)) { pending_acceleration=true;code=BadValue;return; }
      }
    }
    motor.tick(f,now);

    if(armed_) steering+=accel_bench::limit(requested_steering-steering,
      -integration_config::steering_rate_rad_s*dt,integration_config::steering_rate_rad_s*dt);
  }
  void status(uint8_t* p,uint64_t now,uint32_t errors,uint32_t drops,bool physical,bool lost,uint8_t unacked) const {
    memset(p,0,64);p[0]=0xa5;p[1]=0x5a;p[2]=0x11;p[3]=1;p[4]=code;
    p[5]=(installed_?1:0)|(armed_?2:0)|(physical?4:0)|(armed_?8:0)|(lost?16:0);p[6]=unacked;
    telemetry::u32(p+8,boot_);telemetry::u32(p+12,sequence_);telemetry::u32(p+16,session_);telemetry::u32(p+20,epoch_);
    telemetry::u32(p+24,response_id);telemetry::u32(p+28,held_id);
    telemetry::u64(p+32,now);telemetry::u64(p+40,applied_at);
    telemetry::f32(p+48,steering);telemetry::f32(p+52,armed_?(motor.pulse-1500)/500:0);
    telemetry::u16(p+56,errors>65535?65535:errors);telemetry::u32(p+58,drops);telemetry::u16(p+62,telemetry::crc(p+2,60));
  }
};
}
