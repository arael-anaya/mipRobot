#include "diag/diag.h"
#include "common/config.h"
#include "common/runtime.h"
#include "sensors/imu.h"
#include "sensors/encoders.h"
#include "sensors/tof.h"
#include "actuators/motors.h"
#include "control/gain_store.h"
#include "control/lqr.h"
#include "control/lqr_gains.h"
#include "net/wireless.h"
#include <Arduino.h>
#include <Wire.h>

static const float RAD2DEG = 180.0f / PI;

enum class StreamKind : uint8_t { OFF, RAW, IMU, ENC, CTL, TOF };
static StreamKind stream = StreamKind::OFF;
static uint32_t streamPeriodMs = 50;
static uint32_t streamLastMs = 0;
static bool blocked = false;
static bool imuAvailable = false;
static bool runStream = false;     // "run" turned the stream on, so stopping turns it off
static bool oldPreset = false;

static char line[96];
static uint8_t lineLen = 0;

// ---------- helpers ----------

static void printHeader() {
  switch (stream) {
    case StreamKind::RAW: Console.println("#t_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps"); break;
    case StreamKind::IMU: Console.println("#t_ms,theta_deg,theta_rad,omega_rads,accel_deg"); break;
    case StreamKind::ENC: Console.println("#t_ms,countL,pos_m,vel_ms"); break;
    case StreamKind::CTL: Console.println("#t_ms,theta_rad,omega_rads,pos_m,vel_ms,u,mode,loop_us,trim_rad,bias_rads,yaw_rads,posref_m"); break;
    case StreamKind::TOF: Console.println("#t_ms,dist_m"); break;
    default: break;
  }
}

static const char* modeName(Mode m) {
  return m == Mode::RUN ? (gate.driving ? "RUN" : "WAIT") : m == Mode::MANUAL ? "MANUAL" : "IDLE";
}

// Samples at about 200 Hz for sec seconds, calling fn(sample) for each good sample.
template <typename F>
static void sampleFor(float sec, F fn) {
  uint32_t end = millis() + (uint32_t)(sec * 1000);
  while ((int32_t)(millis() - end) < 0) {
    ImuRaw r;
    if (imuReadRaw(r)) fn(r);
    delay(5);
  }
}

static void stopAll() {
  bool wasRunning = mode == Mode::RUN;
  mode = Mode::IDLE;
  motorsStop();
  if (!wasRunning) return;
  if (gate.driving && trim.rate > 0)
    Console.printf("# learned balance angle %.4f (ref %.4f, trim %+.4f)\n", ref.theta + trim.value, ref.theta, trim.value);
  gate.reset();
  if (runStream) { stream = StreamKind::OFF; runStream = false; }
  const float* k = tuner.best();
  if (tuner.trials() > 0 || tuner.running()) lqrSetGains(k);  // never leave a half tested gain in use
  if (tuner.improved()) {
    bool ok = gainStoreSave(k);      // motors are off here
    Console.printf("# tuned K = %.4f %.4f %.4f %.4f %s\n", k[0], k[1], k[2], k[3], ok ? "saved" : "NOT saved");
    blocked = true;
  }
  tuner = AutoTune();
}

// delay() for tests that drive the motors. Any key (not Enter), a dropped
// console or a new upload stops the motors and returns false.
static bool waitMs(uint32_t ms) {
  uint32_t t0 = millis();
  for (;;) {
    bool stop = wirelessLostClient() || wirelessUpdating();
    while (Console.available()) {
      char ch = Console.read();
      if (ch != '\r' && ch != '\n') stop = true;
    }
    if (stop) {
      motorsStop();
      Console.println("# test stopped, motors off");
      return false;
    }
    if (millis() - t0 >= ms) return true;
    delay(5);
  }
}

// ---------- commands ----------

