// ============================================================================
// AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
// Not written by Ari. See AI_GENERATED.md at the repo root.
// ============================================================================
#include "ai_generated/ai_tools.h"
#include "common/config.h"
#include "control/lqr.h"
#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

enum CtrlMode : uint8_t { MODE_LQR = 0, MODE_PID = 1, MODE_OFF = 2 };

static CtrlMode mode = MODE_LQR;
static bool logging = false;
static bool markPending = false;
static uint16_t logEvery = 2;      // 200 Hz loop / 2 = 100 Hz log
static uint16_t loopCount = 0;
static uint32_t droppedLines = 0;
static uint32_t logStartMs = 0;

// PID baseline, cascaded: outer loop turns position and speed error into a
// lean target, inner PID drives tilt to that target. Signs follow the LQR
// (u = -K x with K = [-, -, -, -]): leaning forward (theta > 0) gives u > 0.
// Starting gains are guesses scaled to the placeholder LQR K; tune them live
// with the "pid" command.
static float kp = 12.0f;     // command per rad of tilt error
static float ki = 0.0f;      // command per rad*s
static float kd = 1.3f;      // command per rad/s
static float kpos = 0.08f;   // rad of lean target per m of position error
static float kvel = 0.14f;   // rad of lean target per m/s of speed error
static const float MAX_LEAN_TARGET = 0.10f;  // rad
static const float MAX_INTEGRAL = 0.5f;      // rad*s, anti-windup
static float integral = 0.0f;

static char cmdBuf[64];
static uint8_t cmdLen = 0;

static void printHelp() {
  Serial.println(F("# commands: start | stop | mark | mode lqr|pid|off | "
                   "pid kp ki kd kpos kvel | rate N | status | help"));
}

static void printStatus() {
  Serial.printf("# mode=%s log=%s rate=%u (every %u loops) dropped=%lu\n",
                mode == MODE_LQR ? "lqr" : mode == MODE_PID ? "pid" : "off",
                logging ? "on" : "off", (unsigned)(LOOP_HZ / logEvery),
                (unsigned)logEvery, (unsigned long)droppedLines);
  Serial.printf("# pid kp=%.4f ki=%.4f kd=%.4f kpos=%.4f kvel=%.4f\n",
                kp, ki, kd, kpos, kvel);
}

static void handleCommand(char* line) {
  char* cmd = strtok(line, " \t");
  if (!cmd) return;
  if (!strcmp(cmd, "start")) {
    logging = true;
    loopCount = 0;
    logStartMs = millis();
    Serial.println(F("H,t_ms,mode,pos_m,vel_mps,theta_rad,omega_radps,u,mark,tripped"));
  } else if (!strcmp(cmd, "stop")) {
    logging = false;
    Serial.println(F("# log stopped"));
  } else if (!strcmp(cmd, "mark")) {
    markPending = true;
  } else if (!strcmp(cmd, "mode")) {
    char* m = strtok(nullptr, " \t");
    if (m && !strcmp(m, "lqr")) mode = MODE_LQR;
    else if (m && !strcmp(m, "pid")) mode = MODE_PID;
    else if (m && !strcmp(m, "off")) mode = MODE_OFF;
    integral = 0.0f;
    printStatus();
  } else if (!strcmp(cmd, "pid")) {
    float v[5];
    int n = 0;
    for (char* t = strtok(nullptr, " \t"); t && n < 5; t = strtok(nullptr, " \t")) {
      v[n++] = atof(t);
    }
    if (n == 5) {
      kp = v[0]; ki = v[1]; kd = v[2]; kpos = v[3]; kvel = v[4];
      integral = 0.0f;
    } else {
      Serial.println(F("# usage: pid kp ki kd kpos kvel"));
    }
    printStatus();
  } else if (!strcmp(cmd, "rate")) {
    char* t = strtok(nullptr, " \t");
    int n = t ? atoi(t) : 0;
    if (n >= 1 && n <= 200) logEvery = (uint16_t)n;
    printStatus();
  } else if (!strcmp(cmd, "status")) {
    printStatus();
  } else {
    printHelp();
  }
}

static void pollSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      cmdBuf[cmdLen] = '\0';
      if (cmdLen > 0) handleCommand(cmdBuf);
      cmdLen = 0;
    } else if (cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = c;
    }
  }
}

static float pidControl(const State& x, const State& ref) {
  float leanTarget = -(kpos * (x.pos - ref.pos) + kvel * (x.vel - ref.vel));
  leanTarget = constrain(leanTarget, -MAX_LEAN_TARGET, MAX_LEAN_TARGET);
  float err = (x.theta - ref.theta) - leanTarget;
  integral = constrain(integral + err * DT, -MAX_INTEGRAL, MAX_INTEGRAL);
  float u = kp * err + ki * integral + kd * (x.omega - ref.omega);
  return constrain(u, -1.0f, 1.0f);
}

void aiToolsInit() {
  Serial.println(F("# mipRobot AI tools ready (AI-generated module)"));
  printHelp();
  printStatus();
}

float aiControl(const State& x, const State& ref) {
  switch (mode) {
    case MODE_PID: return pidControl(x, ref);
    case MODE_OFF: return 0.0f;
    default:       return lqrControl(x, ref);
  }
}

void aiToolsLog(const State& x, float u, bool tripped) {
  pollSerial();
  if (tripped) integral = 0.0f;
  if (!logging) return;
  if (++loopCount < logEvery) return;
  loopCount = 0;

  char line[112];
  int n = snprintf(line, sizeof(line), "D,%lu,%u,%.4f,%.4f,%.5f,%.4f,%.3f,%u,%u\n",
                   (unsigned long)(millis() - logStartMs), (unsigned)mode,
                   x.pos, x.vel, x.theta, x.omega, u,
                   markPending ? 1u : 0u, tripped ? 1u : 0u);
  if (n <= 0 || n >= (int)sizeof(line)) return;
  // Never block the control loop: drop the line if the UART buffer is full.
  if (Serial.availableForWrite() < n) {
    droppedLines++;
    return;
  }
  Serial.write((const uint8_t*)line, n);
  markPending = false;
}
