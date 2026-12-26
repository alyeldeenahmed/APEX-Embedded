#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "integration_config.h"
namespace accel_bench {
inline float limit(float x,float low,float high) { return fminf(high,fmaxf(low,x)); }
struct Feedback {
  float speed=0, short_speed=0;
  uint64_t source_us=0, short_source_us=0;
  float measured_acceleration=0;
  uint64_t acceleration_source_us=0;
  bool acceleration_valid=false;
};

// Bench choices. Physical acceleration tracking and brake pulses need measurement.
constexpr float stationary_speed=.02f, stationary_short=.04f;
constexpr uint64_t stationary_wait_us=2000000, host_timeout_us=500000;
constexpr float max_acceleration=.5f, forward_limit=25.0f/3.6f, reverse_limit=10.0f/3.6f;
constexpr float reverse_overspeed=12.0f/3.6f, forward_overspeed=27.0f/3.6f, brake_probe_limit=1.5f;
constexpr float neutral_us=1500, forward_max_us=integration_config::esc_forward_endpoint_us, reverse_min_us=1400, reverse_run_min_us=integration_config::esc_reverse_endpoint_us;
constexpr float brake_us=1430; // Candidate, enabled only by a supervised probe and confirmation.

class Controller {
public:
  bool manual_hold=false;
  bool armed=false, brake_verified=false, reverse_verified=false, reverse_selected=false;
  bool brake_probe_done=false, reverse_probe_done=false;
  bool speed_limited=false;
  bool output_saturated=false;
  const char* rejection="NONE";
  float reverse_trial_us=1430, reverse_start_us=0;
  float acceleration_trim_us=0, acceleration_error=0;
  bool acceleration_feedback_active=false;
  float acceleration=0, target=0, pulse=neutral_us;
  const char* state="DISARMED";
  const char* fault="NONE";
  uint64_t last_heartbeat=0;

