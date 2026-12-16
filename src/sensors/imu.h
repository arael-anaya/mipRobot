#pragma once
#include <stdint.h>

struct ImuRaw {
  float a[3];  // g
  float g[3];  // rad/s, bias not removed
};

bool imuInit();       // false if the MPU6050 does not answer
void imuUpdate(float dt, bool driving);  // dt: s since the last call, driving: motors are balancing
float imuTheta();
float imuOmega();

// used by the serial tools (diag/)
bool imuReadRaw(ImuRaw& r);
const ImuRaw& imuLastRaw();             // sample from the last imuUpdate()
float imuAccelAngle(const ImuRaw& r);   // rad, IMU_SIGN applied
bool imuCalibrate();                    // gyro bias, about 1 s. Retries, false if the robot kept moving
float imuGyroBias(int axis);            // rad/s
bool imuCalibrationOk();                // false if the robot moved during the boot calibration
float imuLearnedBias();                 // rad/s, correction found while running
float imuYawRate();                     // rad/s, turning left is positive
float imuTau();
void imuSetTau(float s);
float imuBiasKi();
void imuSetBiasKi(float ki);
uint8_t imuWhoAmI();