static void cmdHelp() {
  Console.println(
    "# Commands (type in the serial monitor, end with Enter):\n"
    "#  help                      this list\n"
    "#  get                       print config and tunables\n"
    "#  s raw|imu|enc|ctl|tof|off [hz]   stream CSV (default 20 Hz). raw = all 6 IMU axes\n"
    "#  stat [sec]                robot still: IMU mean/noise, and THETA_REF if held at balance\n"
    "#  tilt [sec]                rock the robot forward/back: finds the IMU axes and signs\n"
    "#  cal                       redo gyro bias, robot still\n"
    "#  zero                      zero the encoder count\n"
    "#  tpr <revs>                after 'zero' and turning the left wheel <revs> turns: counts per rev\n"
    "#  rad <meters>              after 'zero' and rolling <meters>: wheel radius (needs TICKS_PER_REV)\n"
    "#  m <l> <r>                 drive motors, -1..1 (stops after 2 s, resend to keep going)\n"
    "#  spin <duty> [V]           3 s at duty, wheels in the air: left wheel speed, and ke if battery volts V given\n"
    "#  deadband                  ramp the left motor, report the duty where the wheel starts to turn\n"
    "#  i2c                       scan the bus, identify the ToF sensor\n"
    "#  loop                      loop time stats (and reset them)\n"
    "#  run                       start balancing once held upright and still. 'stop' or any key stops it\n"
    "#  tune                      balance and improve the gains, about 10 min. Stop any time, the best are saved\n"
    "#  preset old|new            all settings as before the drift fix, or the current ones\n"
    "#  defaults                  forget tuned gains\n"
    "#  stop                      motors off\n"
    "#  set k a b c d | tau s | ki x | trim x | yaw x | ref x | maxtilt x | db x | dbr x | ramp x\n"
    "#                            change a value without reflashing");
}

static void cmdGet() {
  const float* k = lqrGains();
  Console.printf("# mode=%s imu_whoami=0x%02X\n", modeName(mode), imuWhoAmI());
  Console.printf("# K = %.4f %.4f %.4f %.4f\n", k[0], k[1], k[2], k[3]);
  Console.printf("# tau=%.3f ki=%.3f trim=%.4f ramp=%.3f yaw=%.2f ref.theta=%.4f maxtilt=%.3f deadband=%.3f\n",
                imuTau(), imuBiasKi(), trim.rate, motorsDeadbandRamp(), yawGain, ref.theta, maxTilt, motorsDeadband());
  Console.printf("# preset=%s right deadband=%.3f\n", oldPreset ? "old" : "new", motorsRightDeadband());
  Console.printf("# WHEEL_RADIUS=%.5f TICKS_PER_REV=%.2f LOOP_HZ=%.0f\n", WHEEL_RADIUS, TICKS_PER_REV, LOOP_HZ);
  Console.printf("# MOTOR_SIGN L/R=%+.0f/%+.0f ENC_L_SIGN=%+.0f\n",
                MOTOR_L_SIGN, MOTOR_R_SIGN, ENC_L_SIGN);
  Console.printf("# IMU: fwd axis %d, up axis %d (sign %+.0f), gyro axis %d, IMU_SIGN %+.0f, IMU_GYRO_SIGN %+.0f\n",
                IMU_ACC_FWD_AXIS, IMU_ACC_UP_AXIS, IMU_ACC_UP_SIGN, IMU_GYRO_AXIS, IMU_SIGN, IMU_GYRO_SIGN);
  Console.printf("# gyro bias (rad/s) = %.5f %.5f %.5f\n", imuGyroBias(0), imuGyroBias(1), imuGyroBias(2));
}

static void cmdStat(float sec) {
  stopAll();
  Console.printf("# stat: keep the robot still for %.1f s (hold it at its balance point to get THETA_REF)\n", sec);
  double sum[6] = {0}, sq[6] = {0}, angSum = 0;
  int n = 0;
  sampleFor(sec, [&](const ImuRaw& r) {
    for (int k = 0; k < 6; k++) {
      double v = k < 3 ? r.a[k] : r.g[k - 3] * RAD2DEG;
      sum[k] += v;
      sq[k] += v * v;
    }
    angSum += imuAccelAngle(r);
    n++;
  });
  if (n < 10) { Console.println("# stat: IMU not answering"); return; }
  const char* names[6] = {"ax_g", "ay_g", "az_g", "gx_dps", "gy_dps", "gz_dps"};
  for (int k = 0; k < 6; k++) {
    double mean = sum[k] / n;
    double sd = sqrt(max(0.0, sq[k] / n - mean * mean));
    Console.printf("# %-7s mean %+9.4f  std %.4f\n", names[k], mean, sd);
  }
  double mag = sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]) / n;
  Console.printf("# |accel| = %.3f g (should be about 1.00)\n", mag);
  Console.printf("# gyro bias used in the filter (rad/s): %.5f %.5f %.5f\n",
                imuGyroBias(0), imuGyroBias(1), imuGyroBias(2));
  Console.printf("# accel angle mean = %.4f rad (%.2f deg), n=%d\n", angSum / n, angSum / n * RAD2DEG, n);
  Console.printf("# -> if the robot was balanced by hand: THETA_REF = %.4f   (or: set ref %.4f)\n",
                angSum / n, angSum / n);
  blocked = true;
}

