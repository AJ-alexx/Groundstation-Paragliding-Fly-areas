#include "favorite_watch.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace flat {
namespace {

uint32_t hashText(uint32_t hash, const char* text) {
  for (; *text; ++text) hash = (hash ^ static_cast<unsigned char>(*text)) * 16777619u;
  return (hash ^ 0xFF) * 16777619u;
}

int ognProtocol(const char* callsign) {
  return !strncmp(callsign, "FNT", 3) ? 0 : !strncmp(callsign, "OGN", 3) ? 2 : 1;
}

// The radio target is the device behind this slot's OGN callsign.
bool sameDevice(const OgnFavorite& favorite, const Target& target) {
  if (!favorite.enabled || !favorite.callsign[0]) return false;
  const int protocol = ognProtocol(favorite.callsign);
  return (target.protocol == protocol && !strcmp(favorite.callsign+3, target.id)) ||
      !strcmp(favorite.callsign+3, target.sourceIds[protocol]);
}

uint8_t radioState(const Target& target) {
  if (target.airborne) return FAVORITE_STATE_FLYING;
  const bool fanet = target.protocol == 0 || (target.sourceMask & 1);
  if (fanet && target.groundState > 0 && target.groundState < 16)
    return uint8_t(FAVORITE_STATE_GROUND + target.groundState);
  return isPedestrian(target) ? FAVORITE_STATE_WALKING : FAVORITE_STATE_GROUND;
}

void copyText(char* output, size_t capacity, const char* text) {
  size_t used = 0;
  while (text[used] && used+1 < capacity) { output[used] = text[used]; ++used; }
  output[used] = '\0';
}

std::string coordinate(double value) {
  char text[400];  // room for any double, so nothing is ever cut
  snprintf(text, sizeof(text), "%.5f", value);
  return text;
}

uint64_t seenAt(const FavoriteSightings& sightings, const FavoriteSighting& sighting) {
  return sightings.capturedMs > sighting.ageMs ? sightings.capturedMs - sighting.ageMs : 0;
}

}  // namespace

void collectFavoriteSightings(const Snapshot& snapshot, uint64_t nowMs,
                              FavoriteSightings& sightings) {
  sightings = FavoriteSightings();
  sightings.capturedMs = nowMs;
  sightings.capturedAt = snapshot.now;
  const DisplayConfig& config = snapshot.config;
  for (int i = 0; i < FAVORITES; ++i) {
    FavoriteSighting& sighting = sightings.slots[i];
    const Favorite& favorite = config.favorites[i];
    const bool ogn = config.ogn[i].enabled && config.ogn[i].callsign[0];
    sighting.configured = favorite.match[0] || ogn;
    if (!sighting.configured) continue;
    copyText(sighting.name, sizeof(sighting.name),
             favorite.label[0] ? favorite.label :
             favorite.match[0] ? favorite.match : config.ogn[i].callsign);
    sighting.identity = hashText(hashText(2166136261u, favorite.match),
                                 ogn ? config.ogn[i].callsign : "");
  }
  // Every radio target belongs to at most one slot: the first whose address
  // list or name matches it, else the first whose OGN callsign is its device.
  for (int j = 0; j < snapshot.targetCount; ++j) {
    const Target& target = snapshot.targets[j];
    int slot = favoriteRank(config, target);
    for (int i = 0; slot == FAVORITES && i < FAVORITES; ++i)
      if (sameDevice(config.ogn[i], target)) slot = i;
    if (slot == FAVORITES) continue;
    FavoriteSighting& sighting = sightings.slots[slot];
    if (sighting.matches < 255) ++sighting.matches;
    if (sighting.visible && sighting.ageMs <= target.ageMs) continue;
    sighting.visible = true;
    sighting.state = radioState(target);
    sighting.sources = target.sourceMask ? uint8_t(target.sourceMask & 7)
                                         : uint8_t(1u << (target.protocol % 3));
    // Ground tracking carries no altitude; a stored one would be from an earlier flight.
    sighting.hasAltitude = target.airborne && isfinite(target.altitude);
    sighting.altitude = target.altitude;
    sighting.lat = target.lat;
    sighting.lon = target.lon;
    sighting.ageMs = target.ageMs;
  }
  for (int i = 0; i < FAVORITES; ++i) {
    FavoriteSighting& sighting = sightings.slots[i];
    const OgnFavorite& favorite = config.ogn[i];
    if (!sighting.configured || sighting.visible || !favorite.enabled ||
        !ognFresh(snapshot.ogn[i], snapshot.now)) continue;
    // A callsign entered twice belongs to its first slot, as on the OGN pages.
    bool duplicate = false;
    for (int k = 0; k < i; ++k)
      duplicate = duplicate ||
          (config.ogn[k].enabled && !strcmp(config.ogn[k].callsign, favorite.callsign));
    if (duplicate) continue;
    const OgnPosition& position = snapshot.ogn[i];
    sighting.visible = true;
    sighting.state = position.state == OgnFlightState::Flying ? FAVORITE_STATE_FLYING :
        position.state == OgnFlightState::Ground ? FAVORITE_STATE_GROUND : FAVORITE_STATE_UNKNOWN;
    sighting.sources = FAVORITE_SOURCE_OGN;
    sighting.hasAltitude = position.hasAltitude;
    sighting.altitude = position.altitude;
    sighting.lat = position.lat;
    sighting.lon = position.lon;
    const int64_t age = snapshot.now - position.timestamp;
    sighting.ageMs = age > 0 ? uint32_t(age)*1000u : 0;
  }
}

