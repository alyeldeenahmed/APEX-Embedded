#pragma once
#include "v12_model.h"
namespace v12_parameters {
// Original V11 GPIO map. This development sketch NEVER initializes PWM.
constexpr int encoder_sda=10,encoder_scl=11,imu_sda=8,imu_scl=9,imu_int=7,esc=4,servo=5;
constexpr bool actuator_outputs_enabled=false;
static_assert(!actuator_outputs_enabled,"Parameter collection is read-only");
inline v12::MotorParameters motor() {
  // Mass 1.670 kg is an MPC-supplied provisional value, not an installed mass
  // measurement. Do not fill missing parameters with synthetic test constants.
  v12::MotorParameters p;
  p.mass_kg=1.670;
  p.identified=false;
  return p;
}
}