  static bool fresh(const Feedback& f,uint64_t now) {
    return isfinite(f.speed) && isfinite(f.short_speed) && f.source_us && f.short_source_us &&
      f.source_us<=now && now-f.source_us<=250000 &&
      f.short_source_us<=now && now-f.short_source_us<25000;
  }
  void observe(const Feedback& f,uint64_t now) {
    if(fresh(f,now) && fabsf(f.speed)<stationary_speed && fabsf(f.short_speed)<stationary_short) {
      if(!rest_since_) rest_since_=now;
    } else rest_since_=0;
    if(pulse==neutral_us) { if(!neutral_since_) neutral_since_=now; }
    else neutral_since_=0;
  }
  bool stationary(uint64_t now) const {
    return rest_since_ && now>=rest_since_ && now-rest_since_>=stationary_wait_us;
  }
  bool ready_to_change_direction(uint64_t now) const {
    return stationary(now) && neutral_since_ && now>=neutral_since_ &&
      now-neutral_since_>=stationary_wait_us && pulse==neutral_us && fabsf(target)<.001f;
  }
  void stop(const char* reason="DISARMED") {
    manual_hold=false;launching_=false;launch_motion_source_=0;
    armed=false; target=acceleration=integral_=0; pulse=neutral_us;
    phase_=Phase::Normal; brake_active_=false; drive_seen_=false;
    probe_reverse_=false; no_motion_since_=0; reverse_entered_=false;
    direct_reverse_follow_=false; direct_brake_allowed_=false;
    speed_limited=output_saturated=false;
    acceleration_trim_us=0; acceleration_feedback_active=false; acceleration_error=0;
    closed_acceleration_=false; closed_braking_=false; last_acceleration_source_=0; brake_neutral_since_=0;
    state=reason;
  }
  void manual_arm(uint64_t now) {
    stop();fault="NONE";armed=true;reverse_selected=false;brake_spent_=false;
    last_tick_=now;state="READY";
  }
  bool request(float a,const Feedback& f,uint64_t now) {
    rejection="NONE";
    if(!armed) { rejection="ARM_REQUIRED"; return false; }
    if(!fresh(f,now)) { rejection="ENCODER_STALE"; return false; }
    if(!isfinite(a) || fabsf(a)>max_acceleration) { rejection="ACCELERATION_LIMIT_0.5"; return false; }
    if(phase_!=Phase::Normal || probe_reverse_) { rejection="PROBE_IN_PROGRESS"; return false; }
    // A newly entered opposite acceleration at measured rest is an explicit
    // direction request. A held deceleration command never changes direction.
    if(stopped(f) && ((!reverse_selected && a<0) || (reverse_selected && a>0))) {
      if(launching_) {
        launching_=false;pulse=neutral_us;target=acceleration=integral_=acceleration_trim_us=0;
      }
      if(!ready_to_change_direction(now)) { rejection="WAIT_TWO_SECONDS_AT_NEUTRAL"; return false; }
      if(!reverse_selected && !reverse_verified) { rejection="REVERSE_TEST_AND_REVERSE_OK_REQUIRED"; return false; }
      reverse_selected=!reverse_selected; reverse_entered_=false;
      drive_seen_=false; brake_spent_=false;
    }
    target=fabsf(f.speed)<stationary_speed ? 0 : f.speed;
    if((reverse_selected && target>0) || (!reverse_selected && target<0)) target=0;
    target=limit(target,reverse_selected?-reverse_limit:0,reverse_selected?0:forward_limit);
    // Preserve output correction across acceleration/reference changes.
    acceleration=a; speed_limited=false;
    if(brake_active_ && a>=0) { brake_active_=false; brake_spent_=true; pulse=neutral_us; integral_=0; }
    launching_=!reverse_selected && a>0 && stopped(f) && pulse<=1560;
    launch_motion_source_=0;
    if(!launching_ && !closed_braking_ && !brake_active_ &&
       ((!reverse_selected && pulse>=neutral_us) || (reverse_selected && pulse<=neutral_us))) seed_drive_output(f);
    return true;
  }
  bool direction(bool reverse,const Feedback& f,uint64_t now) {
    if(!armed || !fresh(f,now) || !stopped(f) || !ready_to_change_direction(now) || (reverse && !reverse_verified))
      return false;
    reverse_selected=reverse; reverse_entered_=false; brake_spent_=false;
    acceleration=target=integral_=0; drive_seen_=false;
    state=reverse?"REVERSE_SELECTED":"FORWARD_SELECTED"; return true;
  }
  bool request_direct(float a,const Feedback& f,uint64_t now) {
    manual_hold=false;fault="NONE";
    // Each A command is explicit operator intent. First reverse entry is a
    // bounded test at proven standstill; correct signed motion is checked.
    if(armed && fresh(f,now) && isfinite(a) && a<0 && reverse_selected && stopped(f) &&
       !reverse_entered_ && !ready_to_change_direction(now)) {
      rejection="WAIT_TWO_SECONDS_AT_NEUTRAL"; return false;
    }
    if(armed && fresh(f,now) && isfinite(a) && fabsf(a)<=max_acceleration &&
       !reverse_selected && a<0 && stopped(f) && ready_to_change_direction(now) &&
       !reverse_verified && phase_==Phase::Normal && !probe_reverse_) {
      if(!test_reverse(f,now)) return false;
      direct_reverse_follow_=true; follow_acceleration_=a; closed_acceleration_=true;
      return true;
    }
    const bool accepted=request(a,f,now);
    if(accepted) { closed_acceleration_=true; }
    if(accepted) direct_brake_allowed_=a<0 && !reverse_selected;
    return accepted;
  }
  bool test_reverse(const Feedback& f,uint64_t now) {
    if(!armed || !fresh(f,now) || !stopped(f) || !ready_to_change_direction(now)) return false;
    reverse_selected=true; reverse_probe_done=false; reverse_seen_=false;
    probe_reverse_=true; phase_=Phase::ReverseFirst; phase_start_=now; reverse_trial_us=brake_us;
    target=acceleration=0; pulse=brake_us; state="REVERSE_PROBE_ENTRY"; return true;
  }
  void tick(const Feedback& f,uint64_t now) {
    observe(f,now);
    output_saturated=false;
    if(!armed) { pulse=neutral_us; return; }

    if(!fresh(f,now)) { last_tick_=now;fault="ENCODER_STALE";state="FEEDBACK_UNAVAILABLE_HOLD";return; }
    if(manual_hold) { last_tick_=now;return; }
    fault="NONE";
    if(now<last_tick_ || now-last_tick_>100000) { last_tick_=now;fault="CONTROL_TIMING";state="CONTROL_GAP_HOLD";return; }
    const float dt=float(now-last_tick_)*1e-6f; last_tick_=now;
    // Averaged direction is distinct from cyclic/noisy 2 ms angle observations.
    if((!reverse_selected && f.speed<-.05f) || (reverse_selected && f.speed>.05f)) {
      fault="WRONG_DIRECTION";state="WRONG_DIRECTION_HOLD";return;
    }
    if((!reverse_selected && f.short_speed<-.15f) || (reverse_selected && f.short_speed>.15f))
      fault="SHORT_DIRECTION_NOISE"; // Do not pause reference integration.
    // Manual profile: overspeed is handled by the normal target cap, not disarming.

    if(phase_==Phase::ReverseFirst) {
      pulse=probe_reverse_?reverse_trial_us:reverse_start_us;
      if(pulse<=0) pulse=brake_us;
      state="REVERSE_ENTRY_FIRST";
      if(now-phase_start_>=200000) { phase_=Phase::ReverseNeutral; phase_start_=now; pulse=neutral_us; }
      return;
    }
    if(phase_==Phase::ReverseNeutral) {
      pulse=neutral_us; state="REVERSE_ENTRY_NEUTRAL";
      if(now-phase_start_>=500000) { phase_=Phase::Normal; reverse_entered_=true; phase_start_=now; }
      return;
    }
    if(probe_reverse_) {
      if(f.speed<-.04f) reverse_seen_=true;
      if(reverse_seen_ && now-phase_start_>=200000) {
        reverse_start_us=reverse_trial_us;
        reverse_probe_done=reverse_seen_;
        if(direct_reverse_follow_) {
          direct_reverse_follow_=false; probe_reverse_=false;
          if(!reverse_seen_) { fault="REVERSE_ENTRY_NO_RESPONSE";state="REVERSE_ENTRY_NO_RESPONSE_HOLD";manual_hold=true;return; }
          reverse_verified=true; reverse_entered_=true;
          target=limit(f.speed,-reverse_limit,0); acceleration=follow_acceleration_;
          seed_drive_output(f);
          state="REVERSE_SPEED_CONTROL";
        } else { probe_reverse_=false;manual_hold=true;state="REVERSE_ENTRY_NO_RESPONSE_HOLD"; }
      } else if(now-phase_start_>=1000000) {
        if(reverse_trial_us-10>=reverse_min_us) {
          reverse_trial_us-=10; reverse_seen_=false;
          phase_=Phase::ReverseFirst; phase_start_=now; pulse=neutral_us;
          state="REVERSE_SEARCH_NEXT";
        } else { fault="REVERSE_ENTRY_NO_RESPONSE";state="REVERSE_ENTRY_NO_RESPONSE_HOLD";manual_hold=true; }
      } else { pulse=reverse_trial_us; state="REVERSE_PROBE"; }
      return;
    }

    const bool accelerationFresh=f.acceleration_valid && isfinite(f.measured_acceleration) &&
      f.acceleration_source_us && now>=f.acceleration_source_us && now-f.acceleration_source_us<=250000;
    acceleration_feedback_active=closed_acceleration_ && accelerationFresh;
    if(closed_acceleration_ && acceleration!=0 && !accelerationFresh) {
      fault="ACCELERATION_FEEDBACK_STALE";state="ACCELERATION_UNAVAILABLE_HOLD";return;
    }
    if(launching_) {
      // Pause the velocity ramp while taking up the ESC/motor deadband.
      target=0;integral_=0;acceleration_trim_us=0;
      if(f.speed>.04f) {
        if(!launch_motion_source_) launch_motion_source_=f.source_us;
        if(f.source_us>launch_motion_source_) {
          launching_=false;target=f.speed;seed_drive_output(f);
          state="STARTUP_HANDOFF";return;
        }
      } else launch_motion_source_=0;
      const float rate=pulse<1560 ? 200.0f : limit(fabsf(acceleration)*20,2,10);
      const float ceiling=pulse<1560 ? 1560 : forward_max_us;
      pulse+=limit(ceiling-pulse,0,rate*dt);
      if(!no_motion_since_)no_motion_since_=now;
      if(now-no_motion_since_>=1500000)fault="DRIVE_WITHOUT_MOTION";
      state="STARTUP_TAKEUP";return;
    }
    target=limit(target+acceleration*dt,reverse_selected?-reverse_limit:0,reverse_selected?0:forward_limit);
    // A command persists while the link and encoder are healthy. Stop increasing
    // the target at its speed ceiling and switch to holding that ceiling.
    speed_limited=reverse_selected?target<=-reverse_limit:target>=forward_limit;
    if(!reverse_selected && acceleration>0 && f.speed>=forward_limit) {
      target=forward_limit; acceleration=0; speed_limited=true;
    }
    if(reverse_selected && acceleration<0 && f.speed<=-reverse_limit) {
      target=-reverse_limit; acceleration=0; speed_limited=true;
    }
    const bool decelerating=reverse_selected?acceleration>0:acceleration<0;
    if(closed_acceleration_ && decelerating) {
      if(stopped(f) || (fabsf(f.speed)<.08f && fabsf(f.short_speed)<.08f)) {
        pulse=neutral_us; target=0; integral_=0; closed_braking_=false;
        brake_spent_=true; state="STOPPED_DECELERATION_HELD";
        if(reverse_selected) reverse_entered_=false;
        return;
      }
      // Follow the decreasing speed target under drive first. A gentle
      // deceleration can require positive motor torque, especially unloaded.
      if(reverse_selected) {
        if(fabsf(target)<stationary_speed) {
          pulse=neutral_us; integral_=0;
          output_saturated=f.measured_acceleration<acceleration-.1f;
          state="REVERSE_DECELERATION_COAST"; return;
        }
      } else if(closed_braking_ || (pulse<=1560 && f.speed>target+.08f)) {
      acceleration_trim_us=0;
      if(!closed_braking_) {
        pulse=fmaxf(neutral_us,pulse-100*dt);
        if(pulse>neutral_us) { state="DECELERATION_REMOVE_DRIVE"; return; }
        if(!brake_neutral_since_) brake_neutral_since_=now;
        if(now-brake_neutral_since_<400000) { state="BRAKE_NEUTRAL_TRANSITION"; return; }
        // One continuous below-neutral interval per stop. Never re-trigger
        // F/B/R reverse entry by alternating neutral and brake while rolling.
        if(brake_spent_) { state="COAST_BRAKE_INTERVAL_SPENT"; output_saturated=true; return; }
        if(!drive_seen_) { state="COAST_NO_FORWARD_DRIVE_HISTORY"; return; }
        // Do not apply brake while measured coasting already meets or
        // exceeds the requested deceleration. Start at the neutral edge.
        if(f.measured_acceleration<=acceleration+.03f) {
          state="COAST_DECELERATION_SUFFICIENT"; return;
        }
        closed_braking_=true; brake_spent_=true; brake_start_=now; pulse=1490;
      }
      // No automatic brake timeout in the explicit manual test profile.
      acceleration_error=acceleration-f.measured_acceleration;
      // Brake strength is adjusted by feedback; no excess-deceleration disarm.
      if(f.acceleration_source_us!=last_acceleration_source_) {
        const float sampleDt=last_acceleration_source_ && f.acceleration_source_us>last_acceleration_source_ ?
          limit(float(f.acceleration_source_us-last_acceleration_source_)*1e-6f,0,.15f):.1f;
        last_acceleration_source_=f.acceleration_source_us;
        const float change=acceleration_error<-.05f && f.measured_acceleration>-.03f ? -fminf(1,10*sampleDt) : limit(12*acceleration_error*sampleDt,-1,1);
        const float requested=pulse+change;
        pulse=limit(requested,integration_config::esc_reverse_endpoint_us,1490);
        output_saturated=(requested<integration_config::esc_reverse_endpoint_us && acceleration_error<0) || (requested>1490 && acceleration_error>0);
      } else output_saturated=(pulse<=integration_config::esc_reverse_endpoint_us && acceleration_error<-.1f) || (pulse>=1490 && acceleration_error>.1f);
      state="ACCELERATION_BRAKE_FEEDBACK"; return;
      }
    }
    if(closed_acceleration_ && decelerating && !closed_braking_) brake_neutral_since_=0;
    if(!decelerating) { closed_braking_=false; brake_neutral_since_=0; }
    if(brake_active_) {
      const uint64_t brakeLimit=brake_verified?2000000:200000;
      if(stopped(f) || f.speed<=target+.03f || now-brake_start_>=brakeLimit) {
        pulse=neutral_us; brake_active_=false; brake_spent_=true; integral_=0;
        if(stopped(f)) target=0;
        state="STOPPING";
      } else { pulse=brake_us; state=brake_verified?"BRAKING":"BRAKE_CANDIDATE"; }
      return;
    }
    if(decelerating && !reverse_selected && !closed_acceleration_) {
      const bool canBrake=brake_verified || (direct_brake_allowed_ && f.speed<=brake_probe_limit);
      if(target<stationary_speed ||
         (canBrake && drive_seen_ && !brake_spent_ && f.speed>target+.08f)) {
        if(canBrake && drive_seen_ && !brake_spent_ && f.speed>.08f) {
          brake_active_=true; brake_start_=now; pulse=brake_us; integral_=0;
          state=brake_verified?"BRAKING":"BRAKE_CANDIDATE";
        } else { pulse=neutral_us; integral_=0; state=brake_verified?"STOPPING":"COAST_BRAKE_UNVERIFIED"; }
        if(stopped(f)) target=0;
        return;
      }
    }
    if(decelerating && reverse_selected && !closed_acceleration_) {
      if(fabsf(target)<stationary_speed) {
        pulse=neutral_us; integral_=0; state="REVERSE_COAST_TO_STOP";
        if(stopped(f)) { target=0; reverse_entered_=false; }
        return;
      }
    }
    if(fabsf(target)<stationary_speed && !(closed_acceleration_ && decelerating)) { pulse=neutral_us; integral_=0; state="STATIONARY_TARGET"; return; }
    if(reverse_selected && !reverse_entered_) {
      // The direction command proved a neutral dwell. The first reverse drive
      // is still allowed only while fresh measurements confirm standstill.
      if(!reverse_verified || !stationary(now)) { fault="REVERSE_INTERLOCK";state="REVERSE_ENTRY_NO_RESPONSE_HOLD";manual_hold=true;return; }
      phase_=Phase::ReverseFirst; phase_start_=now; pulse=reverse_start_us>0?reverse_start_us:brake_us;
      probe_reverse_=false; state="REVERSE_ENTRY_FIRST"; return;
    }
    const float goal=fabsf(target), measured=reverse_selected?-f.speed:f.speed;
    const float error=goal-measured;
    const float ff=drive_feedforward(goal);
    const float tentative=limit(integral_+3.0f*error*dt,-500,500);
    const float reverse_floor=reverse_start_us>0?fmaxf(reverse_run_min_us,reverse_start_us-1000):brake_us;
    const float max_offset=reverse_selected?neutral_us-reverse_floor:forward_max_us-neutral_us;
    if(acceleration_feedback_active && f.acceleration_source_us!=last_acceleration_source_) {
      const float sampleDt=last_acceleration_source_ && f.acceleration_source_us>last_acceleration_source_ ?
        limit(float(f.acceleration_source_us-last_acceleration_source_)*1e-6f,0,.15f):.1f;
      last_acceleration_source_=f.acceleration_source_us;
      acceleration_error=(reverse_selected?-1:1)*(acceleration-f.measured_acceleration);
      const float change=limit(6*acceleration_error*sampleDt,-1,1);
      // Freeze outward integration at the PWM boundary. Speed hold retains
      // the learned load correction after A 0 or a speed ceiling.
      if(!((pulse>=forward_max_us && !reverse_selected && change>0) ||
           (reverse_selected && pulse<=reverse_floor && change>0)))
        acceleration_trim_us=limit(acceleration_trim_us+change,-100,100);
    }
    const float raw=ff-neutral_us+12.0f*error+tentative+acceleration_trim_us;
    if((raw>0 && raw<max_offset) || (raw>=max_offset && error<0) || (raw<=0 && error>0))
      integral_=tentative;
    const float offset=limit(ff-neutral_us+12.0f*error+integral_+acceleration_trim_us,0,max_offset);
    float desired=neutral_us+(reverse_selected?-offset:offset);
    // During a stop, throttle can only move toward neutral. Returning to drive
    // after a coast/brake interval caused the repeated surges in the first log.
    if(decelerating && !closed_acceleration_) desired=reverse_selected?fmaxf(desired,pulse):fminf(desired,pulse);
    output_saturated=raw>=max_offset && error>.05f;
    pulse+=limit(desired-pulse,-200.0f*dt,200.0f*dt);
    state=reverse_selected?(decelerating?"DECELERATING_REVERSE":"REVERSE_SPEED_CONTROL"):
                           (decelerating?"DECELERATING_FORWARD":"FORWARD_SPEED_CONTROL");
    if(!reverse_selected && pulse>=1565 && f.speed>.1f) {
      drive_seen_=true;
      if(acceleration>0) brake_spent_=false;
    }
    if(((!reverse_selected && pulse>=1570) || (reverse_selected && reverse_start_us>0 && pulse<=reverse_start_us)) && fabsf(f.speed)<stationary_speed) {
      if(!no_motion_since_) no_motion_since_=now;
      if(now-no_motion_since_>=1500000) { fault="DRIVE_WITHOUT_MOTION";state="NO_MOTION_WARNING"; }
    } else no_motion_since_=0;
  }
private:
  enum class Phase { Normal,BrakeProbe,ReverseFirst,ReverseNeutral };
  Phase phase_=Phase::Normal;
  uint64_t rest_since_=0,neutral_since_=0,last_tick_=0;
  uint64_t phase_start_=0,brake_start_=0,no_motion_since_=0;
  float integral_=0;
  bool brake_active_=false,brake_spent_=false,drive_seen_=false;
  bool reverse_entered_=false,probe_reverse_=false,reverse_seen_=false;
  bool direct_reverse_follow_=false,direct_brake_allowed_=false;
  float follow_acceleration_=0;
  bool closed_acceleration_=false,closed_braking_=false;
  uint64_t last_acceleration_source_=0,brake_neutral_since_=0;
  bool launching_=false;
  uint64_t launch_motion_source_=0;
  float drive_feedforward(float speed) const {
    const float ff=forward_feedforward(speed);
    return reverse_selected && reverse_start_us>0 ? neutral_us+(neutral_us-reverse_start_us-5)+(ff-1560):ff;
  }
  void seed_drive_output(const Feedback& f) {
    const float measured=reverse_selected?-f.speed:f.speed;
    const float error=fabsf(target)-measured;
    const float currentOffset=reverse_selected?neutral_us-pulse:pulse-neutral_us;
    integral_=limit(currentOffset-(drive_feedforward(fabsf(target))-neutral_us)-12*error-acceleration_trim_us,-500,500);
    last_acceleration_source_=f.acceleration_source_us;
  }