void FavoriteWatch::reset() {
  for (Slot& slot : slots_) slot = Slot();
}

void FavoriteWatch::prime(const FavoriteSightings& sightings) {
  reset();
  for (int i = 0; i < FAVORITES; ++i) {
    const FavoriteSighting& sighting = sightings.slots[i];
    Slot& slot = slots_[i];
    slot.identity = sighting.identity;
    if (!sighting.configured || !sighting.visible) continue;
    slot.announced = true;
    slot.reported = sighting.state;
    slot.lastSeenMs = seenAt(sightings, sighting);
  }
}

int FavoriteWatch::evaluate(const FavoriteSightings& sightings, uint64_t nowMs,
                            FavoriteEvent events[FAVORITES]) {
  int count = 0;
  if (!favoriteDataUsable(sightings, nowMs)) return 0;
  for (int i = 0; i < FAVORITES; ++i) {
    const FavoriteSighting& sighting = sightings.slots[i];
    Slot& slot = slots_[i];
    if (!sighting.configured || slot.identity != sighting.identity) {
      slot = Slot();
      slot.identity = sighting.identity;
    }
    if (!sighting.configured || !sighting.visible) continue;
    const uint64_t seenMs = seenAt(sightings, sighting);
    if (!slot.announced ||
        (seenMs > slot.lastSeenMs && seenMs - slot.lastSeenMs >= FAVORITE_REPEAT_MS)) {
      FavoriteEvent& event = events[count++];
      event = FavoriteEvent();
      event.slot = i;
      event.appeared = true;
      event.to = sighting.state;
      slot.announced = true;
      slot.reported = sighting.state;
    } else if (sighting.state != FAVORITE_STATE_UNKNOWN && sighting.state != slot.reported) {
      // Every reported change counts, at once. "Not reported" is no state.
      FavoriteEvent& event = events[count++];
      event = FavoriteEvent();
      event.slot = i;
      event.from = slot.reported;
      event.to = sighting.state;
      slot.reported = sighting.state;
    }
    if (seenMs > slot.lastSeenMs) slot.lastSeenMs = seenMs;
  }
  return count;
}

bool favoriteDataUsable(const FavoriteSightings& sightings, uint64_t nowMs) {
  return sightings.capturedMs && nowMs >= sightings.capturedMs &&
      nowMs - sightings.capturedMs <= FAVORITE_DATA_MAX_AGE_MS;
}

