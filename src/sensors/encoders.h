#pragma once
#include <stdint.h>

void encodersInit();
void encodersUpdate(float dt);  // s since the last call
float encoderPos();  // m
float encoderVel();  // m/s
void encodersZero();
int32_t encoderRawL();  // left wheel, ENC_L_SIGN not applied
