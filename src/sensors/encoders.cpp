#include "sensors/encoders.h"
#include "common/config.h"
#include <Arduino.h>

// keeps the table in Ram
DRAM_ATTR static const int8_t QUAD_TABLE[16] = {
   0, +1, -1,  0,
  -1,  0,  0, +1,
  +1,  0,  0, -1,
   0, -1, +1,  0
};

// The right encoder is faulty (channel A never changes): the left wheel stands in for both.
static volatile int32_t countL = 0;
static volatile uint8_t prevL = 0;

static int32_t lastL = 0;
static float pos = 0;
static float vel = 0;


void IRAM_ATTR isrL(){
    uint8_t now = (digitalRead(PIN_ENC_L_A) << 1 | digitalRead(PIN_ENC_L_B));
    countL += QUAD_TABLE[(prevL << 2) | now];
    prevL = now;
}

void encodersInit() {
    pinMode(PIN_ENC_L_A, INPUT_PULLDOWN);
    pinMode(PIN_ENC_L_B, INPUT_PULLDOWN);

    prevL = ((digitalRead(PIN_ENC_L_A) << 1) | digitalRead(PIN_ENC_L_B));

    attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_A) , isrL, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_B) , isrL, CHANGE);
}

void encodersUpdate(float dt) {
    int32_t r = countL;
    float metersPerTick = 2.0f * PI * WHEEL_RADIUS / TICKS_PER_REV;

    float dMeters = ENC_L_SIGN * (r - lastL) * metersPerTick;
    lastL = r;

    pos += dMeters;
    float rawVel = dMeters / dt;
    vel += (rawVel - vel) * dt / (dt + VEL_TAU);
}

void encodersZero() {
    noInterrupts();
    countL = 0;
    interrupts();
    lastL = 0;
    pos = vel = 0;
}

int32_t encoderRawL() { return countL; }

float encoderPos() { return pos; }
float encoderVel() { return vel; }