const char* favoriteStateText(uint8_t state) {
  switch (state) {
    case FAVORITE_STATE_UNKNOWN: return "Zustand nicht gemeldet";
    case FAVORITE_STATE_FLYING: return "fliegend";
    case FAVORITE_STATE_GROUND: return "am Boden";
    case FAVORITE_STATE_WALKING: return "zu Fu\xC3\x9F";
    case FAVORITE_STATE_GROUND+2: return "am Boden, im Fahrzeug";
    case FAVORITE_STATE_GROUND+3: return "am Boden, auf dem Fahrrad";
    case FAVORITE_STATE_GROUND+4: return "am Boden, im Boot";
    case FAVORITE_STATE_GROUND+8: return "am Boden, braucht eine Mitfahrgelegenheit";
    case FAVORITE_STATE_GROUND+9: return "am Boden, gut gelandet";
    case FAVORITE_STATE_GROUND+12: return "am Boden, braucht technische Hilfe";
    case FAVORITE_STATE_GROUND+13: return "am Boden, braucht medizinische Hilfe";
    case FAVORITE_STATE_GROUND+14: return "am Boden, Notruf";
    case FAVORITE_STATE_GROUND+15: return "am Boden, automatischer Notruf";
    default: return "am Boden, sonstiger Zustand";
  }
}

std::string favoriteText(const FavoriteSighting& sighting, int64_t capturedAt) {
  char text[240];
  std::string result = std::string(sighting.name) + ": " + favoriteStateText(sighting.state);
  result += "\n";
  if (sighting.hasAltitude) {
    snprintf(text, sizeof(text), "H\xC3\xB6he %ld m \xC2\xB7 ", lroundf(sighting.altitude));
    result += text;
  } else {
    result += "H\xC3\xB6he nicht gemeldet \xC2\xB7 ";
  }
  if (sighting.sources & FAVORITE_SOURCE_OGN) {
    result += "Quelle OGN (Internet)";
  } else {
    result += "Quelle Funk (";
    const char* names[3] = {"FANET", "FLARM", "ADS-L"};
    bool first = true;
    for (int i = 0; i < 3; ++i) {
      if (!(sighting.sources & (1u << i))) continue;
      if (!first) result += ", ";
      result += names[i];
      first = false;
    }
    result += ")";
  }
  const unsigned age = sighting.ageMs/1000;
  const time_t stamp = static_cast<time_t>(capturedAt - age);
  struct tm local = {};
  char clock[16] = "";
  if (capturedAt > 1700000000 && localtime_r(&stamp, &local))
    strftime(clock, sizeof(clock), "%H:%M:%S", &local);
  result += "\nStand ";
  if (clock[0]) result += std::string(clock) + " Uhr, ";
  if (age < 120) snprintf(text, sizeof(text), "vor %u s", age);
  else snprintf(text, sizeof(text), "vor %u min", age/60);
  result += text;
  // A link the reader opens himself; the station asks no map service.
  const std::string lat = coordinate(sighting.lat), lon = coordinate(sighting.lon);
  result += "\nPosition " + lat + ", " + lon + "\nhttps://www.openstreetmap.org/?mlat=" + lat +
      "&mlon=" + lon + "#map=15/" + lat + "/" + lon;
  if (sighting.matches > 1) {
    snprintf(text, sizeof(text), "\nHinweis: %u empfangene Funkziele passen auf diesen Favoriten; "
             "gezeigt ist das zuletzt empfangene.", unsigned(sighting.matches));
    result += text;
  }
  return result;
}

std::vector<std::string> favoriteStatusBlocks(const FavoriteSightings& sightings) {
  std::vector<std::string> blocks;
  int configured = 0, visible = 0;
  for (const FavoriteSighting& sighting : sightings.slots) {
    configured += sighting.configured;
    visible += sighting.configured && sighting.visible;
  }
  char text[200];
  if (!configured) {
    blocks.push_back("Favoriten: In den Display-Einstellungen ist kein Favorit eingerichtet. "
                     "Die Beobachtung ist eingeschaltet und meldet Favoriten, sobald welche "
                     "eingerichtet und sichtbar sind.");
    return blocks;
  }
  if (!visible)
    snprintf(text, sizeof(text), "Favoriten: Jetzt ist keiner der %d eingerichteten Favoriten "
             "per Funk oder OGN sichtbar.", configured);
  else
    snprintf(text, sizeof(text), "Favoriten: Jetzt %s %d von %d eingerichteten sichtbar "
             "(Empfang in den letzten 3 Minuten).", visible == 1 ? "ist" : "sind", visible,
             configured);
  blocks.push_back(text);
  for (const FavoriteSighting& sighting : sightings.slots)
    if (sighting.configured && sighting.visible)
      blocks.push_back(favoriteText(sighting, sightings.capturedAt));
  blocks.push_back("Beobachtung eingeschaltet: Nachricht, wenn ein Favorit auftaucht oder sein "
                   "Zustand wechselt. \"Favoriten stopp\" schaltet sie aus.\n"
                   "Hinweis: Wer dieses ntfy-Thema lesen kann, sieht diese Standorte.");
  return blocks;
}

