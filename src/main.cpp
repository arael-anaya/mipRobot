#include <Arduino.h>
#include <esp_timer.h>
#include "common/config.h"
#include "common/state.h"
#include "sensors/imu.h"
#include "sensors/encoders.h"
#include "actuators/motors.h"
#include "sensors/tof.h"
#include "control/lqr.h"

State x;
State ref;
esp_timer_handle_t loopTimer;
volatile bool tick = false;

void onTick(void*) { tick = true; }

void setup() {
  Serial.begin(115200);
  imuInit();
  encodersInit();
  motorsInit();
  tofInit();
  esp_timer_create_args_t timerArgs = {};
  timerArgs.callback = onTick;
  esp_timer_create(&timerArgs, &loopTimer);
  esp_timer_start_periodic(loopTimer, 1000000 / LOOP_HZ);
}

void loop() {
  if (!tick) return;
  tick = false;

  imuUpdate();
  encodersUpdate();
  tofUpdate();

  x.pos = encoderPos();
  x.vel = encoderVel();
  x.theta = imuTheta();
  x.omega = imuOmega();

  if (abs(x.theta) > MAX_TILT) {
    motorsStop();
    return;
  }

  float u = lqrControl(x, ref);
  motorsSet(u, u);
}
