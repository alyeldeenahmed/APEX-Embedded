// V12 phase 1: read-only parameter collection. NOT Pi integration/driving firmware.
#include <Arduino.h>
#include <esp_timer.h>
#include <esp_random.h>
#include <esp_log.h>
#include <inttypes.h>
#define APEX_VEHICLE 1
#include "packet.h"
#include "mpu6050_esp32.h"
#include "motor_encoder.h"
#include "segment_speed_window.h"
#include "v12_parameters.h"

static_assert(APEX_IMU_SDA==v12_parameters::imu_sda && APEX_IMU_SCL==v12_parameters::imu_scl &&
              APEX_IMU_INT==v12_parameters::imu_int,"Original V11 IMU pins required");
static_assert(vehicle_config::encoder_sda==v12_parameters::encoder_sda &&
              vehicle_config::encoder_scl==v12_parameters::encoder_scl,"Original V11 encoder pins required");
MotorEncoder encoder;
SegmentSpeedWindow speedWindow;
uint32_t bootNonce=0,sequence=0,reportDrops=0;
uint64_t nextReport=0;
void jsonNumber(bool available,double x) {
  if(available && isfinite(x)) Serial.print(x,7);else Serial.print("null");
}
void setup() {
  // No ledcAttach/ledcWrite or serial command parser exists in this sketch.
  pinMode(v12_parameters::esc,INPUT);pinMode(v12_parameters::servo,INPUT);
  Serial.setTxBufferSize(4096);Serial.begin(115200);
  esp_log_level_set("i2c.master",ESP_LOG_NONE);
  bootNonce=esp_random();encoder.begin();imu_board::begin();
  Serial.printf("{\"type\":\"config\",\"schema\":\"apex.v12.parameters.v1\",\"profile\":12,\"boot\":%" PRIu32 ",\"actuator_outputs_enabled\":false,\"pins\":{\"encoder_sda\":10,\"encoder_scl\":11,\"imu_sda\":8,\"imu_scl\":9,\"imu_int\":7,\"esc\":4,\"servo\":5},\"a_cmd_semantics\":\"body_longitudinal_acceleration_mps2\",\"model_identified\":false}\n",bootNonce);
}
void loop() {
  imu_board::service();
  const auto e=encoder.snapshot();
  speedWindow.update(e.segment_start_us,e.segment_end_us,e.segment_delta,vehicle_config::metres_per_count);
  const uint64_t now=uint64_t(esp_timer_get_time());
  if(now>=nextReport) {
    nextReport=now+100000;
    if(Serial.availableForWrite()<1500) { ++reportDrops;return; }
    const auto r=imu_board::device.reading();
    const auto& d=imu_board::device.diag;
    const bool speedValid=e.tracking && speedWindow.valid && speedWindow.source_us &&
      now>=speedWindow.source_us && now-speedWindow.source_us<=250000;
    const bool imuValid=imu::fresh(r,now);
    const double rpm=speedWindow.speed*vehicle_config::motor_revs_per_wheel_rev*60/
                     (2*v12::pi*v12_parameters::motor().wheel_radius_m);
    Serial.printf("{\"type\":\"sample\",\"profile\":12,\"boot\":%" PRIu32 ",\"sequence\":%" PRIu32 ",\"report_us\":%" PRIu64 ",\"encoder_us\":%" PRIu64 ",\"speed_source_us\":%" PRIu64 ",\"encoder_tracking\":%s,\"wheel_speed_valid\":%s,\"encoder_ticks\":%" PRId32 ",\"speed_mps\":",bootNonce,sequence++,now,e.acquired_us,speedWindow.source_us,e.tracking?"true":"false",speedValid?"true":"false",int32_t(e.count));
    jsonNumber(speedValid,speedWindow.speed);Serial.print(",\"speed_kmh\":");jsonNumber(speedValid,speedWindow.speed*3.6);
    Serial.print(",\"motor_rpm\":");jsonNumber(speedValid,rpm);Serial.print(",\"motor_rad_s\":");jsonNumber(speedValid,v12::rpm_to_rad_s(rpm));
    Serial.printf(",\"coverage\":%.5f,\"encoder_errors\":%" PRIu32 ",\"encoder_gaps\":%" PRIu32 ",\"timing_gaps\":%" PRIu32 ",\"imu_us\":%" PRIu64 ",\"imu_valid\":%s,\"imu_state\":%u,\"imu_fault\":%u,\"imu_generation\":%" PRIu32,speedWindow.coverage,e.read_errors,e.gaps,e.timing_gaps,r.timestamp,imuValid?"true":"false",unsigned(imu_board::device.state()),unsigned(imu_board::device.fault()),imu_board::device.generation());
    const char* names[]={"ax","ay","az","gx","gy","gz"};
    for(unsigned i=0;i<6;++i) { Serial.printf(",\"%s\":",names[i]);jsonNumber(imuValid,i<3?r.accel[i]:r.gyro[i-3]); }
    Serial.printf(",\"imu_read_errors\":%" PRIu32 ",\"imu_config_errors\":%" PRIu32 ",\"imu_missed_edges\":%" PRIu32 ",\"report_drops\":%" PRIu32 ",\"imu_axes_confirmed\":false,\"body_acceleration_valid\":false,\"actuator_outputs_enabled\":false}\n",d.read_errors,d.config_errors,imu_board::missed_edges,reportDrops);
  }
  delayMicroseconds(100);
}