static void cmdTilt(float sec) {
  stopAll();
  Console.printf("# tilt: rock the robot forward and back about its wheel axle for %.0f s, a big slow swing\n", sec);
  float mn[6], mx[6];
  for (int k = 0; k < 6; k++) { mn[k] = 1e9f; mx[k] = -1e9f; }
  double cross[3] = {0}, gg[3] = {0}, rr = 0;
  float prevAng = 0;
  int cnt = 0;
  bool first = true;
  sampleFor(sec, [&](const ImuRaw& r) {
    for (int k = 0; k < 3; k++) {
      mn[k] = min(mn[k], r.a[k]);
      mx[k] = max(mx[k], r.a[k]);
      float g = (r.g[k] - imuGyroBias(k)) * RAD2DEG;
      mn[3 + k] = min(mn[3 + k], g);
      mx[3 + k] = max(mx[3 + k], g);
    }
    if (++cnt % 10 == 0) {   // every 50 ms: accel angle rate vs each gyro axis
      float ang = imuAccelAngle(r);
      if (!first) {
        float d = ang - prevAng;
        if (d > PI) d -= 2 * PI;
        if (d < -PI) d += 2 * PI;
        float rate = d / 0.05f;
        for (int k = 0; k < 3; k++) {
          float g = r.g[k] - imuGyroBias(k);
          cross[k] += g * rate;
          gg[k] += g * g;
        }
        rr += rate * rate;
      }
      prevAng = ang;
      first = false;
    }
  });
  const char* names[6] = {"ax_g", "ay_g", "az_g", "gx_dps", "gy_dps", "gz_dps"};
  for (int k = 0; k < 6; k++) Console.printf("# %-7s min %+9.3f  max %+9.3f  range %.3f\n", names[k], mn[k], mx[k], mx[k] - mn[k]);
  Console.println("# Accelerometer: the two axes with the biggest range are the tilt plane.");
  Console.println("#   IMU_ACC_FWD_AXIS = the one that reads about 0 when upright, IMU_ACC_UP_AXIS = the one that reads +-1 g.");
  int best = 0;
  double bestC = 0;
  for (int k = 0; k < 3; k++) {
    double c = (gg[k] > 0 && rr > 0) ? cross[k] / sqrt(gg[k] * rr) : 0;
    Console.printf("# gyro axis %d: correlation with accel-angle rate = %+.3f\n", k, c);
    if (fabs(c) > fabs(bestC)) { best = k; bestC = c; }
  }
  Console.printf("# -> IMU_GYRO_AXIS = %d, IMU_GYRO_SIGN = %+.0f   (with the accel axes currently in config.h;\n"
                "#    if correlation is below 0.8, the accel axes or the rocking were wrong)\n",
                best, (bestC >= 0 ? 1.0 : -1.0) * IMU_SIGN);
  Console.println("# Then IMU_SIGN: lean the robot forward and run 's imu'; theta must go positive.");
  blocked = true;
}

static void cmdTpr(float revs) {
  if (revs <= 0) { Console.println("# usage: tpr <revs>"); return; }
  int32_t r = encoderRawL();
  Console.printf("# left wheel: raw count %ld -> counts per rev %.2f\n", (long)r, fabsf((float)r) / revs);
  Console.println("# Repeat and average.");
}

static void cmdRad(float meters) {
  if (meters <= 0 || TICKS_PER_REV <= 0) { Console.println("# usage: rad <meters>, and set TICKS_PER_REV first"); return; }
  float r = fabsf((float)encoderRawL()) / TICKS_PER_REV;
  Console.printf("# left wheel turns %.3f\n", r);
  if (r > 0.01f) Console.printf("# radius = %.5f m\n", meters / (2 * PI * r));
}

static void cmdManual(float l, float r) {
  manualL = constrain(l, -1.0f, 1.0f);
  manualR = constrain(r, -1.0f, 1.0f);
  manualDeadlineMs = millis() + 2000;
  mode = Mode::MANUAL;
  Console.printf("# manual L=%.2f R=%.2f (positive should roll the robot forward)\n", manualL, manualR);
}