  static bool stopped(const Feedback& f) {
    return fabsf(f.speed)<stationary_speed && fabsf(f.short_speed)<stationary_short;
  }
  static float forward_feedforward(float speed) {
    // 1560 us was observed below the start threshold. Other points are actual
    // final-three-second averages from Aly's raised-wheel December 5 capture.
    // Last point is a provisional near-steady anchor: latest 015822 capture,
    // final two seconds, mean 6.623795 m/s at 1705.13596 us (not static calibration).
    const float speeds[]={0,.762504f,1.6075f,2.388459f,3.187964f,3.892925f,4.453483f,4.930904f,5.265724f,5.684062f,6.623795f};
    const float pulses[]={1560,1570,1580,1590,1600,1610,1620,1630,1640,1650,1705.13596f};
    constexpr unsigned points=sizeof(speeds)/sizeof(*speeds);
    for(unsigned i=1;i<points;++i) if(speed<=speeds[i])
      return pulses[i-1]+(speed-speeds[i-1])*(pulses[i]-pulses[i-1])/(speeds[i]-speeds[i-1]);
    // Provisional continuous continuation of the final measured table slope.
    return limit(pulses[points-1]+(speed-speeds[points-1])*(pulses[points-1]-pulses[points-2])/(speeds[points-1]-speeds[points-2]),1560,forward_max_us);
  }
};
}
