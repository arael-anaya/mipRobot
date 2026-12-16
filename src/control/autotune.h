// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
// Improves the LQR gains while the robot balances. It changes one gain a little,
// compares that against the best gains so far, and keeps it only if it clearly wins.
// Order: best, candidate, candidate, best, so a sagging battery does not favour either.
// No Arduino code here, so ai_generated/sim can run it.
#pragma once
#include "common/state.h"

class AutoTune {
 public:
  enum class Event { NONE, KEPT, REJECTED, UNSTABLE, FINISHED, GAVE_UP };

  // start = gains now in use, center = compiled gains (limits are +-50% around these)
  void begin(const float* start, const float* center);
  void stop() { running_ = false; }
  bool running() const { return running_; }

  // Call once per control tick. thetaErr is measured from the trimmed balance angle.
  // Afterwards use gains() and posRef() for the control law.
  Event update(const State& x, float thetaErr, float u, float dt);
  void fell();  // the tilt cutoff tripped

  const float* gains() const { return testing() ? cand_ : best_; }
  const float* best() const { return best_; }
  float posRef() const;
  bool improved() const { return improved_; }
  int trials() const { return trials_; }
  float bestCost() const { return lastBest_; }       // of the last finished trial
  float candidateCost() const { return lastCand_; }

 private:
  bool testing() const { return running_ && !settling() && (slot_ == 1 || slot_ == 2); }
  bool settling() const { return settle_ > 0; }
  void propose();
  void startTrial(float settleSeconds);
  Event finishTrial();
  Event unstable();
  Event nextStep(Event e);

  float best_[4] = {}, cand_[4] = {}, center_[4] = {};
  bool running_ = false, improved_ = false, flipped_ = false, fell_ = false;
  int gain_ = 0, dir_ = 1, slot_ = 0, trials_ = 0, losses_ = 0, badBest_ = 0;
  float step_ = 0, t_ = 0, settle_ = 0, uPrev_ = 0;
  float sum_ = 0, cost_[4] = {};
  float lastBest_ = 0, lastCand_ = 0;
};
