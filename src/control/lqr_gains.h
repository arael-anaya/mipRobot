#pragma once
// In order: pos, vel, theta, omega. All zeros = motors stay off.
// Picked by design/robust_gains.py: survives a wide range of motor strengths in simulation.
constexpr float LQR_K[4] = {-2.9136f, -1.8124f, -6.5353f, -0.3020f};
// What design/lqr_design.py prints. Used by "preset old".
constexpr float LQR_K_OLD[4] = {-1.0000f, -1.7521f, -14.6674f, -1.6406f};
