// ============================================================================
// AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
// Not written by Ari. Bring-up and measurement firmware for the MiP robot.
// ============================================================================
//
// Upload, open the serial monitor at 115200, then type one letter + Enter:
//   s  I2C scan (finds the MPU6050 at 0x68 and the ToF sensor's address)
//   e  stream raw left encoder count at 10 Hz (TICKS_PER_REV, ENC_L_SIGN)
//   z  zero the encoder count
//      (the right encoder is faulty, so only the left one is read)
//   i  stream all six IMU axes + two accel tilt angles at 10 Hz (tilt axis,
//      IMU_SIGN, balance angle offset)
//   g  gyro bias and noise at rest over 2 s (keep the robot still)
//   t  time one 14-byte IMU read over I2C (loop budget at 200 Hz = 5000 us)
//   m  motor direction test, WHEELS OFF THE GROUND: left +25% 1 s, then
//      right +25% 1 s, with left encoder delta (MOTOR_*_SIGN, ENC_L_SIGN)
//   d  deadband sweep, WHEELS OFF THE GROUND: ramps the left motor until its
//      encoder moves and prints the starting duty
//   f  full speed test, WHEELS OFF THE GROUND: left motor at 100% for 3 s,
//      prints wheel speed in rad/s (for ke)
//   c  constant spin, WHEELS OFF THE GROUND: both wheels forward at 35% until
//      you press any key (x, space, ...)
//   r  distance sensor test, 2 s: prints output voltage (min/avg/max), the
//      distance and PASS/FAIL. Put a flat card at a known distance first
//   x  stop streaming and stop motors
//
// STOPPING: any key + Enter stops a running motor test (m d f c), and so does
// losing the console connection. c also stops by itself after 10 s.
//
// Every stream line starts with a letter tag so the PC logger can save it.
#include <Arduino.h>
#include <Wire.h>
#include "common/config.h"
#include "sensors/tof.h"
#include "net/wireless.h"

static const uint8_t MPU_ADDR = 0x68;
static const float GYRO_LSB_PER_DPS = 65.5f;    // matches Ari's 0x1B = 0x08 (+-500 dps)
static const float ACCEL_LSB_PER_G = 16384.0f;  // matches 0x1C = 0x00 (+-2 g)
static const uint32_t PWM_MAX = (1u << PWM_BITS) - 1;

static const int8_t QUAD[16] = {0, +1, -1, 0, -1, 0, 0, +1, +1, 0, 0, -1, 0, -1, +1, 0};
static volatile int32_t countL = 0;
static volatile uint8_t prevL = 0;

static char streamMode = 'x';
static uint32_t lastStreamMs = 0;
static bool spinning = false;
static const float SPIN_DUTY = 0.35f;
static const uint32_t SPIN_MAX_MS = 10000;  // no power switch: never spin forever
static uint32_t spinStartMs = 0;
static bool aborted = false;

void IRAM_ATTR isrL() {
  uint8_t now = (digitalRead(PIN_ENC_L_A) << 1) | digitalRead(PIN_ENC_L_B);
  countL += QUAD[(prevL << 2) | now];
  prevL = now;
}

static int32_t readCount(volatile int32_t& c) {
  noInterrupts();
  int32_t v = c;
  interrupts();
  return v;
}

// --- PWM, works on ESP32 Arduino core 2.x and 3.x ---------------------------
static void pwmSetup() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_MOTOR_L_PWM, PWM_FREQ_HZ, PWM_BITS);
  ledcAttach(PIN_MOTOR_R_PWM, PWM_FREQ_HZ, PWM_BITS);
#else
  ledcSetup(0, PWM_FREQ_HZ, PWM_BITS);
  ledcSetup(1, PWM_FREQ_HZ, PWM_BITS);
  ledcAttachPin(PIN_MOTOR_L_PWM, 0);
  ledcAttachPin(PIN_MOTOR_R_PWM, 1);
#endif
}
static void pwmWrite(int pin, uint32_t duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(pin, duty);
#else
  ledcWrite(pin == PIN_MOTOR_L_PWM ? 0 : 1, duty);
#endif
}

