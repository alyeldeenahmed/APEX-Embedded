// APEX manual laptop V11.1 encoder recovery (profile 1101): binary Pi transport, closed-loop motor and steering.
#include <Arduino.h>
#include <esp_timer.h>
#include <esp_random.h>
#include <esp_log.h>
#define APEX_VEHICLE 1
#include "packet.h"
#include "mpu6050_esp32.h"
#include "motor_encoder.h"
#include "segment_speed_window.h"
#include "acceleration_estimate.h"
#include "integrated_endpoint.h"
#include "steering_pwm.h"
#include "encoder_math.h"

MotorEncoder encoder;
SegmentSpeedWindow speedWindow;
AccelerationEstimate accelerationEstimate;
ControlAccelerationEstimate controlAcceleration;
accel_bench::Feedback feedback;
integrated::Endpoint* carEndpoint=nullptr;
control_wire::Parser parser;
uint32_t txDrops=0;
float lastMotorPulse=1500;
uint16_t sequence=0;
uint64_t nextData=0,nextStatus=0,nextSync=0,nextTick=0,lastTick=0,lastServoWrite=0;
uint64_t wheelStamp=0,lastGoodImu=0;
uint32_t wheelCount=0,wheelGaps=0;
float wheelSpeed=0,servoPulse=0;
bool wheelInitialized=false,wheelValid=false,outputsReady=false,firstPair=true;
const char* const faults[]={"NONE","HOST_TIMEOUT","ENCODER_STALE","CONTROL_TIMING","WRONG_DIRECTION","OVERSPEED","REVERSE_ENTRY_NO_RESPONSE","REVERSE_INTERLOCK","DRIVE_WITHOUT_MOTION","PWM_WRITE","ACCELERATION_FEEDBACK_STALE","BRAKE_RESPONSE_TIMEOUT","BRAKE_DECELERATION_EXCESS","IMU_STALE","RECEIPTS_LOST","SHORT_DIRECTION_NOISE"};
const char* const states[]={"DISARMED","READY","STATIONARY_TARGET","FORWARD_SPEED_CONTROL","REVERSE_SPEED_CONTROL","DECELERATING_FORWARD","DECELERATING_REVERSE","STOPPED_DECELERATION_HELD","BRAKE_NEUTRAL_TRANSITION","COAST_DECELERATION_SUFFICIENT","ACCELERATION_BRAKE_FEEDBACK","COAST_BRAKE_INTERVAL_SPENT","COAST_NO_FORWARD_DRIVE_HISTORY","REVERSE_DECELERATION_COAST","REVERSE_PROBE_ENTRY","REVERSE_ENTRY_FIRST","REVERSE_ENTRY_NEUTRAL","REVERSE_PROBE","REVERSE_SEARCH_NEXT","FAULT","FEEDBACK_UNAVAILABLE_HOLD","ACCELERATION_UNAVAILABLE_HOLD","CONTROL_GAP_HOLD","WRONG_DIRECTION_HOLD","NO_MOTION_WARNING","REVERSE_ENTRY_NO_RESPONSE_HOLD","PWM_WRITE_HOLD","STARTUP_TAKEUP","STARTUP_HANDOFF"};
uint8_t indexOf(const char* value,const char* const* names,unsigned size) { for(unsigned i=0;i<size;++i)if(!strcmp(value,names[i]))return i;return 255; }
bool sendBytes(const uint8_t* data,unsigned n) {
  if(Serial.availableForWrite()>=int(n) && Serial.write(data,n)==n)return true;
  ++txDrops;return false;
}
bool pulse(int pin,float us) { return ledcWrite(pin,uint32_t(us*50.0f*16383/1e6f+.5f)); }
void applyOutputs(uint64_t now) {
  if(!outputsReady)return;
  bool good=true;
  if(carEndpoint->armed()) {
    const float angle=carEndpoint->steering;
    servoPulse=steeringPulse(angle);
    good=pulse(5,servoPulse);if(good)lastServoWrite=now;
  } else { good=ledcWrite(5,0);servoPulse=0;lastServoWrite=0; }
  const float motorPulse=carEndpoint->armed()?carEndpoint->motor.pulse:1500;
  const bool motorGood=pulse(4,motorPulse);if(motorGood)lastMotorPulse=motorPulse;
  good=motorGood && good;
  if(!good) { carEndpoint->motor.fault="PWM_WRITE";carEndpoint->motor.state="PWM_WRITE_HOLD";outputsReady=false; }

}
void status(uint64_t now) {
  uint8_t p[64];carEndpoint->status(p,now,parser.errors,txDrops,outputsReady,false,0);sendBytes(p,sizeof(p));
}
bool imuHealthy(uint64_t now) {
  return lastGoodImu && now>=lastGoodImu && now-lastGoodImu<=integration_config::imu_stop_age_us;
}
void captureFeedback() {
  const auto e=encoder.snapshot();
  speedWindow.update(e.segment_start_us,e.segment_end_us,e.segment_delta,vehicle_config::metres_per_count);
  if(speedWindow.valid) {
    feedback.speed=speedWindow.speed;feedback.source_us=speedWindow.source_us;
    accelerationEstimate.update(feedback.source_us,feedback.speed);
    controlAcceleration.update(feedback.source_us,feedback.speed);
    feedback.measured_acceleration=controlAcceleration.value;
    feedback.acceleration_source_us=controlAcceleration.end_us;feedback.acceleration_valid=controlAcceleration.valid;
  }
  if(e.segment_end_us>e.segment_start_us && e.segment_start_us) {
    feedback.short_speed=float(double(e.segment_delta)*vehicle_config::metres_per_count*1e6/double(e.segment_end_us-e.segment_start_us));
    feedback.short_source_us=e.segment_end_us;
  }
}
void diagnostic(uint64_t now) {
  uint8_t p[128]{};p[0]=0xa5;p[1]=0x5a;p[2]=0x14;p[3]=1;
  const bool fresh=accel_bench::Controller::fresh(feedback,now);
  const bool accelFresh=controlAcceleration.valid && now>=controlAcceleration.end_us && now-controlAcceleration.end_us<=250000;
  const uint16_t flags=(carEndpoint->armed()?1:0)|(fresh?2:0)|(accelFresh?4:0)|(carEndpoint->motor.output_saturated?8:0)|(carEndpoint->motor.speed_limited?16:0)|(carEndpoint->pending_acceleration?32:0)|(carEndpoint->motor.ready_to_change_direction(now)?64:0)|(accelerationEstimate.valid && now>=accelerationEstimate.end_us && now-accelerationEstimate.end_us<=250000?128:0)|(imuHealthy(now)?256:0)|(imu::fresh(imu_board::device.reading(),now)?512:0);
  telemetry::u16(p+4,flags);p[6]=0;p[7]=indexOf(carEndpoint->motor.fault,faults,sizeof(faults)/sizeof(*faults));
  telemetry::u32(p+8,carEndpoint->boot());telemetry::u64(p+12,now);telemetry::u64(p+20,feedback.source_us);
  telemetry::u64(p+28,accelerationEstimate.start_us);telemetry::u64(p+36,accelerationEstimate.end_us);
  const float values[]={feedback.speed,carEndpoint->motor.target,carEndpoint->motor.acceleration,accelerationEstimate.value,controlAcceleration.value,
    accelerationEstimate.raw_value,controlAcceleration.raw_value,lastMotorPulse,
    servoPulse,carEndpoint->steering,carEndpoint->motor.acceleration_trim_us,speedWindow.coverage};
  for(unsigned i=0;i<12;++i)telemetry::f32(p+44+4*i,values[i]);
  const auto e=encoder.snapshot();const auto& d=imu_board::device.diag;
  telemetry::u32(p+92,e.read_errors);telemetry::u32(p+96,e.timing_gaps);telemetry::u32(p+100,d.read_errors+d.config_errors);
  p[104]=uint8_t(imu_board::device.state());p[105]=uint8_t(imu_board::device.fault());
  p[106]=indexOf(carEndpoint->motor.state,states,sizeof(states)/sizeof(*states));p[107]=APEX_IMU_AXES_CONFIRMED?1:0;
  telemetry::u32(p+108,parser.errors);telemetry::u32(p+112,txDrops);telemetry::u32(p+116,carEndpoint->intent);
  telemetry::u32(p+120,integration_config::profile);p[124]=e.address;p[125]=e.link_state;telemetry::u16(p+126,telemetry::crc(p+2,124));sendBytes(p,sizeof(p));
}
void reportPair(uint64_t now) {
  const auto e=encoder.snapshot();
  const uint64_t stamp=e.acquired_us;
  const bool continuous=e.tracking && e.gaps==wheelGaps && wheelInitialized && stamp>wheelStamp && stamp-wheelStamp<=25000;
  wheelSpeed=continuous?float(encoder_math::difference(e.count,wheelCount))*vehicle_config::metres_per_count*1e6f/float(stamp-wheelStamp):0;
  wheelValid=continuous && now>=stamp && now-stamp<=25000;
  wheelCount=e.count;wheelStamp=stamp;wheelGaps=e.gaps;wheelInitialized=e.tracking;
  telemetry::Sample s{};s.timestamp=uint32_t(now);imu_board::fill(s,now);
  s.ticks=int32_t(e.count);s.speed=wheelSpeed;s.steering=carEndpoint->steering;
  s.wheel_age=uint16_t(now>=stamp && now-stamp<65535?now-stamp:65535);
  s.steer_age=lastServoWrite && now>=lastServoWrite && now-lastServoWrite<65535?now-lastServoWrite:65535;
  if(wheelValid)s.flags|=2;if(lastServoWrite)s.flags|=4;if(firstPair)s.flags|=64;
  uint8_t p[96];telemetry::encode(p,sequence,s);
  const auto& r=imu_board::device.reading();
  telemetry::encode_timing(p+54,sequence,(r.present?1:0)|(wheelValid?2:0)|(lastServoWrite?4:0),now,r.present?r.timestamp:0,stamp,lastServoWrite);
  if(sendBytes(p,sizeof(p))) firstPair=false;
  ++sequence;
}
void setup() {
  pinMode(4,OUTPUT);digitalWrite(4,LOW);pinMode(5,OUTPUT);digitalWrite(5,LOW);
  Serial.setTxBufferSize(4096);Serial.begin(921600);esp_log_level_set("i2c.master",ESP_LOG_NONE);
  static integrated::Endpoint instance(esp_random());carEndpoint=&instance;
  const bool motorAttached=ledcAttach(4,50,14),servoAttached=ledcAttach(5,50,14);
  outputsReady=motorAttached && servoAttached;
  if(motorAttached)pulse(4,1500);if(servoAttached)ledcWrite(5,0);
  encoder.begin();imu_board::begin();
  uint64_t now=uint64_t(esp_timer_get_time());nextData=nextStatus=nextSync=nextTick=lastTick=now;
}
void loop() {
  imu_board::service();
  const auto& latestImu=imu_board::device.reading();
  if(latestImu.present && latestImu.valid && latestImu.timestamp>lastGoodImu) lastGoodImu=latestImu.timestamp;
  captureFeedback();
  uint64_t now=uint64_t(esp_timer_get_time());
  for(unsigned budget=0;budget<192 && Serial.available();++budget) {
    control_wire::Request r{};control_wire::Receipt ack{};now=uint64_t(esp_timer_get_time());
    const auto kind=parser.feed(uint8_t(Serial.read()),now,r,ack);

    if(kind==control_wire::Parser::Kind::Command) {
      const auto result=carEndpoint->receive(r,now,feedback,outputsReady,false);
      if(result==integrated::Applied) {
        const float dt=float(now-lastTick)*1e-6f;lastTick=now;
        carEndpoint->tick(now,feedback,outputsReady,dt);nextTick=now+10000;
      }
      applyOutputs(now);status(now);
    }
  }
  now=uint64_t(esp_timer_get_time());
  carEndpoint->motor.last_heartbeat=now;

  if(now>=nextTick) {
    const float dt=float(now-lastTick)*1e-6f;lastTick=now;
    carEndpoint->tick(now,feedback,outputsReady,dt);applyOutputs(now);nextTick=now+10000;
  }
  if(now>=nextData) { reportPair(now);nextData+=((now-nextData)/10000+1)*10000; }
  if(now>=nextStatus) { status(now);diagnostic(now);nextStatus=now+100000; }
  if(now>=nextSync) { uint8_t p[14];telemetry::encode_sync(p,now);sendBytes(p,14);nextSync=now+1000000; }
  // Manual-only profile deliberately has no expiry/disarm service.


  yield();
}