static void cmdSpin(float duty, float volts) {
  duty = constrain(duty, -1.0f, 1.0f);
  stopAll();
  float savedDb = motorsDeadband();
  motorsSetDeadband(0);   // raw duty, no deadband mapping
  Console.printf("# spin: duty %.2f for 3 s. Wheels must be off the ground.\n", duty);
  Console.println("#t_ms,ticks_per_s_L   (sign applied)");
  encodersZero();
  int32_t pr = 0;
  uint32_t t0 = millis(), prevT = t0;
  motorsSet(duty, duty);
  double accR = 0;
  int accN = 0;
  while (millis() - t0 < 3000) {
    if (!waitMs(100)) {
      motorsSetDeadband(savedDb);
      blocked = true;
      return;
    }
    uint32_t now = millis();
    int32_t r = encoderRawL();
    float dt = (now - prevT) * 1e-3f;
    float rr = ENC_L_SIGN * (r - pr) / dt;
    Console.printf("%lu,%.1f\n", (unsigned long)(now - t0), rr);
    if (now - t0 > 2000) { accR += rr; accN++; }
    pr = r; prevT = now;
  }
  motorsStop();
  motorsSetDeadband(savedDb);
  if (accN == 0) { blocked = true; return; }
  float tr = accR / accN;
  Console.printf("# steady speed (last 1 s): L %.1f ticks/s\n", tr);
  float sgn = duty >= 0 ? 1.0f : -1.0f;
  if (tr * sgn < 0) Console.println("# L counts the wrong way: if the wheel turned forward flip ENC_L_SIGN, otherwise flip MOTOR_L_SIGN");
  if (fabsf(tr) < 1) Console.println("# the left wheel did not move: duty too low (deadband), motor wiring, or encoder wiring");
  if (TICKS_PER_REV > 0) {
    float wr = tr / TICKS_PER_REV * 2 * PI;
    Console.printf("# wheel speed: L %.2f rad/s (%.2f rev/s)\n", wr, wr / (2 * PI));
    if (volts > 0 && duty != 0) {
      float w = fabsf(wr);
      if (w > 0.1f) Console.printf("# ke estimate = V*duty/w = %.5f V s/rad at the wheel (upper bound: ignores the no-load current drop)\n",
                                  volts * fabsf(duty) / w);
    }
  } else {
    Console.println("# set TICKS_PER_REV to get rad/s");
  }
  blocked = true;
}

// duty where the left wheel starts, -1 if it never did, -2 if stopped by the user
static float rampLeft() {
  encodersZero();
  for (float d = 0; d <= 0.7f; d += 0.005f) {
    motorsSet(d, 0);
    if (!waitMs(60)) return -2;
    if (abs(encoderRawL()) >= 4) { motorsStop(); return d; }
  }
  motorsStop();
  return -1;
}

static void cmdDeadband() {
  stopAll();
  float saved = motorsDeadband();
  motorsSetDeadband(0);
  Console.println("# deadband: wheels in the air. Ramping the left motor (the right has no working encoder).");
  float r = rampLeft();
  motorsSetDeadband(saved);
  if (r <= -2) { blocked = true; return; }
  if (r < 0) Console.println("# the left wheel never moved: check wiring and the encoder");
  else Console.printf("# starts to turn at duty L=%.3f -> MOTOR_DEADBAND about %.3f\n", r, r);
  Console.println("# Wheels in the air move at lower duty than on the ground, so run it again on the floor if you can.");
  blocked = true;
}

static bool probe(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

static int readRegs(uint8_t addr, uint16_t reg, bool reg16, uint8_t bytes) {
  Wire.beginTransmission(addr);
  if (reg16) Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)(reg & 0xFF));
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom((int)addr, (int)bytes) != bytes) return -1;
  int v = 0;
  for (uint8_t i = 0; i < bytes; i++) v = (v << 8) | Wire.read();
  return v;
}

