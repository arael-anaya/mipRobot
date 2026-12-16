#include "sensors/imu.h"
#include "common/config.h"
#include <Arduino.h>
#include <Wire.h>

static const uint8_t MPU_ADDR = 0x68;
static const float GYRO_LSB_PER_DPS = 65.5f;
static const float ACCEL_LSB_PER_G = 16384.0f;

static float theta = 0;
static float omega = 0;
static float gyroBias = 0;

static void writeReg(uint8_t reg, uint8_t val){
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(reg);
    Wire.write(val);
    Wire.endTransmission();
}

static bool readRaw(float& ax, float& az, float& gy){
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)MPU_ADDR, 14) != 14) return false;
    // read into an array first: the order of two Wire.read() calls in one expression is not guaranteed
    uint8_t b[14];
    for (int i = 0; i < 14; i++) b[i] = Wire.read();
    int16_t rax = (b[0] << 8) | b[1];
    int16_t raz = (b[4] << 8) | b[5];
    int16_t rgy = (b[10] << 8) | b[11];
    ax = rax / ACCEL_LSB_PER_G;
    az = raz / ACCEL_LSB_PER_G;
    gy = rgy / GYRO_LSB_PER_DPS * (PI / 180.0f);
    return true; 
}

void imuInit() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    writeReg(0x6b, 0x00);
    writeReg(0x1A, 0x03);
    writeReg(0x1B, 0x08);
    writeReg(0x1C, 0x00);
    delay(100);

    float sum = 0;
    int n = 0;
    float ax, az, gy;
    for (int i = 0; i < 500; i++){
        if (readRaw(ax, az, gy)) {sum += gy; n++;}
        delay(2);
    }
    gyroBias = n ? sum / n : 0;

    if (readRaw(ax, az, gy)) theta = IMU_SIGN * atan2f(ax,az);
}

void imuUpdate() {
    float ax, az, gy;
    if (!readRaw(ax,az,gy)) return;

    omega = IMU_SIGN * (gy - gyroBias);
    float accelAngle = IMU_SIGN * atan2f(ax, az);
    theta = COMP_ALPHA * (theta + omega * DT) + (1.0f - COMP_ALPHA) * accelAngle;

}

float imuTheta() { return theta; }
float imuOmega() { return omega; }
