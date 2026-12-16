#pragma once
#include <stdint.h>

// AI-generated (Claude). Sharp GP2Y0A-series analog IR distance sensor.
void tofInit();
void tofUpdate();           // call every loop; never blocks
float tofDistance();        // m, or -1 if nothing is in range
uint16_t tofMillivolts();   // filtered sensor output, for calibration