static void cmdI2c() {
  stopAll();
  Console.println("# i2c scan:");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    if (!probe(a)) continue;
    found++;
    Console.printf("#  0x%02X", a);
    if (a == 0x68 || a == 0x69) Console.print("  MPU6050 / IMU");
    if (a == 0x29) {
      int l0 = readRegs(a, 0xC0, false, 1);        // VL53L0X model id
      int l1 = readRegs(a, 0x010F, true, 2);       // VL53L1X / VL53L4CD model id
      int l6 = readRegs(a, 0x0000, true, 1);       // VL6180X model id
      if (l0 == 0xEE) Console.print("  VL53L0X ToF");
      else if (l1 == 0xEACC) Console.print("  VL53L1X ToF");
      else if (l1 == 0xEBAA) Console.print("  VL53L4CD ToF");
      else if (l6 == 0xB4) Console.print("  VL6180X ToF");
      else Console.printf("  unknown at 0x29 (L0X id %d, L1X id %d, 6180 id %d), probably a ToF", l0, l1, l6);
    }
    Console.println();
  }
  if (!found) Console.println("#  nothing answered: check SDA/SCL wiring and pull-ups");
  Console.println("# Write the ToF part number from the chip/board in measurements.md.");
  blocked = true;
}

static void cmdLoop() {
  float budget = 1e6f / LOOP_HZ;
  if (loopStats.n == 0) { Console.println("# loop: no samples yet"); return; }
  Console.printf("# loop body: min %lu us, avg %.0f us, max %lu us over %lu passes; budget %.0f us\n",
                (unsigned long)loopStats.minUs, (double)loopStats.sumUs / loopStats.n,
                (unsigned long)loopStats.maxUs, (unsigned long)loopStats.n, budget);
  Console.printf("# missed ticks: %lu   (nonzero: lower LOOP_HZ, or lower the stream rate, serial output costs time)\n",
                (unsigned long)loopStats.overruns);
  loopStats = LoopStats();
}

static void cmdSet(char* name, char* first, char** save) {
  if (!name) { Console.println("# usage: set k a b c d | tau s | ki x | trim x | yaw x | ref x | maxtilt x | db x | dbr x | ramp x"); return; }
  if (!strcmp(name, "k")) {
    float k[4];
    for (int i = 0; i < 4; i++) {
      char* t = (i == 0) ? first : strtok_r(nullptr, " ,	", save);
      if (!t) { Console.println("# usage: set k a b c d"); return; }
      k[i] = atof(t);
    }
    lqrSetGains(k);
    Console.printf("# K = %.4f %.4f %.4f %.4f\n", k[0], k[1], k[2], k[3]);
    return;
  }
  if (!first) { Console.println("# missing value"); return; }
  float v = atof(first);
  if (!strcmp(name, "tau")) { imuSetTau(v); Console.printf("# tau = %.3f s\n", imuTau()); }
  else if (!strcmp(name, "ki")) { imuSetBiasKi(v); Console.printf("# ki = %.3f\n", imuBiasKi()); }
  else if (!strcmp(name, "trim")) { trim.rate = constrain(v, 0.0f, 0.2f); Console.printf("# trim = %.4f\n", trim.rate); }
  else if (!strcmp(name, "yaw")) { yawGain = constrain(v, -1.0f, 1.0f); Console.printf("# yaw = %.2f\n", yawGain); }
  else if (!strcmp(name, "ramp")) { motorsSetDeadbandRamp(v); Console.printf("# ramp = %.3f\n", motorsDeadbandRamp()); }
  else if (!strcmp(name, "ref")) { ref.theta = v; Console.printf("# ref.theta = %.4f\n", ref.theta); }
  else if (!strcmp(name, "maxtilt")) { maxTilt = v; Console.printf("# maxtilt = %.3f\n", maxTilt); }
  else if (!strcmp(name, "dbr")) { motorsSetRightDeadband(v); Console.printf("# right deadband = %.3f\n", motorsRightDeadband()); }
  else if (!strcmp(name, "db")) { motorsSetDeadband(v); Console.printf("# deadband = %.3f\n", motorsDeadband()); }
  else Console.println("# unknown name");
}

// "old" = how the robot behaved before the drift fix, to record a baseline
static void cmdPreset(const char* name) {
  oldPreset = name && !strcmp(name, "old");
  imuSetTau(oldPreset ? 0.25f : TILT_TAU);
  imuSetBiasKi(oldPreset ? 0 : TILT_BIAS_KI);
  trim.rate = oldPreset ? 0 : TRIM_RATE;
  motorsSetDeadbandRamp(oldPreset ? 0 : DEADBAND_RAMP);
  float k[4];
  if (oldPreset || !gainStoreLoad(k)) memcpy(k, oldPreset ? LQR_K_OLD : LQR_K, sizeof(k));
  lqrSetGains(k);
  cmdGet();
}

