// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
// Runs the robot's own filter, trim, gate, LQR and autotune code against a simulated robot.
//   sim test        checks used by design/robust_gains.py
//   sim search N SEED    random search for gains that survive every case, prints the best K
// It is a simplified model with guessed motor constants, so treat results as a starting point.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <random>
#include <vector>
#include "actuators/deadband.h"
#include "control/autotune.h"
#include "control/balance.h"
#include "control/lqr.h"
#include "control/lqr_gains.h"
#include "sensors/tilt_filter.h"

struct Case { float k, friction, imuHeight, comScale, refErr, bias; };
struct Setup {
  float K[4]; float tau, ki, trim, ramp;
};
struct Result { float alive, rms, peak, score; AutoTune tune; };



static Result simulate(const Case& c, const Setup& s, float T, unsigned seed, bool tune = false, float push = 0) {
  const double g = 9.81, m = .20619, M = .10495, l = .04 * c.comScale, I = .0005, r = .033655, V = 7.4, Rm = 7.5;
  const double J = I + m * l * l, p = (M + m) * J - m * l * m * l;
  const double a = 2 * c.k * V / (Rm * r), cv = 2 * c.k * c.k / (Rm * r * r);
  std::mt19937 rng(seed);
  std::normal_distribution<float> n(0, 1);
  double x = 0, v = 0, th = .03, w = 0, wf = 0, vd = 0, wd = 0, h = .001;
  float u = 0, u1 = 0, vel = 0, last = 0;
  TiltFilter f; f.tau = s.tau; f.ki = s.ki; f.reset(.03f);
  BalanceTrim trim; trim.rate = s.trim;
  Result R{T, 0, 0, 0, AutoTune()};
  if (tune) R.tune.begin(s.K, s.K);
  lqrSetGains(s.K);
  double sq = 0, cost = 0; long cnt = 0;
  const float comp = .1f;
  for (long i = 0; i < (long)(T / h); i++) {
    float duty = c.friction > 0 ? addDeadband(u1, comp, s.ramp) : u1;
    double F = a * (duty - c.friction * tanh(v / .01)) - cv * v;
    vd = -m * m * g * l * l / p * sin(th) + J / p * F;
    wd = m * g * l * (M + m) / p * sin(th) - m * l / p * F;
    if (i > 0 && i % 10000 == 0) w += (i % 20000 ? 1 : -1) * push;   // a finger flick every 10 s
    v += h * vd; w += h * wd; x += h * v; th += h * w;
    wf += h / .0035 * (w - wf);
    if (i % 5) continue;
    float dt = .005f, uOld = u;
    if (fabs(th) > .5) { R.alive = i * h; if (tune) R.tune.fell(); break; }
    float acc = th - (vd + c.imuHeight * wd) / g + .02f * n(rng);
    f.update(wf + c.bias + .006f * n(rng), acc, dt, true);
    const float tick = 9.87e-5f;
    float pos = roundf(x / tick) * tick;
    vel += ((pos - last) / dt - vel) * dt / (dt + .02f); last = pos;
    State st{pos, vel, f.theta, f.omega}, ref;
    ref.theta = c.refErr + trim.value;
    if (R.tune.running()) {
      R.tune.update(st, st.theta - ref.theta, u, dt);
      ref.pos = R.tune.posRef();
      lqrSetGains(R.tune.gains());
    }
    trim.update(pos - ref.pos, u, dt);
    u1 = uOld;                       // one tick of delay
    u = lqrControl(st, ref);
    if (i * h > T / 2) {
      sq += x * x; cnt++;
      cost += x * x / .0009 + (th * th) / .0009 + .3 * u * u / .09 + .3 * (u - uOld) * (u - uOld) / .0025 + w * w / .25;
    }
    R.peak = std::max(R.peak, (float)fabs(x));
  }
  R.rms = cnt ? sqrt(sq / cnt) : 9;
  R.score = cnt && R.alive >= T ? cost / cnt : 1e3f;
  return R;
}

static std::vector<Case> cases() {
  std::vector<Case> v;
  for (float k : {.2f, .03f, .1f, .05f})
    for (float fr : {0.f, .07f, .1f, .13f})
      for (float hgt : {0.f, .05f})
        for (float com : {.8f, 1.2f})
          for (float s : {-1.f, 1.f}) v.push_back({k, fr, hgt, com, s * .02f, -s * .035f});
  return v;
}

static int survivors(const Setup& s, float T, float* worst, float* mean, bool earlyOut = false, float push = 0) {
  int ok = 0, n = 0; *worst = 0; *mean = 0;
  auto cs = cases();
  for (auto& c : cs) {
    auto r = simulate(c, s, T, 7 + n++, false, push);
    if (r.alive >= T) ok++;
    else if (earlyOut) return ok;
    *worst = std::max(*worst, r.rms); *mean += r.score / cs.size();
  }
  return ok;
}

static const float PUSH = 0.4f;   // rad/s

