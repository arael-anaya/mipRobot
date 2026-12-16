// ============================================================================
// AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
// Not written by Ari. Bring-up and measurement firmware for the MiP robot.
// ============================================================================
//
// Upload, open the serial monitor at 115200, then type one letter + Enter:
//   s  I2C scan (finds the MPU6050 at 0x68 and the ToF sensor's address)
//   e  stream raw encoder counts L/R at 10 Hz (TICKS_PER_REV, ENC_*_SIGN)
//   z  zero both encoder counts
//   i  stream all six IMU axes + two accel tilt angles at 10 Hz (tilt axis,
//      IMU_SIGN, balance angle offset)
//   g  gyro bias and noise at rest over 2 s (keep the robot still)
//   t  time one 14-byte IMU read over I2C (loop budget at 200 Hz = 5000 us)
//   m  motor direction test, WHEELS OFF THE GROUND: left +25% 1 s, then
//      right +25% 1 s, with encoder deltas (MOTOR_*_SIGN, ENC_*_SIGN)
//   d  deadband sweep, WHEELS OFF THE GROUND: ramps each motor until its
//      encoder moves and prints the starting duty
//   f  full speed test, WHEELS OFF THE GROUND: right motor at 100% for 3 s,
//      prints wheel speed in rad/s (for ke)
//   x  stop streaming and stop motors
//
// Every stream line starts with a letter tag so the PC logger can save it.
#include <Arduino.h>
#include <Wire.h>
#include "common/config.h"

static const uint8_t MPU_ADDR = 0x68;
static const float GYRO_LSB_PER_DPS = 65.5f;    // matches Ari's 0x1B = 0x08 (+-500 dps)
static const float ACCEL_LSB_PER_G = 16384.0f;  // matches 0x1C = 0x00 (+-2 g)
static const uint32_t PWM_MAX = (1u << PWM_BITS) - 1;

static const int8_t QUAD[16] = {0, +1, -1, 0, -1, 0, 0, +1, +1, 0, 0, -1, 0, -1, +1, 0};
static volatile int32_t countL = 0, countR = 0;
static volatile uint8_t prevL = 0, prevR = 0;

static char streamMode = 'x';
static uint32_t lastStreamMs = 0;

void IRAM_ATTR isrL() {
  uint8_t now = (digitalRead(PIN_ENC_L_A) << 1) | digitalRead(PIN_ENC_L_B);
  countL += QUAD[(prevL << 2) | now];
  prevL = now;
}
void IRAM_ATTR isrR() {
  uint8_t now = (digitalRead(PIN_ENC_R_A) << 1) | digitalRead(PIN_ENC_R_B);
  countR += QUAD[(prevR << 2) | now];
  prevR = now;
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
  Serial.println("# I2C scan");
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) Serial.printf("S,0x%02X\n", addr);
  }
  Serial.println("# scan done (MPU6050 = 0x68 or 0x69; VL53L0X/VL53L1X = 0x29)");
}

static void gyroStats() {
  Serial.println("# gyro at rest, 2 s, keep still");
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
  if (!n) { Serial.println("# IMU read failed"); return; }
  for (int k = 0; k < 3; k++) {
    double mean = s[k] / n, sd = sqrt(fmax(0.0, s2[k] / n - mean * mean));
    Serial.printf("G,%c,bias_radps=%.5f,noise_sd_radps=%.5f\n", "xyz"[k], mean, sd);
  }
}

static void imuTiming() {
  float a[3], g[3];
  const int N = 1000;
  int ok = 0;
  uint32_t t0 = micros();
  for (int i = 0; i < N; i++) ok += imuRead(a, g);
  uint32_t dt = micros() - t0;
  Serial.printf("T,imu_read_us=%.1f,ok=%d/%d,budget_us=%.0f\n",
                dt / (float)N, ok, N, 1e6f / LOOP_HZ);
}

static void motorTest() {
  Serial.println("# motor test, wheels off the ground");
  for (int side = 0; side < 2; side++) {
    bool left = side == 0;
    int32_t l0 = readCount(countL), r0 = readCount(countR);
    motorRaw(left, 0.25f);
    delay(1000);
    motorsOff();
    delay(300);
    Serial.printf("M,%s,+0.25,dL=%ld,dR=%ld\n", left ? "left" : "right",
                  (long)(readCount(countL) - l0), (long)(readCount(countR) - r0));
  }
  Serial.println("# both wheels should spin the robot's forward way; flip MOTOR_*_SIGN if not");
}