static void cmdRun(bool tune) {
  if (!imuAvailable) { Console.println("# refusing to run: IMU not available"); return; }
  stopAll();
  if (tune && oldPreset) { Console.println("# tune needs 'preset new' first"); return; }
  cmdGet();
  encodersZero();
  trim.reset();
  gate.reset();
  uLast = 0;
  if (tune) tuner.begin(lqrGains(), LQR_K);
  mode = Mode::RUN;
  Console.printf("# RUN: balancing about theta = %.4f rad. Hold it upright and still until it drives. Any key stops it.\n", ref.theta);
  stream = StreamKind::CTL;
  streamPeriodMs = 20;
  runStream = true;
  printHeader();
  blocked = true;
}

static void handle(char* cmd) {
  char* save = nullptr;
  char* c = strtok_r(cmd, " ,\t", &save);
  if (!c) { stopAll(); return; }
  char* a1 = strtok_r(nullptr, " ,\t", &save);
  char* a2 = strtok_r(nullptr, " ,\t", &save);
  float f1 = a1 ? atof(a1) : 0, f2 = a2 ? atof(a2) : 0;

  if (!strcmp(c, "help") || !strcmp(c, "?")) cmdHelp();
  else if (!strcmp(c, "get")) cmdGet();
  else if (!strcmp(c, "s")) {
    if (!a1 || !strcmp(a1, "off")) stream = StreamKind::OFF;
    else if (!strcmp(a1, "raw")) stream = StreamKind::RAW;
    else if (!strcmp(a1, "imu")) stream = StreamKind::IMU;
    else if (!strcmp(a1, "enc")) stream = StreamKind::ENC;
    else if (!strcmp(a1, "ctl")) stream = StreamKind::CTL;
    else if (!strcmp(a1, "tof")) stream = StreamKind::TOF;
    else { Console.println("# usage: s raw|imu|enc|ctl|tof|off [hz]"); return; }
    streamPeriodMs = (a2 && f2 >= 1) ? (uint32_t)(1000.0f / f2) : 50;
    printHeader();
  }
  else if (!strcmp(c, "stat")) cmdStat(a1 && f1 > 0 ? f1 : 3);
  else if (!strcmp(c, "tilt")) cmdTilt(a1 && f1 > 0 ? f1 : 8);
  else if (!strcmp(c, "cal")) {
    stopAll();
    Console.println("# cal: keep still");
    if (!imuCalibrate()) Console.println("# WARNING: it was moving, try again");
    Console.printf("# gyro bias (rad/s) = %.5f %.5f %.5f\n", imuGyroBias(0), imuGyroBias(1), imuGyroBias(2));
    blocked = true;
  }
  else if (!strcmp(c, "zero")) { encodersZero(); Console.println("# encoder zeroed"); }
  else if (!strcmp(c, "tpr")) cmdTpr(f1);
  else if (!strcmp(c, "rad")) cmdRad(f1);
  else if (!strcmp(c, "m")) cmdManual(f1, a2 ? f2 : f1);
  else if (!strcmp(c, "spin")) cmdSpin(a1 ? f1 : 0.5f, f2);
  else if (!strcmp(c, "deadband")) cmdDeadband();
  else if (!strcmp(c, "i2c")) cmdI2c();
  else if (!strcmp(c, "loop")) cmdLoop();
  else if (!strcmp(c, "run")) cmdRun(false);
  else if (!strcmp(c, "tune")) cmdRun(true);
  else if (!strcmp(c, "preset")) cmdPreset(a1);
  else if (!strcmp(c, "defaults")) {
    stopAll();
    gainStoreClear();
    cmdPreset("new");
    blocked = true;
  }
  else if (!strcmp(c, "stop")) { stopAll(); Console.println("# stopped"); }
  else if (!strcmp(c, "set")) cmdSet(a1, a2, &save);
  else Console.println("# unknown command, type help");
}

// ---------- public ----------

