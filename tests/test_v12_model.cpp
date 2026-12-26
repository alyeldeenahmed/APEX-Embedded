#include <assert.h>
#include <math.h>
#include <limits>
#include "firmware/v12_parameter_bench/v12_model.h"
#include "firmware/v12_parameter_bench/v12_parameters.h"
bool near(double a,double b) { return fabs(a-b)<1e-7; }
v12::MotorParameters synthetic() {
  // Synthetic fixture only. These are NOT identified Tamiya constants.
  v12::MotorParameters p;
  p.mass_kg=2;p.wheel_radius_m=.03;p.gear_ratio=8;
  p.resistance_ohm=.2;p.kt_nm_a=.003;p.ke_v_rad_s=.003;
  p.drivetrain_efficiency=.75;p.identified=true;return p;
}
int main() {
  assert(!v12_parameters::actuator_outputs_enabled);
  assert(v12_parameters::encoder_sda==10 && v12_parameters::encoder_scl==11);
  assert(v12_parameters::imu_sda==8 && v12_parameters::imu_scl==9 && v12_parameters::imu_int==7);
  assert(v12_parameters::esc==4 && v12_parameters::servo==5);
  assert(!v12::predict(v12_parameters::motor(),.2,1000,8.4).valid);
  auto p=synthetic();
  auto x=v12::predict(p,.3,1000,8.4);
  assert(x.valid && near(x.force_n,.6) && near(x.motor_torque_nm,.003));
  assert(near(x.motor_current_a,1) && near(x.requested_voltage_v,3.2));
  // Command is evaluated directly; there is no integrated speed reference.
  assert(near(v12::predict(p,.3,1000,8.4).requested_voltage_v,x.requested_voltage_v));
  assert(near(v12::predict(p,0,1000,8.4).requested_voltage_v,3));
  assert(near(v12::rpm_to_rad_s(60),2*v12::pi));
  assert(!v12::predict(p,.2,100,0).valid);
  assert(!v12::predict(p,NAN,100,8.4).valid);
  auto bad=p;bad.drivetrain_efficiency=1.1;assert(!v12::predict(bad,0,0,8.4).valid);
  bad=p;bad.identified=false;assert(!v12::predict(bad,0,0,8.4).valid);
  x=v12::predict(p,1000,1000,8.4);assert(x.saturated && near(x.bounded_voltage_v,7.2));
  x=v12::predict(p,1000,1000,6);assert(x.saturated && near(x.bounded_voltage_v,6));
  v12::EscPoint points[]={{0,1500},{.5,1800},{1,2000}};
  x=v12::predict(p,.3,1000,8);double pulse=1234;
  assert(!v12::forward_pulse(x,points,3,false,1000,pulse) && pulse==1234);
  assert(v12::forward_pulse(x,points,3,true,1000,pulse) && near(pulse,1740));
  assert(!v12::forward_pulse(v12::predict(p,-.3,1000,8),points,3,true,1000,pulse));
  assert(!v12::forward_pulse(x,points,3,true,-1000,pulse));
  points[1].voltage_ratio=0;assert(!v12::forward_pulse(x,points,3,true,1000,pulse));
  v12::BodyCalibration c;const v12::Vec3 zero={0,0,0},gravity={0,0,-9.80665};
  assert(!v12::body_acceleration(c,{0,0,9.80665},gravity,zero,zero,true,true,100,100).valid);
  c.axes_verified=c.bias_verified=c.position_verified=true;
  auto a=v12::body_acceleration(c,{0,0,9.80665},gravity,zero,zero,true,true,100,100);
  assert(a.valid && near(a.cg_mps2.x,0) && near(a.cg_mps2.z,0));
  c.accel_bias_sensor_mps2={.1,0,0};
  a=v12::body_acceleration(c,{1.1,0,9.80665},gravity,zero,zero,true,true,100,100);
  assert(a.valid && near(a.cg_mps2.x,1));
  assert(!v12::body_acceleration(c,{1,0,9.8},gravity,zero,zero,false,true,100,100).valid);
  assert(!v12::body_acceleration(c,{1,0,9.8},gravity,zero,zero,true,true,100,50101).valid);
  c.accel_bias_sensor_mps2=zero;c.imu_position_from_cg_m={.2,.1,0};
  a=v12::body_acceleration(c,{-.8,-.4,9.80665},gravity,{0,0,2},zero,true,true,100,100);
  assert(a.valid && near(a.cg_mps2.x,0) && near(a.cg_mps2.y,0));
  a=v12::body_acceleration(c,{-.3,.6,9.80665},gravity,zero,{0,0,3},true,true,100,100);
  assert(a.valid && near(a.cg_mps2.x,0) && near(a.cg_mps2.y,0));
  c.rotation[0][0]=-1;assert(!v12::proper_rotation(c)); // reflection is not a rotation
}
