#pragma once

#include <stdint.h>
#include <string>
#include <vector>
#include "display_model.h"
#include "ntfy_model.h"

namespace flat {

// Favourites for the ntfy commands "Informiere Favoriten" / "Favoriten stopp".
//
// One person is one favourite slot of the display settings. Only what the
// user linked there counts as the same person: the slot's address list or
// name (radio, where FANET, FLARM and ADS-L of one identity are already one
// merged target) and the slot's OGN callsign. Nothing is merged because of
// similar names or nearby positions.

// 0 = not reported, 1 = flying, 2 = on the ground, 2+n = FANET ground state n
// (3 = walking). OGN reports "on the ground" at most, never "flying".
constexpr uint8_t FAVORITE_STATE_UNKNOWN = 0, FAVORITE_STATE_FLYING = 1,
    FAVORITE_STATE_GROUND = 2, FAVORITE_STATE_WALKING = 3;
constexpr uint8_t FAVORITE_SOURCE_OGN = 8;  // bits 0-2: FANET, FLARM, ADS-L radio
constexpr uint64_t FAVORITE_REPEAT_MS = 30*60*1000;   // unseen this long: announced again
constexpr uint64_t FAVORITE_DATA_MAX_AGE_MS = 60*1000;
// "Informiere Favoriten" that could not be answered for this long is dropped.
constexpr uint64_t FAVORITE_INFORM_MAX_AGE_MS = 15*60*1000;

struct FavoriteSighting {
  bool configured = false;  // the slot names somebody
  bool visible = false;     // received by radio or OGN within the display's 3 minutes
  char name[49] = {};
  uint32_t identity = 0;    // changes when the slot is edited
  uint8_t state = FAVORITE_STATE_UNKNOWN;
  uint8_t sources = 0;
  uint8_t matches = 0;      // radio targets that match this slot
  bool hasAltitude = false;
  float altitude = 0;
  double lat = 0, lon = 0;
  uint32_t ageMs = 0;       // since the shown position was received
};

struct FavoriteSightings {
  FavoriteSighting slots[FAVORITES];
  uint64_t capturedMs = 0;   // monotonic clock of the capture; 0 = never
  int64_t capturedAt = 0;    // wall clock of the capture
};

// From a snapshot after mergeDisplayTargets() and before the display's
// target-type filter, so a favourite the radar page hides still counts.
void collectFavoriteSightings(const Snapshot& snapshot, uint64_t nowMs,
                              FavoriteSightings& sightings);

struct FavoriteEvent {
  int slot = 0;
  bool appeared = false;  // otherwise the state changed
  uint8_t from = FAVORITE_STATE_UNKNOWN, to = FAVORITE_STATE_UNKNOWN;
};

// Decides when a favourite is worth a message: when it appears, when it
// appears again after at least 30 minutes without any reception, and as soon
// as a reported state differs from the announced one. Position updates, a
// state that is no longer reported and a return with the announced state
// within 30 minutes are silent.
class FavoriteWatch {
 public:
  void reset();
  // The answer to "Informiere Favoriten" already lists who is visible.
  void prime(const FavoriteSightings& sightings);
  int evaluate(const FavoriteSightings& sightings, uint64_t nowMs,
               FavoriteEvent events[FAVORITES]);
 private:
  struct Slot {
    uint32_t identity = 0;
    bool announced = false;
    uint64_t lastSeenMs = 0;
    uint8_t reported = FAVORITE_STATE_UNKNOWN;
  };
  Slot slots_[FAVORITES];
};

const char* favoriteStateText(uint8_t state);
bool favoriteDataUsable(const FavoriteSightings& sightings, uint64_t nowMs);
// Name, state, altitude if reported, source, time and age, position, map link.
std::string favoriteText(const FavoriteSighting& sighting, int64_t capturedAt);
// Answer to "Informiere Favoriten".
std::vector<std::string> favoriteStatusBlocks(const FavoriteSightings& sightings);
std::vector<std::string> favoriteEventBlocks(const FavoriteSightings& sightings,
                                             const FavoriteEvent* events, int count);

// What the ntfy task does with the favourite setting and two commands.
// Enabling notifications starts the watch without a command; "Informiere
// Favoriten" additionally sends its current-state answer. "Favoriten stopp"
// ends it until the next ntfy configuration activation. Messages go to the
// configured topic as it is; the station does not check who can read it.
class FavoriteNotifier {
 public:
  void reset();                 // ntfy settings changed or switched off
  void enable();                // ntfy favorite notifications enabled in settings
  void inform(uint64_t nowMs);  // "Informiere Favoriten" received
  void stop(std::vector<std::string>& messages);  // "Favoriten stopp" received
  bool watching() const { return watching_; }
  // Text blocks to send now; empty most of the time. The caller reports
  // with delivered() whether they reached the server: after a failure the
  // same occasion produces its message again, from the data of that time.
  void step(const FavoriteSightings& sightings, uint64_t nowMs,
            std::vector<std::string>& messages);
  void delivered(bool sent);
  // The server refused the message (no permission): repeating does not help.
  // An unanswered command does not start the watch; a watch message is lost.
  void refused();
 private:
  struct State {
    FavoriteWatch watch;
    bool watching = false, informPending = false;
  };
  State before_;
  bool undo_ = false;
  FavoriteWatch watch_;
  bool watching_ = false, informPending_ = false;
  uint64_t informMs_ = 0;
};

}  // namespace flat
