#pragma once

#include <stdint.h>

#include "display_model.h"

namespace flat {

constexpr uint32_t LOADING_SCREEN_LIMIT_MS = 5 * 60 * 1000;

class LoadingButtonGate {
 public:
  bool accept(bool loading, bool buttonActive) {
    if (loading) suppressed_ = true;
    const bool accepted = !suppressed_;
    if (!buttonActive) suppressed_ = false;
    return accepted;
  }
 private:
  bool suppressed_ = false;
};

inline bool loadingWidgetsReady(const Snapshot& snapshot) {
  for (int i = 0; i < MAX_WIDGETS; ++i)
    if (snapshot.config.widgets.slots[i].station &&
        !snapshot.widgets[i].pixels) return false;
  return true;
}

inline bool loadingDhvReady(const Snapshot& snapshot) {
  for (int i = 0; i < DHV_LISTS; ++i)
    if ((i == DHV_GENERAL || snapshot.dhv.clubs[i].id[0]) &&
        !snapshot.dhv.clubs[i].data) return false;
  return true;
}

inline bool loadingRequestsRunning(const Snapshot& snapshot) {
  if (snapshot.forecast.fetching) return true;
  for (const auto& widget : snapshot.widgets)
    if (widget.loading) return true;
  for (const auto& club : snapshot.dhv.clubs)
    if (club.loading) return true;
  return false;
}

class LoadingScreen {
 public:
  void start(uint32_t now, bool initial) {
    started_ = now;
    active_ = true;
    drawn_ = false;
    initial_ = initial;
  }
  void cancel() { active_ = false; }
  void drawn() { drawn_ = true; }
  bool active() const { return active_; }
  bool initial() const { return initial_; }
  bool timedOut(uint32_t now) const {
    return active_ && now - started_ >= LOADING_SCREEN_LIMIT_MS;
  }
  bool shouldShow(uint32_t now, bool complete) {
    if (!active_) return false;
    if (timedOut(now) || (drawn_ && complete)) active_ = false;
    return active_;
  }
  bool needsDraw() const { return active_ && !drawn_; }

 private:
  uint32_t started_ = 0;
  bool active_ = false, drawn_ = false, initial_ = false;
};

}  // namespace flat
