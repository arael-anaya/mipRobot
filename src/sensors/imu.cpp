#include "sensors/imu.h"
#include "sensors/tilt_filter.h"
#include "common/config.h"
#include <Arduino.h>
#include <Wire.h>

static const uint8_t MPU_ADDR = 0x68;
static const float GYRO_LSB_PER_DPS = 65.5f;
static const float ACCEL_LSB_PER_G = 16384.0f;

static TiltFilter filter;
static float gyroBias[3] = {0, 0, 0};
static ImuRaw last = {};
static bool calibrated = false;

static void writeReg(uint8_t reg, uint8_t val){
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(reg);
    Wire.write(val);
    Wire.endTransmission();
}

bool imuReadRaw(ImuRaw& r) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)MPU_ADDR, 14) != 14) return false;
    // read into an array first: the order of two Wire.read() calls in one expression is not guaranteed
    uint8_t b[14];
    for (int i = 0; i < 14; i++) b[i] = Wire.read();
    for (int k = 0; k < 3; k++) {
        r.a[k] = (int16_t)((b[2 * k] << 8) | b[2 * k + 1]) / ACCEL_LSB_PER_G;
        r.g[k] = (int16_t)((b[8 + 2 * k] << 8) | b[9 + 2 * k]) / GYRO_LSB_PER_DPS * (PI / 180.0f);
    }
    return true;
}

float imuAccelAngle(const ImuRaw& r) {
    return IMU_SIGN * atan2f(r.a[IMU_ACC_FWD_AXIS], IMU_ACC_UP_SIGN * r.a[IMU_ACC_UP_AXIS]);
}

bool imuCalibrate() {
    const float MAX_SPREAD = 0.05f;   // rad/s, more than this means it was moving
    bool still = false;
    ImuRaw r;
    for (int attempt = 0; attempt < 5 && !still; attempt++) {
        float sum[3] = {0, 0, 0}, sq[3] = {0, 0, 0};
        int n = 0;
        for (int i = 0; i < 500; i++){
            if (imuReadRaw(r)) {
                for (int k = 0; k < 3; k++) { sum[k] += r.g[k]; sq[k] += r.g[k] * r.g[k]; }
                n++;
            }
            delay(2);
        }
        if (n == 0) return false;
        still = true;
        for (int k = 0; k < 3; k++) {
            gyroBias[k] = sum[k] / n;
            if (sqrtf(fmaxf(sq[k] / n - gyroBias[k] * gyroBias[k], 0.0f)) > MAX_SPREAD) still = false;
        }
    }
    if (imuReadRaw(r)) { last = r; filter.reset(imuAccelAngle(r)); }
    return still;
}

bool imuInit() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    writeReg(0x6b, 0x00);
    writeReg(0x1A, 0x03);
    writeReg(0x1B, 0x08);
    writeReg(0x1C, 0x00);
    delay(100);

    ImuRaw r;
    bool ok = imuReadRaw(r);
    filter.tau = TILT_TAU;
    filter.ki = TILT_BIAS_KI;
    calibrated = imuCalibrate();
    return ok;
}

void imuUpdate(float dt, bool driving) {
    ImuRaw r;
    if (!imuReadRaw(r)) return;
    last = r;

    float gyro = IMU_SIGN * IMU_GYRO_SIGN * (r.g[IMU_GYRO_AXIS] - gyroBias[IMU_GYRO_AXIS]);
    filter.update(gyro, imuAccelAngle(r), dt, driving);
}

float imuTheta() { return filter.theta; }
float imuOmega() { return filter.omega; }
float imuLearnedBias() { return filter.bias; }
bool imuCalibrationOk() { return calibrated; }
float imuYawRate() {
    return IMU_ACC_UP_SIGN * (last.g[IMU_ACC_UP_AXIS] - gyroBias[IMU_ACC_UP_AXIS]);
}
const ImuRaw& imuLastRaw() { return last; }
float imuGyroBias(int axis) { return gyroBias[axis]; }
float imuTau() { return filter.tau; }
void imuSetTau(float s) { filter.tau = constrain(s, 0.05f, 20.0f); }
float imuBiasKi() { return filter.ki; }
void imuSetBiasKi(float ki) { filter.ki = constrain(ki, 0.0f, 1.0f); }

uint8_t imuWhoAmI() {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x75);
    if (Wire.endTransmission(false) != 0) return 0;
    if (Wire.requestFrom((int)MPU_ADDR, 1) != 1) return 0;
    return Wire.read();
}
