#pragma once
#include <stdint.h>
#include "control/autotune.h"

// Serial command line and telemetry for taking the measurements in measurements.md.
// Type "help" in the serial monitor.

void diagInit(bool imuOk);
void diagPoll();                       // call every loop(): reads and runs commands
void diagTelemetry(uint32_t loopUs);   // call once per control tick: prints the active stream
void diagTuneEvent(AutoTune::Event e); // reports autotune progress
bool diagConsumeBlocked();             // true once after a command that blocked the loop
