#include <Arduino.h>
#include <esp_timer.h>
#include "common/config.h"
#include "common/runtime.h"
#include "sensors/imu.h"
#include "sensors/encoders.h"
#include "actuators/motors.h"
#include "sensors/tof.h"
#include "control/gain_store.h"
#include "control/lqr.h"
#include "diag/diag.h"
#include "net/wireless.h"

State x;
State ref;
Mode mode = Mode::IDLE;  // motors stay off until "run" is typed
float uLast = 0;
float manualL = 0, manualR = 0;
uint32_t manualDeadlineMs = 0;
float maxTilt = MAX_TILT;
LoopStats loopStats;
uint32_t lastLoopUs = 0;
BalanceTrim trim;
RunGate gate;
AutoTune tuner;
float yawGain = 0;
float heading = 0;

esp_timer_handle_t loopTimer;
volatile uint32_t ticks = 0;

void onTick(void*) { ticks = ticks + 1; }

void setup() {
  ref.theta = THETA_REF;
  trim.rate = TRIM_RATE;
  float saved[4];
  if (gainStoreLoad(saved)) lqrSetGains(saved);
  Serial.setTxBufferSize(1024);  // so printing does not hold up the loop
  Serial.begin(115200);
  bool imuOk = imuInit();
  encodersInit();
  motorsInit();
  tofInit();
  diagInit(imuOk);
  wirelessInit("robot");
  esp_timer_create_args_t timerArgs = {};
  timerArgs.callback = onTick;
  esp_timer_create(&timerArgs, &loopTimer);
  esp_timer_start_periodic(loopTimer, 1000000 / LOOP_HZ);
}

static void control(float dt) {
  float u = 0;
  if (mode == Mode::MANUAL) {
    if ((int32_t)(millis() - manualDeadlineMs) < 0) {
      motorsSet(manualL, manualR);
      return;
    }
    mode = Mode::IDLE;
  }
  float turn = 0;
  if (mode == Mode::RUN) {
    bool wasDriving = gate.driving;
    if (gate.update(x.theta - ref.theta - trim.value, x.omega, dt, maxTilt)) {
      encodersZero();
      x.pos = x.vel = 0;
      trim.reset();
      heading = 0;
      Console.println("# driving");
    } else if (wasDriving && !gate.driving) {
      tuner.fell();
      trim.reset();
      Console.println("# fell: hold it upright and still to continue");
    }
    if (gate.driving) {
      State target = ref;
      target.theta += trim.value;
      if (tuner.running()) {
        diagTuneEvent(tuner.update(x, x.theta - target.theta, uLast, dt));
        lqrSetGains(tuner.gains());
      }
      target.pos += tuner.posRef();
      trim.update(x.pos - target.pos, uLast, dt);
      target.theta = ref.theta + trim.value;
      u = lqrControl(x, target);
      heading += imuYawRate() * dt;
      turn = constrain(yawGain * (heading + 0.3f * imuYawRate()), -0.15f, 0.15f);
    }
  } else {
    gate.reset();
  }
  uLast = u;
  motorsSet(u + turn, u - turn);
}

void loop() {
  if (wirelessUpdating()) {  // new firmware arriving: stay still
    mode = Mode::IDLE;
    motorsStop();
    return;
  }
  diagPoll();
  static uint32_t done = 0;
  uint32_t pending = ticks - done;
  if (!pending) return;
  done += pending;
  // a blocking serial command misses ticks on purpose, so do not count those
  if (!diagConsumeBlocked()) loopStats.overruns += pending - 1;

  uint32_t start = micros();
  static uint32_t lastStart = start - 1000000 / LOOP_HZ;
  float dt = constrain((start - lastStart) * 1e-6f, 0.001f, 0.05f);
  lastStart = start;
  imuUpdate(dt, mode == Mode::RUN && gate.driving);
  encodersUpdate(dt);
  tofUpdate();

  x.pos = encoderPos();
  x.vel = encoderVel();
  x.theta = imuTheta();
  x.omega = imuOmega();

  control(dt);

  lastLoopUs = micros() - start;
  loopStats.minUs = min(loopStats.minUs, lastLoopUs);
  loopStats.maxUs = max(loopStats.maxUs, lastLoopUs);
  loopStats.sumUs += lastLoopUs;
  loopStats.n++;
  diagTelemetry(lastLoopUs);
}
