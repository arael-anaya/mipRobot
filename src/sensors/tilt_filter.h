// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
// Tilt angle from gyro + accelerometer. Also learns the gyro bias while it runs.
// No Arduino code here: ai_generated/sim runs the same file on a laptop.
#pragma once
#include <math.h>

struct TiltFilter {
  float tau = 2.5f;       // s, how slowly theta follows the accelerometer
  float ki = 0.1f;        // 1/s^2, how fast the gyro bias is learned, 0 = off
  float maxBias = 0.08f;  // rad/s, largest correction to the boot calibration
  float theta = 0, omega = 0, bias = 0;

  void reset(float angle) { theta = angle; omega = 0; bias = 0; }

  // gyro in rad/s with the boot bias already removed, accelAngle in rad.
  // driving = false uses a faster filter: the robot is in someone's hands or on the floor.
  void update(float gyro, float accelAngle, float dt, bool driving) {
    const float PI_F = 3.14159265f;
    float t = (!driving && tau > 0.5f) ? 0.5f : tau;
    float err = accelAngle - theta;
    if (err > PI_F) err -= 2 * PI_F;
    if (err < -PI_F) err += 2 * PI_F;
    if (ki > 0) {
      bias -= ki * err * dt;
      bias = fminf(fmaxf(bias, -maxBias), maxBias);
    } else {
      bias = 0;
    }
    omega = gyro - bias;
    float w = fminf(dt / t, 1.0f);
    theta += omega * dt + w * (err - omega * dt);
  }
};
