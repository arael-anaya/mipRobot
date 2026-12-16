#pragma once

void motorsInit();
void motorsSet(float left, float right);  // -1 to 1
void motorsStop();
float motorsRightDeadband();
void motorsSetRightDeadband(float duty);
float motorsDeadband();
void motorsSetDeadband(float duty);
float motorsDeadbandRamp();
void motorsSetDeadbandRamp(float r);   // command over which the deadband jump is blended in
