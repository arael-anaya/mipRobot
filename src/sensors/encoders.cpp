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

static volatile int32_t countL = 0;
static volatile int32_t countR = 0;
static volatile uint8_t prevL = 0;
static volatile uint8_t prevR = 0;

static int32_t lastL = 0, lastR = 0;
static float pos = 0;
static float vel = 0;

void IRAM_ATTR isrL(){
    uint8_t now = (digitalRead(PIN_ENC_L_A) << 1 | digitalRead(PIN_ENC_L_B));
    countL += QUAD_TABLE[(prevL << 2) | now];
    prevL = now;
}

void IRAM_ATTR isrR(){
    uint8_t now = (digitalRead(PIN_ENC_R_A) << 1 | digitalRead(PIN_ENC_R_B));
    countR += QUAD_TABLE[(prevR << 2) | now];
    prevR = now;
}

void encodersInit() {
    pinMode(PIN_ENC_L_A, INPUT_PULLUP);
    pinMode(PIN_ENC_L_B, INPUT_PULLUP);
    pinMode(PIN_ENC_R_A, INPUT_PULLUP);
    pinMode(PIN_ENC_R_B, INPUT_PULLUP);

    prevL = ((digitalRead(PIN_ENC_L_A) << 1) | digitalRead(PIN_ENC_L_B));
    prevR = ((digitalRead(PIN_ENC_R_A) << 1) | digitalRead(PIN_ENC_R_B));

    attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_A) , isrL, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_B) , isrL, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_R_A) , isrR, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_R_B) , isrR, CHANGE);
}

void encodersUpdate() {
    int32_t l = countL;
    int32_t r = countR;
    float metersPerTick = 2.0f * PI * WHEEL_RADIUS / TICKS_PER_REV;

    float dMeters = 0.5f * (ENC_L_SIGN * (l - lastL) + ENC_R_SIGN * (r - lastR)) * metersPerTick;
    lastL = l;
    lastR = r;

    pos += dMeters;
    float rawVel = dMeters / DT;
    vel = VEL_FILTER * vel + (1.0f - VEL_FILTER) * rawVel;
}

float encoderPos() { return pos; }
float encoderVel() { return vel; }
