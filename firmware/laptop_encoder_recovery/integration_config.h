#pragma once
#include <stdint.h>
namespace integration_config {
// These are standard candidate signal endpoints, not measured mechanical or
// current limits. Initial powered commissioning must keep the wheels raised.
constexpr float esc_forward_endpoint_us=2000,esc_reverse_endpoint_us=1000;
constexpr float steering_max_rad=.33161256f; // equivalent +/-19 road-wheel degrees
constexpr float steering_rate_rad_s=1.0f; // software slew choice, not measured servo rate
constexpr uint64_t command_lifetime_max_us=100000;
constexpr uint64_t imu_stop_age_us=50000;
constexpr uint32_t profile=1101;
constexpr bool manual_test=true;
static_assert(esc_forward_endpoint_us>1500 && esc_forward_endpoint_us<=2000,"ESC endpoint outside supported signal envelope");
static_assert(esc_reverse_endpoint_us>=1000 && esc_reverse_endpoint_us<1500,"ESC endpoint outside supported signal envelope");
}