// Raw command, no MOTOR_*_SIGN applied, so the test shows the wiring as is.
static void motorRaw(bool left, float v) {
  int pwm = left ? PIN_MOTOR_L_PWM : PIN_MOTOR_R_PWM;
  int in1 = left ? PIN_MOTOR_L_IN1 : PIN_MOTOR_R_IN1;
  int in2 = left ? PIN_MOTOR_L_IN2 : PIN_MOTOR_R_IN2;
  v = constrain(v, -1.0f, 1.0f);
  digitalWrite(in1, v > 0);
  digitalWrite(in2, v < 0);
  pwmWrite(pwm, (uint32_t)(fabsf(v) * PWM_MAX));
}
static void motorsOff() { motorRaw(true, 0); motorRaw(false, 0); }

// Stops the motors on any key (not Enter), a dropped console or a new upload.
static bool stopRequested() {
  while (Console.available()) {
    int c = Console.read();
    if (c != '\r' && c != '\n') aborted = true;
  }
  if (wirelessLostClient() || wirelessUpdating()) aborted = true;
  if (aborted) motorsOff();
  return aborted;
}
// delay() that watches for a stop. false = stopped, leave the motors off.
static bool waitMs(uint32_t ms) {
  uint32_t t0 = millis();
  while (!stopRequested()) {
    if (millis() - t0 >= ms) return true;
    delay(5);
  }
  return false;
}

// --- IMU ---------------------------------------------------------------------
static void imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}
static int16_t be16(uint8_t hi, uint8_t lo) { return (int16_t)((hi << 8) | lo); }
static bool imuRead(float a[3], float g[3]) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, 14) != 14) return false;
  uint8_t b[14];
  for (int i = 0; i < 14; i++) b[i] = Wire.read();  // read in order, then combine
  for (int k = 0; k < 3; k++) a[k] = be16(b[2 * k], b[2 * k + 1]) / ACCEL_LSB_PER_G;
  for (int k = 0; k < 3; k++) g[k] = be16(b[8 + 2 * k], b[9 + 2 * k]) / GYRO_LSB_PER_DPS * (PI / 180.0f);
  return true;
}

// --- tests -------------------------------------------------------------------
static void i2cScan() {
  Console.println("# I2C scan");
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) Console.printf("S,0x%02X\n", addr);
  }
  Console.println("# scan done (MPU6050 = 0x68 or 0x69; VL53L0X/VL53L1X = 0x29)");
}

static void gyroStats() {
  Console.println("# gyro at rest, 2 s, keep still");
  const int N = 1000;
  double s[3] = {0, 0, 0}, s2[3] = {0, 0, 0};
  int n = 0;
  float a[3], g[3];
  for (int i = 0; i < N; i++) {
    if (imuRead(a, g)) {
      for (int k = 0; k < 3; k++) { s[k] += g[k]; s2[k] += g[k] * g[k]; }
      n++;
    }
    delay(2);
  }
  if (!n) { Console.println("# IMU read failed"); return; }
  for (int k = 0; k < 3; k++) {
    double mean = s[k] / n, sd = sqrt(fmax(0.0, s2[k] / n - mean * mean));
    Console.printf("G,%c,bias_radps=%.5f,noise_sd_radps=%.5f\n", "xyz"[k], mean, sd);
  }
}

static void imuTiming() {
  float a[3], g[3];
  const int N = 1000;
  int ok = 0;
  uint32_t t0 = micros();
  for (int i = 0; i < N; i++) ok += imuRead(a, g);
  uint32_t dt = micros() - t0;
  Console.printf("T,imu_read_us=%.1f,ok=%d/%d,budget_us=%.0f\n",
                dt / (float)N, ok, N, 1e6f / LOOP_HZ);
}

