// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request. See gain_store.h.
#include "control/gain_store.h"
#include "control/lqr_gains.h"
#include <Preferences.h>
#include <math.h>
#include <string.h>

// The compiled gains are stored alongside: if lqr_gains.h changes, old tuning is ignored.
struct Stored { float tuned[4]; float compiled[4]; };

bool gainStoreLoad(float* k) {
  Preferences p;
  if (!p.begin("mip", true)) return false;
  Stored s;
  bool ok = p.getBytesLength("gains") == sizeof(s) && p.getBytes("gains", &s, sizeof(s)) == sizeof(s);
  p.end();
  if (!ok || memcmp(s.compiled, LQR_K, sizeof(s.compiled)) != 0) return false;
  for (int i = 0; i < 4; i++) if (!isfinite(s.tuned[i])) return false;
  memcpy(k, s.tuned, sizeof(s.tuned));
  return true;
}

bool gainStoreSave(const float* k) {
  Preferences p;
  if (!p.begin("mip", false)) return false;
  Stored s;
  memcpy(s.tuned, k, sizeof(s.tuned));
  memcpy(s.compiled, LQR_K, sizeof(s.compiled));
  bool ok = p.putBytes("gains", &s, sizeof(s)) == sizeof(s);
  p.end();
  return ok;
}

void gainStoreClear() {
  Preferences p;
  if (!p.begin("mip", false)) return;
  p.clear();
  p.end();
}