std::vector<std::string> favoriteEventBlocks(const FavoriteSightings& sightings,
                                             const FavoriteEvent* events, int count) {
  std::vector<std::string> blocks;
  for (int i = 0; i < count; ++i) {
    const FavoriteEvent& event = events[i];
    if (event.slot < 0 || event.slot >= FAVORITES) continue;
    std::string head;
    if (event.appeared) head = "Favorit sichtbar";
    else head = std::string("Zustand ge\xC3\xA4ndert (vorher: ") + favoriteStateText(event.from) + ")";
    blocks.push_back(head + "\n" + favoriteText(sightings.slots[event.slot], sightings.capturedAt));
  }
  return blocks;
}

void FavoriteNotifier::reset() { *this = FavoriteNotifier(); }

void FavoriteNotifier::enable() {
  reset();
  watching_ = true;
}

void FavoriteNotifier::inform(uint64_t nowMs) {
  informPending_ = true;
  informMs_ = nowMs;
}

void FavoriteNotifier::stop(std::vector<std::string>& messages) {
  messages.push_back(watching_ || informPending_
      ? "Favoriten-Beobachtung ausgeschaltet. Es werden keine Favoriten mehr gemeldet."
      : "Die Favoriten-Beobachtung war nicht eingeschaltet.");
  watching_ = informPending_ = false;
  watch_.reset();
}

void FavoriteNotifier::delivered(bool sent) {
  if (!sent && undo_) {
    watch_ = before_.watch;
    watching_ = before_.watching;
    informPending_ = before_.informPending;
  }
  undo_ = false;
}

void FavoriteNotifier::refused() {
  if (undo_ && before_.informPending) {
    watch_ = before_.watch;
    watching_ = before_.watching;
    informPending_ = false;
  }
  undo_ = false;
}

void FavoriteNotifier::step(const FavoriteSightings& sightings, uint64_t nowMs,
                            std::vector<std::string>& messages) {
  undo_ = false;
  if (!watching_ && !informPending_) return;
  before_.watch = watch_;
  before_.watching = watching_;
  before_.informPending = informPending_;
  undo_ = true;
  if (informPending_ && (nowMs < informMs_ || nowMs - informMs_ > FAVORITE_INFORM_MAX_AGE_MS)) {
    // Could not be answered for a quarter of an hour: not answered later by surprise.
    informPending_ = false;
    before_.informPending = false;
    if (!watching_) { undo_ = false; return; }
  }
  if (informPending_) {
    informPending_ = false;
    if (!favoriteDataUsable(sightings, nowMs)) {
      messages.push_back("Favoriten: Die Station hat gerade keine aktuellen Empfangsdaten "
                         "(Display ausgeschaltet oder Station startet noch). "
                         "Die Beobachtung ist nicht eingeschaltet; bitte sp\xC3\xA4ter erneut senden.");
      watching_ = false;
      watch_.reset();
      return;
    }
    const std::vector<std::string> blocks = favoriteStatusBlocks(sightings);
    messages.insert(messages.end(), blocks.begin(), blocks.end());
    watch_.prime(sightings);
    watching_ = true;
    return;
  }
  FavoriteEvent events[FAVORITES];
  const int count = watch_.evaluate(sightings, nowMs, events);
  const std::vector<std::string> blocks = favoriteEventBlocks(sightings, events, count);
  messages.insert(messages.end(), blocks.begin(), blocks.end());
}

}  // namespace flat
