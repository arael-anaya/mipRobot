// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
// Keeps tuned gains across power cycles. Writing flash freezes the loop, so only
// call save and clear while the motors are off.
#pragma once

bool gainStoreLoad(float* k);         // false if nothing usable is stored
bool gainStoreSave(const float* k);
void gainStoreClear();
