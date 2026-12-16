// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
// Two helpers around the LQR law. No Arduino code here, so ai_generated/sim can run it.
#pragma once
#include <math.h>

// Learns the true balance angle: if the robot sits ahead of its target, lean back a little.
struct BalanceTrim {
  float rate = 0.015f;  // rad/s per metre of position error, 0 = off
  float limit = 0.08f;  // rad
  float value = 0;      // rad, added to ref.theta

  void reset() { value = 0; }
  void update(float posErr, float u, float dt) {
    if (rate <= 0) { value = 0; return; }
    if (fabsf(u) >= 0.99f) return;  // motors saturated, the error says nothing about the angle
    value -= rate * posErr * dt;
    value = fminf(fmaxf(value, -limit), limit);
  }
};

// Decides when the motors may drive in RUN. After a fall the robot has to be held
// upright and still before it starts again.
struct RunGate {
  bool driving = false;
  float stillFor = 0;

  void reset() { driving = false; stillFor = 0; }
  // thetaErr = distance from the balance angle. Returns true on the tick it starts driving.
  bool update(float thetaErr, float omega, float dt, float maxTilt) {
    if (driving) {
      if (!(fabsf(thetaErr) <= maxTilt)) reset();
      return false;
    }
    bool still = fabsf(thetaErr) < 0.08f && fabsf(omega) < 0.4f;
    stillFor = still ? stillFor + dt : 0;
    if (stillFor < 0.5f) return false;
    driving = true;
    return true;
  }
};
