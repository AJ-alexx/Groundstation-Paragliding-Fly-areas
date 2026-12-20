#pragma once

#include <atomic>
#include <stddef.h>
#include <stdint.h>

// When a background download (station forecast, launch-site forecasts, the
// general DHV-XC list) may run next to live reception.
//
// Radio reception and its forwarding keep priority, but they no longer hold
// these downloads back for as long as anything is received: a station that
// hears pilots all day would never load a forecast. Instead the downloads
// are spaced while something is received, so the net task is free for
// forwarding in between, and a download that has started is finished rather
// than thrown away. A firmware update and low internal RAM stop them as
// before, also in the middle of a download.

namespace flat {

// Headroom for tracking and network allocations; a start/continue gate, not
// a reservation against allocations by other tasks.
constexpr size_t FETCH_INTERNAL_FLOOR = 64 * 1024;
// With live reception: the pause after one of these downloads has ended
// before the next may start.
constexpr uint32_t FETCH_TRACKING_SPACING_MS = 20000;

enum class FetchWait : uint8_t { None, Update, Memory, Tracking };

struct FetchLoad {
  bool update = false;      // firmware or sensor update in progress
  size_t freeInternal = 0;  // free internal RAM in bytes
  bool tracking = false;    // pilots or OGN favourites are being received
};

// A running download: only an update or low memory interrupts it.
inline FetchWait fetchRunningWait(const FetchLoad& load) {
  if (load.update) return FetchWait::Update;
  if (load.freeInternal < FETCH_INTERNAL_FLOOR) return FetchWait::Memory;
  return FetchWait::None;
}

// A download about to start. `ended` says whether one of these downloads
// has ended since boot, `sinceEndMs` how long ago.
inline FetchWait fetchStartWait(const FetchLoad& load, bool ended, uint32_t sinceEndMs) {
  const FetchWait running = fetchRunningWait(load);
  if (running != FetchWait::None) return running;
  if (load.tracking && ended && sinceEndMs < FETCH_TRACKING_SPACING_MS) return FetchWait::Tracking;
  return FetchWait::None;
}

inline const char* fetchWaitText(FetchWait wait) {
  return wait == FetchWait::Update ? "Update hat Vorrang" :
      wait == FetchWait::Memory ? "interner RAM knapp" :
      wait == FetchWait::Tracking ? "Funkempfang hat Vorrang, Abruf folgt in K\u00fcrze" : "";
}

// The end of the last of these downloads, shared by all of them so that
// together they keep the spacing. Written by the forecast and widget tasks.
class FetchPacer {
 public:
  FetchWait startWait(const FetchLoad& load, uint32_t now) const {
    return fetchStartWait(load, ended_.load(), now - endedMs_.load());
  }
  void finished(uint32_t now) {
    endedMs_.store(now);
    ended_.store(true);
  }
 private:
  std::atomic<uint32_t> endedMs_{0};
  std::atomic<bool> ended_{false};
};

inline FetchPacer& fetchPacer() {
  static FetchPacer pacer;
  return pacer;
}

}  // namespace flat
