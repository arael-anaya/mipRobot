// ============================================================================
// AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
// Not written by Ari. Ari's own code is everything outside the ai_generated
// folders; see AI_GENERATED.md at the repo root for the full list.
// ============================================================================
//
// Serial telemetry, serial commands and a PID baseline for the MiP balancer.
// It wraps Ari's lqrControl() and changes nothing in his files.
//
// Hook it into src/main.cpp with the four lines in AI_GENERATED.md:
//   setup():  aiToolsInit();            after Serial.begin(...) and the inits
//   loop():   float u = aiControl(x, ref);   in place of lqrControl(x, ref)
//             aiToolsLog(x, u, false);       after motorsSet(u, u)
//             aiToolsLog(x, 0.0f, true);     inside the MAX_TILT branch,
//                                            before return
//
// Serial commands (115200 baud, end each with Enter / newline):
//   start            start streaming CSV lines (D,...)
//   stop             stop streaming
//   mark             set the mark flag on the next sample (push / event)
//   mode lqr|pid|off pick the controller (off = motors at 0, still logs)
//   pid kp ki kd kpos kvel   set the PID baseline gains
//   rate N           log every Nth control loop (default 2 = 100 Hz)
//   status           print mode, gains and log rate
//   help             print this list
#pragma once
#include "common/state.h"

void aiToolsInit();
float aiControl(const State& x, const State& ref);  // -1 to 1, like lqrControl
void aiToolsLog(const State& x, float u, bool tripped);