void diagInit(bool imuOk) {
  imuAvailable = imuOk;
  if (!imuOk) Console.println("# WARNING: MPU6050 did not answer at 0x68. Check wiring, then 'i2c'. RUN is disabled.");
  else Console.printf("# IMU ok (WHO_AM_I 0x%02X), gyro bias %.5f %.5f %.5f rad/s\n",
                     imuWhoAmI(), imuGyroBias(0), imuGyroBias(1), imuGyroBias(2));
  if (WHEEL_RADIUS <= 0 || TICKS_PER_REV <= 0)
    Console.println("# NOTE: WHEEL_RADIUS / TICKS_PER_REV not set, so pos and vel read 0.");
  if (imuOk && !imuCalibrationOk())
    Console.println("# WARNING: the robot was moving during calibration. Hold it still and type cal.");
  const float* k = lqrGains();
  if (memcmp(k, LQR_K, sizeof(LQR_K)) != 0) Console.println("# using tuned gains saved on the robot ('defaults' clears them)");
  if (k[0] == 0 && k[1] == 0 && k[2] == 0 && k[3] == 0)
    Console.println("# NOTE: LQR gains are all 0. Use 'set k a b c d' or edit src/control/lqr_gains.h.");
  Console.println("# Ready. Type help.");
}

void diagPoll() {
  if (wirelessLostClient() && mode != Mode::IDLE) {
    stopAll();
    Console.println("# stopped: WiFi console disconnected");
  }
  while (Console.available()) {
    char ch = Console.read();
    if (ch == '\r' || ch == '\n') {
      if (lineLen > 0) {
        line[lineLen] = 0;
        lineLen = 0;
        handle(line);
      }
      continue;
    }
    // any key while the robot is under power stops it, before the line is even finished
    if (mode != Mode::IDLE && lineLen == 0) {
      stopAll();
      Console.println("# stopped by key press");
    }
    if (lineLen < sizeof(line) - 1) line[lineLen++] = ch;
  }
}

void diagTelemetry(uint32_t loopUs) {
  if (stream == StreamKind::OFF) return;
  uint32_t now = millis();
  if (now - streamLastMs < streamPeriodMs) return;
  streamLastMs = now;
  switch (stream) {
    case StreamKind::RAW: {
      const ImuRaw& r = imuLastRaw();
      Console.printf("%lu,%.4f,%.4f,%.4f,%.3f,%.3f,%.3f\n", (unsigned long)now,
                    r.a[0], r.a[1], r.a[2], r.g[0] * RAD2DEG, r.g[1] * RAD2DEG, r.g[2] * RAD2DEG);
      break;
    }
    case StreamKind::IMU:
      Console.printf("%lu,%.3f,%.4f,%.4f,%.3f\n", (unsigned long)now,
                    x.theta * RAD2DEG, x.theta, x.omega, imuAccelAngle(imuLastRaw()) * RAD2DEG);
      break;
    case StreamKind::ENC:
      Console.printf("%lu,%ld,%.4f,%.4f\n", (unsigned long)now,
                    (long)encoderRawL(), x.pos, x.vel);
      break;
    case StreamKind::CTL:
      Console.printf("%lu,%.4f,%.4f,%.4f,%.4f,%.4f,%s,%lu,%.4f,%.4f,%.3f,%.2f\n", (unsigned long)now,
                    x.theta, x.omega, x.pos, x.vel, uLast, modeName(mode), (unsigned long)loopUs,
                    trim.value, imuLearnedBias(), imuYawRate(), tuner.posRef());
      break;
    case StreamKind::TOF:
      Console.printf("%lu,%.3f\n", (unsigned long)now, tofDistance());
      break;
    default: break;
  }
}

void diagTuneEvent(AutoTune::Event e) {
  using Event = AutoTune::Event;
  if (e == Event::NONE) return;
  const float* k = tuner.best();
  const char* what = e == Event::KEPT ? "better, kept" : e == Event::REJECTED ? "no clear win"
                   : e == Event::UNSTABLE ? "too wobbly, back to the best gains"
                   : e == Event::FINISHED ? "finished, still balancing. Any key stops and saves"
                                          : "gave up, the robot wobbles too much to compare gains";
  Console.printf("# tune %d: %s (cost %.2f vs %.2f) K = %.3f %.3f %.3f %.3f\n",
                 tuner.trials(), what, tuner.candidateCost(), tuner.bestCost(), k[0], k[1], k[2], k[3]);
}

bool diagConsumeBlocked() {
  bool b = blocked;
  blocked = false;
  return b;
}
