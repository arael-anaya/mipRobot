// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request. See autotune.h.
#include "control/autotune.h"
#include <math.h>

static const float SLOT_S = 10.0f;      // one measurement: step the target, step back, then stand still
static const float NUDGE_M = 0.03f;     // how far the position target steps
static const float ABORT_TILT = 0.2f;   // rad
static const float STEP_FIRST = 0.15f, STEP_LAST = 0.10f;
static const float RANGE = 0.5f;        // gains stay within +-50% of the compiled ones
static const float MIN_GAIN = 0.08f;    // a win has to be at least 8% cheaper
static const int ORDER[4] = {3, 2, 1, 0};  // omega and theta matter most

void AutoTune::begin(const float* start, const float* center) {
  *this = AutoTune();
  for (int i = 0; i < 4; i++) { best_[i] = start[i]; center_[i] = center[i]; }
  step_ = STEP_FIRST;
  running_ = true;
  propose();
  startTrial(3.0f);
}

void AutoTune::startTrial(float settleSeconds) {
  slot_ = 0;
  t_ = 0;
  sum_ = 0;
  settle_ = settleSeconds;
}

void AutoTune::propose() {
  int g = ORDER[gain_];
  for (int i = 0; i < 4; i++) cand_[i] = best_[i];
  float v = best_[g] * (1.0f + dir_ * step_);
  float a = center_[g] * (1 - RANGE), b = center_[g] * (1 + RANGE);
  cand_[g] = fminf(fmaxf(v, fminf(a, b)), fmaxf(a, b));
}

float AutoTune::posRef() const {
  if (!running_ || settling()) return 0;
  return t_ < 3.0f ? NUDGE_M : 0;
}

// After a trial: on a win keep going the same way, otherwise try the other
// direction, then the next gain. A full round without a win shrinks the step.
AutoTune::Event AutoTune::nextStep(Event e) {
  if (e == Event::KEPT) {
    losses_ = 0;
  } else {
    losses_++;
    dir_ = -dir_;
    if (flipped_) gain_ = (gain_ + 1) % 4;
    flipped_ = !flipped_;
    if (losses_ >= 8) {
      if (step_ <= STEP_LAST) { running_ = false; return Event::FINISHED; }
      step_ = STEP_LAST;
      losses_ = 0;
    }
  }
  propose();
  return e;
}

AutoTune::Event AutoTune::finishTrial() {
  trials_++;
  lastBest_ = 0.5f * (cost_[0] + cost_[3]);
  lastCand_ = 0.5f * (cost_[1] + cost_[2]);
  float noise = 0.5f * (fabsf(cost_[0] - cost_[3]) + fabsf(cost_[1] - cost_[2]));
  bool win = lastBest_ - lastCand_ > fmaxf(MIN_GAIN * lastBest_, noise);
  if (win) {
    for (int i = 0; i < 4; i++) best_[i] = cand_[i];
    improved_ = true;
    badBest_ = 0;
  }
  startTrial(0);
  return nextStep(win ? Event::KEPT : Event::REJECTED);
}

AutoTune::Event AutoTune::unstable() {
  bool wasCandidate = testing();
  startTrial(4.0f);  // back on the best gains while it calms down
  if (!wasCandidate) {
    // pushed, or the best gains are not good enough to tune from
    if (++badBest_ >= 3) { running_ = false; return Event::GAVE_UP; }
    return Event::UNSTABLE;
  }
  trials_++;
  Event e = nextStep(Event::UNSTABLE);
  return e;
}

void AutoTune::fell() { if (running_) fell_ = true; }

AutoTune::Event AutoTune::update(const State& x, float thetaErr, float u, float dt) {
  if (!running_) return Event::NONE;
  if (fell_) { fell_ = false; return unstable(); }
  float du = u - uPrev_;
  uPrev_ = u;
  if (settling()) {
    settle_ -= dt;
    return Event::NONE;
  }
  if (fabsf(thetaErr) > ABORT_TILT) return unstable();

  float p = (x.pos - posRef()) / 0.03f, th = thetaErr / 0.03f;
  float w = x.omega / 0.5f, e = u / 0.3f, j = du / 0.05f;
  sum_ += (p * p + th * th + w * w + 0.3f * e * e + 0.3f * j * j) * dt;
  t_ += dt;
  if (t_ < SLOT_S) return Event::NONE;

  cost_[slot_] = sum_ / t_;
  t_ = 0;
  sum_ = 0;
  if (++slot_ < 4) return Event::NONE;
  return finishTrial();
}
