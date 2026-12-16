#include "control/lqr.h"
#include "control/lqr_gains.h"
#include <math.h>

// u = -K (x - ref), K from design/lqr_design.py (stored in lqr_gains.h)
static float K[4] = {LQR_K[0], LQR_K[1], LQR_K[2], LQR_K[3]};

const float* lqrGains() { return K; }
void lqrSetGains(const float* k) { for (int i = 0; i < 4; i++) K[i] = k[i]; }

float lqrControl(const State& x, const State& ref) {
  float u = -(K[0] * (x.pos - ref.pos) +
              K[1] * (x.vel - ref.vel) +
              K[2] * (x.theta - ref.theta) +
              K[3] * (x.omega - ref.omega));
  return fminf(fmaxf(u, -1.0f), 1.0f);
}