// Runs the balancing firmware's own driver (src/sensors/tof.cpp).
static void rangeTest() {
  Console.println("# distance sensor test, 2 s, hold the target still");
  tofInit();
  uint32_t t0 = millis();
  while (millis() - t0 < 100) { tofUpdate(); delay(1); }  // fill the filter
  uint32_t sum = 0, n = 0;
  uint16_t lo = UINT16_MAX, hi = 0;
  t0 = millis();
  while (millis() - t0 < 2000) {
    tofUpdate();
    uint16_t mv = tofMillivolts();
    sum += mv;
    n++;
    lo = min(lo, mv);
    hi = max(hi, mv);
    delay(10);
  }
  uint32_t avg = sum / n;
  float d = tofDistance();
  Console.printf("R,min_mv=%u,avg_mv=%lu,max_mv=%u,dist_m=%.3f\n",
                lo, (unsigned long)avg, hi, d);
  if (avg < 100) Console.println("# FAIL: no signal, check 5 V, GND and Vo on D34");
  else if (avg > 3000) Console.println("# FAIL: voltage too high, unplug Vo and check the wiring");
  else if (hi - lo > 200) Console.println("# FAIL: unsteady, check ground and add 10 uF across the sensor supply");
  else if (d < 0) Console.println("# FAIL: out of range, put the target 10 to 80 cm away");
  else Console.println("# PASS");
}

static void motorTest() {
  Console.println("# motor test, wheels off the ground");
  for (int side = 0; side < 2; side++) {
    bool left = side == 0;
    int32_t r0 = readCount(countL);
    motorRaw(left, 0.25f);
    if (!waitMs(1000)) return;
    motorsOff();
    if (!waitMs(300)) return;
    if (!left) Console.println("M,right,+0.25,no encoder: check the direction by eye");
    else Console.printf("M,left,+0.25,dL=%ld\n", (long)(readCount(countL) - r0));
  }
  Console.println("# both wheels should spin the robot's forward way; flip MOTOR_*_SIGN if not");
}

static void deadbandSweep() {
  Console.println("# deadband sweep, left wheel only, wheels off the ground");
  for (int dir = 1; dir >= -1; dir -= 2) {
    int32_t c0 = readCount(countL);
    float found = -1;
    for (float v = 0.0f; v <= 0.6f; v += 0.01f) {
      motorRaw(true, dir * v);
      if (!waitMs(80)) return;
      if (abs(readCount(countL) - c0) > 4) { found = v; break; }
    }
    motorsOff();
    if (!waitMs(400)) return;
    Console.printf("D,left,dir=%+d,start_duty=%.2f\n", dir, found);
  }
}

static void fullSpeedTest() {
  Console.println("# left wheel at 100% for 3 s, wheels off the ground; meter the battery now");
  motorRaw(true, 1.0f);
  if (!waitMs(1000)) return;  // spin up
  int32_t c0 = readCount(countL);
  uint32_t t0 = micros();
  if (!waitMs(2000)) return;
  int32_t dc = readCount(countL) - c0;
  float secs = (micros() - t0) * 1e-6f;
  motorsOff();
  Console.printf("F,left,counts=%ld,w_radps=%.3f\n", (long)dc,
                fabsf((float)dc) / TICKS_PER_REV * 2.0f * PI / secs);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_MOTOR_L_IN1, OUTPUT);
  pinMode(PIN_MOTOR_L_IN2, OUTPUT);
  pinMode(PIN_MOTOR_R_IN1, OUTPUT);
  pinMode(PIN_MOTOR_R_IN2, OUTPUT);
  pinMode(PIN_MOTOR_STBY, OUTPUT);
  pwmSetup();
  motorsOff();
  digitalWrite(PIN_MOTOR_STBY, HIGH);

  // Encoder IR LED sink: no resistor on hand, so D14 at the weakest drive limits current
  pinMode(14, OUTPUT);
  gpio_set_drive_capability(GPIO_NUM_14, GPIO_DRIVE_CAP_0);
  digitalWrite(14, LOW);

  pinMode(PIN_ENC_L_A, INPUT_PULLDOWN);
  pinMode(PIN_ENC_L_B, INPUT_PULLDOWN);
  prevL = (digitalRead(PIN_ENC_L_A) << 1) | digitalRead(PIN_ENC_L_B);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_A), isrL, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_B), isrL, CHANGE);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);
  imuWrite(0x6B, 0x00);
  imuWrite(0x1A, 0x03);
  imuWrite(0x1B, 0x08);
  imuWrite(0x1C, 0x00);
  delay(100);

  Console.println("# mipRobot bring-up (AI-generated). Commands: s e z i g t m d f c r x");
  i2cScan();
  wirelessInit("bringup");
}

