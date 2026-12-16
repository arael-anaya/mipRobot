#include "actuators/motors.h"
#include "actuators/deadband.h"
#include "common/config.h"
#include <Arduino.h>

static const uint32_t PWM_MAX = (1u << PWM_BITS) - 1;

static float deadband = MOTOR_DEADBAND;
static float deadbandR = MOTOR_R_DEADBAND;
static float ramp = DEADBAND_RAMP;

static void setMotor(int pwmPin, int in1, int in2, float v, float deadband){
  v = constrain(v, -1.0f, 1.0f);
  // shift every nonzero command past the duty where the wheel starts to turn
  v = addDeadband(v, deadband, ramp);
  digitalWrite(in1, v > 0);
  digitalWrite(in2, v < 0);
  ledcWrite(pwmPin, (uint32_t)(fabsf(v) * PWM_MAX));
}

void motorsInit() {
  pinMode(PIN_MOTOR_L_IN1, OUTPUT);
  pinMode(PIN_MOTOR_L_IN2, OUTPUT);
  pinMode(PIN_MOTOR_R_IN1, OUTPUT);
  pinMode(PIN_MOTOR_R_IN2, OUTPUT);
  pinMode(PIN_MOTOR_STBY, OUTPUT);
  ledcAttach(PIN_MOTOR_L_PWM, PWM_FREQ_HZ, PWM_BITS);
  ledcAttach(PIN_MOTOR_R_PWM, PWM_FREQ_HZ, PWM_BITS);
  motorsSet(0,0);
  digitalWrite(PIN_MOTOR_STBY, HIGH);
}

void motorsSet(float left, float right) {
  setMotor(PIN_MOTOR_L_PWM, PIN_MOTOR_L_IN1, PIN_MOTOR_L_IN2, left * MOTOR_L_SIGN, deadband);
  setMotor(PIN_MOTOR_R_PWM, PIN_MOTOR_R_IN1, PIN_MOTOR_R_IN2, right * MOTOR_R_SIGN, deadbandR);
}

float motorsDeadbandRamp() { return ramp; }
void motorsSetDeadbandRamp(float r) { ramp = constrain(r, 0.0f, 0.5f); }

void motorsStop() {
  motorsSet(0, 0);
}

float motorsRightDeadband() { return deadbandR; }
void motorsSetRightDeadband(float duty) { deadbandR = constrain(duty, 0.0f, 0.9f); }
float motorsDeadband() { return deadband; }
void motorsSetDeadband(float duty) { deadband = constrain(duty, 0.0f, 0.9f); }
