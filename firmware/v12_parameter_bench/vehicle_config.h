#pragma once
#include <stdint.h>
namespace vehicle_config {
constexpr int encoder_scl=11,encoder_sda=10,servo=5,esc=4;
constexpr uint8_t encoder_address=0x06;
constexpr uint64_t max_sample_gap_us=1000;
constexpr uint32_t encoder_bus_hz=400000,encoder_poll_us=400;
constexpr float motor_revs_per_wheel_rev=8.27f,wheel_diameter_m=.065f;
constexpr float loaded_circumference_m=3.14159265358979323846f*wheel_diameter_m;
constexpr float metres_per_count=loaded_circumference_m/(16384.0f*motor_revs_per_wheel_rev);
constexpr int encoder_sign=-1;
constexpr float servo_left_us=1250,servo_center_us=1500,servo_right_us=1750;
}
