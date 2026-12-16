#pragma once
#include "common/state.h"

float lqrControl(const State& x, const State& ref);  // returns motor command -1 to 1
const float* lqrGains();                             // the 4 gains in use
void lqrSetGains(const float* k);                    // live change, lost on reset