int main(int argc, char** argv) {
  int total = cases().size();
  float worst, mean;
  if (argc > 2 && !strcmp(argv[1], "search")) {
    std::mt19937 rng(argc > 3 ? atoi(argv[3]) : 3);
    auto lg = [&](float a, float b) { return powf(10, std::uniform_real_distribution<float>(a, b)(rng)); };
    float bestMean = 1e9; Setup best{};
    for (int i = 0; i < atoi(argv[2]); i++) {
      Setup s{{-lg(-.3f, .6f), -lg(0.f, .7f), -lg(.5f, 1.2f), -lg(-.8f, 0.f)}, 2.5f, .1f, .015f, .02f};
      // has to stay close in every case, not just stay up
      if (survivors(s, 20, &worst, &mean, true) < total || worst > 0.12f || mean >= bestMean) continue;
      if (getenv("VERBOSE")) fprintf(stderr, "candidate: cost %.3f worst %.3f K %.2f %.2f %.2f %.2f\n", mean, worst, s.K[0], s.K[1], s.K[2], s.K[3]);
      bool robust = true;
      float w2, m2;
      robust = survivors(s, 12, &w2, &m2, true, PUSH) == total;
      // keep a margin: shifted gains have to survive as well
      for (int j = 0; j < 8 && robust; j++) {
        Setup q = s;
        q.K[j / 2] *= j % 2 ? 1.2f : 0.8f;
        robust = survivors(q, 12, &w2, &m2, true) == total;
      }
      if (robust) {
        bestMean = mean; best = s;
        fprintf(stderr, "mean cost %.2f worst rms %.3f K %.2f %.2f %.2f %.2f\n", mean, worst, s.K[0], s.K[1], s.K[2], s.K[3]);
      }
    }
    if (bestMean > 1e8) { fprintf(stderr, "nothing survived every case\n"); return 1; }
    printf("%.4f %.4f %.4f %.4f %.4f\n", bestMean, best.K[0], best.K[1], best.K[2], best.K[3]);
    return 0;
  }

  bool pass = true;
  Setup now{{LQR_K[0], LQR_K[1], LQR_K[2], LQR_K[3]}, 2.5f, .1f, .015f, .02f};
  Setup old{{LQR_K_OLD[0], LQR_K_OLD[1], LQR_K_OLD[2], LQR_K_OLD[3]}, .25f, 0, 0, 0};
  int a = survivors(old, 60, &worst, &mean);
  printf("old settings:  %d/%d cases last 60 s\n", a, total);
  int b = survivors(now, 60, &worst, &mean);
  printf("new settings:  %d/%d cases last 60 s, worst position rms %.1f cm\n", b, total, worst * 100);
  pass &= b == total && worst < 0.10f;
  Setup x = now; x.trim = 0; b = survivors(x, 60, &worst, &mean);
  printf("  without balance-angle trim: %d/%d, worst %.1f cm\n", b, total, worst * 100);
  b = survivors(now, 60, &worst, &mean, false, PUSH);
  printf("new settings, pushed every 10 s: %d/%d\n", b, total);
  pass &= b == total;
  x = now; x.ki = 0; b = survivors(x, 60, &worst, &mean);
  printf("  without bias learning:      %d/%d, worst %.1f cm\n", b, total, worst * 100);
  x = now; x.ramp = 0; b = survivors(x, 60, &worst, &mean);
  printf("  without deadband ramp:      %d/%d, worst %.1f cm\n", b, total, worst * 100);

  // tuning: never fall, never end clearly worse, from the new gains and from detuned ones
  int worse = 0, fell = 0, better = 0, n = 0;
  for (auto& c : cases()) {
    if (c.imuHeight == 0 || c.comScale > 1) continue;
    for (float d : {1.f, 1.3f}) {
      Setup s = now; s.K[2] *= d; s.K[3] *= d;
      auto t = simulate(c, s, 600, 50 + n, true);
      if (t.alive < 600) { fell++; n++; continue; }
      Setup after = s;
      for (int i = 0; i < 4; i++) after.K[i] = t.tune.best()[i];
      float before = 0, end = 0;
      for (int k = 0; k < 4; k++) { before += simulate(c, s, 40, 900 + k).score; end += simulate(c, after, 40, 900 + k).score; }
      if (end > before * 1.10f + 4 * 0.1f) worse++;   // 0.1 is about 1 cm
      if (end < before * 0.95f) better++;
      n++;
    }
  }
  printf("autotune, 10 min each: %d runs, %d better, %d worse by over 10%%, %d fell\n", n, better, worse, fell);
  pass &= worse == 0 && fell == 0;

  // the start gate
  RunGate gate; float err = .3f; bool early = false;
  for (int i = 0; i < 400; i++) early |= gate.update(err, 0, .005f, .5f);
  for (int i = 0; i < 90; i++) early |= gate.update(0, 0, .005f, .5f);
  bool started = false;
  for (int i = 0; i < 20; i++) started |= gate.update(0, 0, .005f, .5f);
  gate.update(.6f, 0, .005f, .5f);
  bool gateOk = !early && started && !gate.driving;
  printf("start gate: %s\n", gateOk ? "ok" : "FAILED");
  pass &= gateOk;
  puts(pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}
