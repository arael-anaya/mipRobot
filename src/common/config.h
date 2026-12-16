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
// Wheel encoders: quadrature, channels A and B per wheel
constexpr int PIN_ENC_L_A = 16;  // labeled RX2
constexpr int PIN_ENC_L_B = 19;
constexpr int PIN_ENC_R_A = 18;
constexpr int PIN_ENC_R_B = 23;
// I2C: MPU6050 and ToF sensor
constexpr int PIN_I2C_SDA = 21;
constexpr int PIN_I2C_SCL = 22;

// Control
constexpr float LOOP_HZ = 200.0f;
constexpr float DT = 1.0f / LOOP_HZ;

//Motors
constexpr int PWM_FREQ_HZ = 20000;
constexpr int PWM_BITS = 10;
constexpr float MOTOR_L_SIGN = 1.0f;
constexpr float MOTOR_R_SIGN = -1.0f;

// IMU
constexpr float IMU_SIGN = 1.0f;
constexpr float COMP_ALPHA = 0.98f;

// Encoders
constexpr float VEL_FILTER = 0.8f;
constexpr float ENC_L_SIGN = 1.0f;    // flip so that driving forward counts up
constexpr float ENC_R_SIGN = -1.0f;   // mirrored wheel, same idea as the motor

// Robot
constexpr float WHEEL_RADIUS = 0.033655f;   // m (2.65 in diameter / 2)
constexpr float TICKS_PER_REV = 2142.8f;  // right wheel, mean of 5 hand turns
constexpr float MAX_TILT = 0.5f;       // rad, cut motors beyond this
