// AI-generated (Claude). Sharp GP2Y0A-series analog IR distance sensor on
// PIN_TOF. It keeps the "tof" name, but it is not a time-of-flight sensor.
#include "sensors/tof.h"
#include "common/config.h"
#include <Arduino.h>

// PLACEHOLDER calibration: typical GP2Y0A21YK (10-80 cm) curve. The exact model
// is unconfirmed, so replace these with your own readings. Volts must fall as
// distance rises.
struct CalPoint { uint16_t mv; float m; };
static const CalPoint CAL[] = {
  {2300, 0.10f}, {1650, 0.15f}, {1300, 0.20f}, {920, 0.30f}, {750, 0.40f},
  {600, 0.50f},  {500, 0.60f},  {450, 0.70f},  {400, 0.80f},
};
static const int CAL_N = sizeof(CAL) / sizeof(CAL[0]);

static const uint32_t SAMPLE_MS = 10;
static const int WINDOW = 5;  // median of 5 rejects the sensor's supply spikes
static uint16_t samples[WINDOW];
static int next = 0, filled = 0;
static uint32_t lastSampleMs = 0;
static uint16_t filteredMv = 0;
static float distance = -1;

static float toMeters(uint16_t mv) {
  if (mv > CAL[0].mv || mv < CAL[CAL_N - 1].mv) return -1;
  for (int i = 1; i < CAL_N; i++) {
    if (mv >= CAL[i].mv) {
      float t = float(CAL[i - 1].mv - mv) / float(CAL[i - 1].mv - CAL[i].mv);
      return CAL[i - 1].m + t * (CAL[i].m - CAL[i - 1].m);
    }
  }
  return -1;
}

static uint16_t median() {
  uint16_t s[WINDOW];
  for (int i = 0; i < filled; i++) {  // insertion sort
    uint16_t v = samples[i];
    int j = i;
    for (; j > 0 && s[j - 1] > v; j--) s[j] = s[j - 1];
    s[j] = v;
  }
  return s[filled / 2];
}

void tofInit() {
  analogRead(PIN_TOF);  // attaches the pin to the ADC
  analogSetPinAttenuation(PIN_TOF, ADC_11db);  // full 0 to ~3.1 V range
  next = filled = 0;
  filteredMv = 0;
  distance = -1;
}

void tofUpdate() {
  uint32_t now = millis();
  if (filled > 0 && now - lastSampleMs < SAMPLE_MS) return;
  lastSampleMs = now;
  samples[next] = analogReadMilliVolts(PIN_TOF);
  next = (next + 1) % WINDOW;
  if (filled < WINDOW) filled++;
  filteredMv = median();
  distance = toMeters(filteredMv);
}

float tofDistance() { return distance; }
uint16_t tofMillivolts() { return filteredMv; }
