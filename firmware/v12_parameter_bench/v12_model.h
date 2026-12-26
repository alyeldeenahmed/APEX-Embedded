#pragma once
#include <math.h>
#include <stdint.h>

// V12 development mathematics. No GPIO, serial commands or actuator authority.
// a_cmd is inertial CG acceleration resolved along body x: dvx/dt - yaw*vy.
namespace v12 {
constexpr double pi=3.14159265358979323846;
inline bool positive(double x) { return isfinite(x) && x>0; }
inline double clip(double x,double lo,double hi) { return fmax(lo,fmin(hi,x)); }
inline double rpm_to_rad_s(double rpm) { return rpm*(2*pi/60); }

struct MotorParameters {
  double mass_kg=NAN,wheel_radius_m=.0325,gear_ratio=8.27;
  double resistance_ohm=NAN,kt_nm_a=NAN,ke_v_rad_s=NAN,drivetrain_efficiency=NAN;
  double motor_voltage_limit_v=7.2;
  bool identified=false;
  bool usable() const {
    return identified && positive(mass_kg) && positive(wheel_radius_m) &&
      positive(gear_ratio) && positive(resistance_ohm) && positive(kt_nm_a) &&
      positive(ke_v_rad_s) && positive(drivetrain_efficiency) &&
      drivetrain_efficiency<=1 && positive(motor_voltage_limit_v);
  }
};
struct Prediction {
  bool valid=false,saturated=false;
  double force_n=0,motor_torque_nm=0,motor_current_a=0;
  double requested_voltage_v=0,bounded_voltage_v=0,voltage_ratio=0;
};
inline Prediction predict(const MotorParameters& p,double a_cmd,double motor_rad_s,double battery_v) {
  Prediction out;
  if(!p.usable() || !isfinite(a_cmd) || !isfinite(motor_rad_s) || !positive(battery_v)) return out;
  out.force_n=p.mass_kg*a_cmd;
  // Quasi-static motoring approximation. Reverse power flow/braking needs its
  // own identified loss model; this function does not authorize an ESC quadrant.
  out.motor_torque_nm=out.force_n*p.wheel_radius_m/(p.gear_ratio*p.drivetrain_efficiency);
  out.motor_current_a=out.motor_torque_nm/p.kt_nm_a;
  out.requested_voltage_v=p.resistance_ohm*out.motor_current_a+p.ke_v_rad_s*motor_rad_s;
  if(!isfinite(out.requested_voltage_v)) return Prediction{};
  const double maximum=fmin(battery_v,p.motor_voltage_limit_v);
  out.bounded_voltage_v=clip(out.requested_voltage_v,-maximum,maximum);
  out.voltage_ratio=out.bounded_voltage_v/battery_v;
  out.saturated=out.bounded_voltage_v!=out.requested_voltage_v;
  out.valid=true;
  return out;
}

struct EscPoint { double voltage_ratio,pulse_us; };
// Explicit forward-motoring calibration only. No assumed 1500+500*d mapping.
// This does not implement braking, reverse entry, or any actual output write.
inline bool forward_pulse(const Prediction& p,const EscPoint* points,unsigned n,
                          bool map_verified,double motor_rad_s,double& pulse_us) {
  if(!map_verified || !p.valid || p.motor_current_a<0 || motor_rad_s<0 ||
     !isfinite(motor_rad_s) || p.voltage_ratio<0 || !points || n<2) return false;
  for(unsigned i=0;i<n;++i) {
    if(!isfinite(points[i].voltage_ratio) || !isfinite(points[i].pulse_us) ||
       points[i].voltage_ratio<0 || points[i].voltage_ratio>1 ||
       points[i].pulse_us<1500 || points[i].pulse_us>2000) return false;
    if(i && (points[i].voltage_ratio<=points[i-1].voltage_ratio ||
             points[i].pulse_us<points[i-1].pulse_us)) return false;
  }
  if(points[0].voltage_ratio!=0 || points[0].pulse_us!=1500 ||
     p.voltage_ratio>points[n-1].voltage_ratio) return false;
  for(unsigned i=1;i<n;++i) if(p.voltage_ratio<=points[i].voltage_ratio) {
    const double t=(p.voltage_ratio-points[i-1].voltage_ratio)/
                   (points[i].voltage_ratio-points[i-1].voltage_ratio);
    pulse_us=points[i-1].pulse_us+t*(points[i].pulse_us-points[i-1].pulse_us);
    return true;
  }
  return false;
}

struct Vec3 { double x,y,z; };
inline bool finite(Vec3 a) { return isfinite(a.x)&&isfinite(a.y)&&isfinite(a.z); }
inline Vec3 cross(Vec3 a,Vec3 b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
struct BodyCalibration {
  // Proper sensor->body rotation, x forward / y left / z up.
  double rotation[3][3]={{1,0,0},{0,1,0},{0,0,1}};
  Vec3 accel_bias_sensor_mps2={0,0,0},imu_position_from_cg_m={0,0,0};
  bool axes_verified=false,bias_verified=false,position_verified=false;
};
inline bool proper_rotation(const BodyCalibration& c) {
  for(unsigned i=0;i<3;++i) for(unsigned j=0;j<3;++j) {
    double dot=0;
    for(unsigned k=0;k<3;++k) {
      if(!isfinite(c.rotation[i][k])) return false;
      dot+=c.rotation[i][k]*c.rotation[j][k];
    }
    if(fabs(dot-(i==j?1:0))>1e-5) return false;
  }
  const auto& a=c.rotation;
  const double det=a[0][0]*(a[1][1]*a[2][2]-a[1][2]*a[2][1])-
    a[0][1]*(a[1][0]*a[2][2]-a[1][2]*a[2][0])+
    a[0][2]*(a[1][0]*a[2][1]-a[1][1]*a[2][0]);
  return fabs(det-1)<1e-5;
}
struct BodyAcceleration { bool valid=false; Vec3 cg_mps2={0,0,0}; };
inline BodyAcceleration body_acceleration(const BodyCalibration& c,Vec3 raw_specific_force_sensor,
    Vec3 gravity_body,Vec3 omega_body,Vec3 alpha_body,bool attitude_verified,
    bool angular_motion_valid,uint64_t source_us,uint64_t now_us) {
  BodyAcceleration out;
  if(!c.axes_verified || !c.bias_verified || !c.position_verified || !attitude_verified ||
     !angular_motion_valid || !proper_rotation(c) || !source_us || now_us<source_us ||
     now_us-source_us>50000 || !finite(raw_specific_force_sensor) || !finite(gravity_body) ||
     !finite(omega_body) || !finite(alpha_body) || !finite(c.accel_bias_sensor_mps2) ||
     !finite(c.imu_position_from_cg_m)) return out;
  const double f[]={raw_specific_force_sensor.x-c.accel_bias_sensor_mps2.x,
                    raw_specific_force_sensor.y-c.accel_bias_sensor_mps2.y,
                    raw_specific_force_sensor.z-c.accel_bias_sensor_mps2.z};
  double body[3]={0,0,0};
  for(unsigned i=0;i<3;++i) for(unsigned j=0;j<3;++j) body[i]+=c.rotation[i][j]*f[j];
  // Accelerometer gives specific force f = a - g, not gravity-free a.
  const Vec3 tangential=cross(alpha_body,c.imu_position_from_cg_m);
  const Vec3 centripetal=cross(omega_body,cross(omega_body,c.imu_position_from_cg_m));
  out.cg_mps2={body[0]+gravity_body.x-tangential.x-centripetal.x,
              body[1]+gravity_body.y-tangential.y-centripetal.y,
              body[2]+gravity_body.z-tangential.z-centripetal.z};
  out.valid=finite(out.cg_mps2);
  return out;
}
}
