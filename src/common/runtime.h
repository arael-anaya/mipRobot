#pragma once
#include <stdint.h>
#include "common/state.h"
#include "control/autotune.h"
#include "control/balance.h"

// State shared between main.cpp and the serial tools in diag/diag.cpp.

enum class Mode : uint8_t { IDLE, RUN, MANUAL };

struct LoopStats {
  uint32_t minUs = 0xFFFFFFFF;
  uint32_t maxUs = 0;
  uint64_t sumUs = 0;
  uint32_t n = 0;
  uint32_t overruns = 0;   // ticks that were missed because a pass took too long
};

extern State x;            // measured state
extern State ref;          // reference state (ref.theta is the balance angle)
extern Mode mode;
extern float uLast;        // last LQR command
extern float manualL, manualR;
extern uint32_t manualDeadlineMs;
extern float maxTilt;      // rad from ref.theta
extern LoopStats loopStats;
extern uint32_t lastLoopUs;
extern BalanceTrim trim;      // learned correction to ref.theta
extern RunGate gate;          // RUN only drives the motors while gate.driving
extern AutoTune tuner;
extern float yawGain;         // heading hold, 0 = off
extern float heading;         // rad since driving started, left is positive
