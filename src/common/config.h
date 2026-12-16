#pragma once

// Pins (ESP32 30-pin dev board, GPIO numbers)
// TB6612FNG motor driver: A = left, B = right
constexpr int PIN_MOTOR_L_PWM = 25;
constexpr int PIN_MOTOR_L_IN1 = 26;
constexpr int PIN_MOTOR_L_IN2 = 27;
constexpr int PIN_MOTOR_R_PWM = 33;
constexpr int PIN_MOTOR_R_IN1 = 32;
constexpr int PIN_MOTOR_R_IN2 = 13;
constexpr int PIN_MOTOR_STBY = 4;
// Wheel encoder: quadrature, channels A and B. Left wheel only, the right encoder is faulty
constexpr int PIN_ENC_L_A = 18;
constexpr int PIN_ENC_L_B = 23;
// I2C: MPU6050
constexpr int PIN_I2C_SDA = 21;
constexpr int PIN_I2C_SCL = 22;
// Distance sensor (Sharp GP2Y0A analog IR), ADC1 input-only pin
constexpr int PIN_TOF = 34;

// Control
constexpr float LOOP_HZ = 200.0f;
constexpr float DT = 1.0f / LOOP_HZ;

//Motors
constexpr float MOTOR_DEADBAND = 0.11f;    // left: duty where the wheel starts to turn, 0 = off
constexpr float MOTOR_R_DEADBAND = 0.20f;  // right motor is weaker, tune by eye with "set dbr"
constexpr float DEADBAND_RAMP = 0.02f;     // command over which the deadband jump is blended in
constexpr int PWM_FREQ_HZ = 20000;
constexpr int PWM_BITS = 10;
constexpr float MOTOR_L_SIGN = 1.0f;
constexpr float MOTOR_R_SIGN = 1.0f;

// IMU
constexpr float IMU_SIGN = -1.0f;   // leaning forward is positive
constexpr float TILT_TAU = 2.5f;    // s, how slowly theta follows the accelerometer (0.98 at 200 Hz was 0.25 s)
constexpr float TILT_BIAS_KI = 0.1f;  // gyro bias learning rate, 0 = off
constexpr float THETA_REF = -0.1225f;   // rad, theta when the robot is balanced
// Which MPU6050 axes are in the tilt plane (0 = x, 1 = y, 2 = z). Check with the 'tilt' command.
constexpr int IMU_ACC_FWD_AXIS = 2;
constexpr int IMU_ACC_UP_AXIS = 0;
constexpr float IMU_ACC_UP_SIGN = 1.0f;
constexpr int IMU_GYRO_AXIS = 1;
constexpr float IMU_GYRO_SIGN = 1.0f;

// Encoders
constexpr float VEL_TAU = 0.02f;   // s, low-pass on the wheel speed
constexpr float ENC_L_SIGN = -1.0f;   // flip so that driving forward counts up

// Robot
constexpr float WHEEL_RADIUS = 0.033655f;   // m (2.65 in diameter / 2)
constexpr float TICKS_PER_REV = 2142.8f;  // left wheel, mean of 5 hand turns
constexpr float MAX_TILT = 0.5f;       // rad, cut motors beyond this
constexpr float TRIM_RATE = 0.015f;    // rad/s per m, how fast the balance angle is learned, 0 = off