void loop() {
  if (wirelessUpdating()) {  // new firmware arriving: stay still
    spinning = false;
    streamMode = 'x';
    motorsOff();
    return;
  }
  if (wirelessLostClient()) {
    spinning = false;
    streamMode = 'x';
    motorsOff();
  }

  if (spinning && millis() - spinStartMs >= SPIN_MAX_MS) {
    spinning = false;
    motorsOff();
    Console.println("# spin timed out, motors off");
  }

  if (Console.available()) {
    char c = Console.read();
    aborted = false;
    if (spinning) {
      // any key cancels; the line ending left over from "c" + Enter does not
      if (c != '\r' && c != '\n') {
        spinning = false;
        motorsOff();
        Console.println("# spin cancelled, motors off");
      }
    } else switch (c) {
      case 's': i2cScan(); break;
      case 'w': {  // I2C wiring check: line levels, then scan with SDA/SCL as wired and swapped
        Wire.end();
        pinMode(PIN_I2C_SDA, INPUT_PULLDOWN);
        pinMode(PIN_I2C_SCL, INPUT_PULLDOWN);
        delay(10);
        Console.printf("W,sda_high=%d,scl_high=%d\n", digitalRead(PIN_I2C_SDA), digitalRead(PIN_I2C_SCL));
        for (int swapped = 0; swapped < 2; swapped++) {
          Wire.begin(swapped ? PIN_I2C_SCL : PIN_I2C_SDA, swapped ? PIN_I2C_SDA : PIN_I2C_SCL, 100000);
          int found = 0;
          for (uint8_t a = 1; a < 127; a++) {
            Wire.beginTransmission(a);
            if (Wire.endTransmission() == 0) { Console.printf("W,swapped=%d,found=0x%02X\n", swapped, a); found++; }
          }
          Console.printf("W,swapped=%d,devices=%d\n", swapped, found);
          Wire.end();
        }
        Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Wire.setClock(400000);
        break;
      }
      case 'e': streamMode = 'e'; Console.println("H,t_ms,countL"); break;
      case 'i': streamMode = 'i';
        Console.println("H,t_ms,ax_g,ay_g,az_g,gx_radps,gy_radps,gz_radps,atan2_ax_az,atan2_ay_az");
        break;
      case 'z': noInterrupts(); countL = 0; interrupts();
        Console.println("# count zeroed"); break;
      case 'g': streamMode = 'x'; gyroStats(); break;
      case 't': streamMode = 'x'; imuTiming(); break;
      case 'm': streamMode = 'x'; motorTest(); break;
      case 'd': streamMode = 'x'; deadbandSweep(); break;
      case 'f': streamMode = 'x'; fullSpeedTest(); break;
      case 'c': streamMode = 'x'; spinning = true; spinStartMs = millis();
        // MOTOR_*_SIGN applied so both wheels turn the robot's forward way
        motorRaw(true, MOTOR_L_SIGN * SPIN_DUTY);
        motorRaw(false, MOTOR_R_SIGN * SPIN_DUTY);
        Console.println("# spinning both wheels, press x (or any key) to stop");
        break;
      case 'r': streamMode = 'x'; rangeTest(); break;
      case 'x': streamMode = 'x'; motorsOff(); Console.println("# stopped"); break;
      default: break;
    }
    if (aborted) Console.println("# test stopped, motors off");
  }

  uint32_t now = millis();
  if (now - lastStreamMs < 100) return;
  lastStreamMs = now;
  if (streamMode == 'e') {
    Console.printf("E,%lu,%ld\n", (unsigned long)now, (long)readCount(countL));
  } else if (streamMode == 'i') {
    float a[3], g[3];
    if (imuRead(a, g)) {
      Console.printf("I,%lu,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", (unsigned long)now,
                    a[0], a[1], a[2], g[0], g[1], g[2], atan2f(a[0], a[2]), atan2f(a[1], a[2]));
    }
  }
}