static void deadbandSweep() {
  Serial.println("# deadband sweep, wheels off the ground");
  for (int side = 0; side < 2; side++) {
    bool left = side == 0;
    volatile int32_t& c = left ? countL : countR;
    float found = -1;
    for (int dir = 1; dir >= -1; dir -= 2) {
      int32_t c0 = readCount(c);
      found = -1;
      for (float v = 0.0f; v <= 0.6f; v += 0.01f) {
        motorRaw(left, dir * v);
        delay(80);
        if (abs(readCount(c) - c0) > 4) { found = v; break; }
      }
      motorsOff();
      delay(400);
      Serial.printf("D,%s,dir=%+d,start_duty=%.2f\n", left ? "left" : "right", dir, found);
    }
  }
}

static void fullSpeedTest() {
  Serial.println("# right wheel at 100% for 3 s, wheels off the ground; meter the battery now");
  motorRaw(false, 1.0f);
  delay(1000);  // spin up
  int32_t c0 = readCount(countR);
  uint32_t t0 = micros();
  delay(2000);
  int32_t dc = readCount(countR) - c0;
  float secs = (micros() - t0) * 1e-6f;
  motorsOff();
  Serial.printf("F,right,counts=%ld,w_radps=%.3f\n", (long)dc,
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

  pinMode(PIN_ENC_L_A, INPUT_PULLUP);
  pinMode(PIN_ENC_L_B, INPUT_PULLUP);
  pinMode(PIN_ENC_R_A, INPUT_PULLDOWN);
  pinMode(PIN_ENC_R_B, INPUT_PULLDOWN);
  prevL = (digitalRead(PIN_ENC_L_A) << 1) | digitalRead(PIN_ENC_L_B);
  prevR = (digitalRead(PIN_ENC_R_A) << 1) | digitalRead(PIN_ENC_R_B);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_A), isrL, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_B), isrL, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_R_A), isrR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_R_B), isrR, CHANGE);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);
  imuWrite(0x6B, 0x00);
  imuWrite(0x1A, 0x03);
  imuWrite(0x1B, 0x08);
  imuWrite(0x1C, 0x00);
  delay(100);

  Serial.println("# mipRobot bring-up (AI-generated). Commands: s e z i g t m d f x");
  i2cScan();
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 's': i2cScan(); break;
      case 'w': {  // I2C wiring check: line levels, then scan with SDA/SCL as wired and swapped
        Wire.end();
        pinMode(PIN_I2C_SDA, INPUT_PULLDOWN);
        pinMode(PIN_I2C_SCL, INPUT_PULLDOWN);
        delay(10);
        Serial.printf("W,sda_high=%d,scl_high=%d\n", digitalRead(PIN_I2C_SDA), digitalRead(PIN_I2C_SCL));
        for (int swapped = 0; swapped < 2; swapped++) {
          Wire.begin(swapped ? PIN_I2C_SCL : PIN_I2C_SDA, swapped ? PIN_I2C_SDA : PIN_I2C_SCL, 100000);
          int found = 0;
          for (uint8_t a = 1; a < 127; a++) {
            Wire.beginTransmission(a);
            if (Wire.endTransmission() == 0) { Serial.printf("W,swapped=%d,found=0x%02X\n", swapped, a); found++; }
          }
          Serial.printf("W,swapped=%d,devices=%d\n", swapped, found);
          Wire.end();
        }
        Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Wire.setClock(400000);
        break;
      }
      case 'e': streamMode = 'e'; Serial.println("H,t_ms,countL,countR"); break;
      case 'i': streamMode = 'i';
        Serial.println("H,t_ms,ax_g,ay_g,az_g,gx_radps,gy_radps,gz_radps,atan2_ax_az,atan2_ay_az");
        break;
      case 'z': noInterrupts(); countL = 0; countR = 0; interrupts();
        Serial.println("# counts zeroed"); break;
      case 'g': streamMode = 'x'; gyroStats(); break;
      case 't': streamMode = 'x'; imuTiming(); break;
      case 'm': streamMode = 'x'; motorTest(); break;
      case 'd': streamMode = 'x'; deadbandSweep(); break;
      case 'f': streamMode = 'x'; fullSpeedTest(); break;
      case 'x': streamMode = 'x'; motorsOff(); Serial.println("# stopped"); break;
      default: break;
    }
  }

  uint32_t now = millis();
  if (now - lastStreamMs < 100) return;
  lastStreamMs = now;
  if (streamMode == 'e') {
    Serial.printf("E,%lu,%ld,%ld\n", (unsigned long)now, (long)readCount(countL), (long)readCount(countR));
  } else if (streamMode == 'i') {
    float a[3], g[3];
    if (imuRead(a, g)) {
      Serial.printf("I,%lu,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", (unsigned long)now,
                    a[0], a[1], a[2], g[0], g[1], g[2], atan2f(a[0], a[2]), atan2f(a[1], a[2]));
    }
  }
}
