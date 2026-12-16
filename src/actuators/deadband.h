// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
// Motor command -> duty, skipping the range where the wheel does not turn.
#pragma once
#include <math.h>

// ramp = command over which the jump to the deadband is blended in, 0 = jump at once
inline float addDeadband(float v, float deadband, float ramp) {
  if (v == 0) return 0;
  float mag = fabsf(v);
  float jump = (ramp > 0 && mag < ramp) ? deadband * mag / ramp : deadband;
  return copysignf(jump + (1.0f - deadband) * mag, v);
}
