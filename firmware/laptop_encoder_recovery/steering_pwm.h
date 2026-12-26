#pragma once
#include <math.h>
#include "integration_config.h"
inline float steeringPulse(float angle) {
 return 1500+fabsf(angle)/integration_config::steering_max_rad*((angle>=0?1250:1750)-1500);
}
