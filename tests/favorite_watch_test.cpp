// Host test for "Informiere Favoriten" / "Favoriten stopp": who counts as one
// favourite, when a message is due and that the watch is off until asked for.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "favorite_watch.h"

using namespace flat;

namespace {
const int64_t NOW = 1700031600;
const uint64_t MIN = 60000;

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
std::string joined(const std::vector<std::string>& blocks) {
  std::string all;
  for (const std::string& block : blocks) all += block + "\n\n";
  return all;
}

Snapshot& freshSnapshot() {
  static Snapshot* snapshot = new Snapshot();
  *snapshot = Snapshot();
  snapshot->now = NOW;
  snapshot->stationValid = true;
  return *snapshot;
}

Target& addTarget(Snapshot& snapshot, const char* id, int protocol, bool airborne,
                  uint32_t ageMs = 5000) {
  Target& target = snapshot.targets[snapshot.targetCount++];
  target = Target();
  snprintf(target.id, sizeof(target.id), "%s", id);
  target.protocol = uint8_t(protocol);
  target.airborne = airborne;
  target.groundState = airborne ? 16 : 1;
  target.lat = 47.12345;
  target.lon = 11.54321;
  target.altitude = 1834.4f;
  target.ageMs = ageMs;
  return target;
}

void setOgn(Snapshot& snapshot, int slot, const char* callsign) {
  snapshot.config.ogn[slot].enabled = true;
  snprintf(snapshot.config.ogn[slot].callsign, sizeof(snapshot.config.ogn[slot].callsign), "%s",
           callsign);
}

void ognPosition(Snapshot& snapshot, int slot, int ageSeconds, OgnFlightState state) {
  OgnPosition& position = snapshot.ogn[slot];
  position = OgnPosition();
  position.available = true;
  position.timestamp = NOW - ageSeconds;
  position.lat = 46.5;
  position.lon = 10.25;
  position.hasAltitude = true;
  position.altitude = 950;
  position.state = state;
}

// FANET, FLARM and ADS-L of one linked identity plus its OGN callsign are one
// favourite; nothing else is merged into it.
void testIdentity() {
  Snapshot& snapshot = freshSnapshot();
  char reason[96];
  assert(normalizeFavorite("FANET:11AAAA,FLARM:DDBBBB,ADSL:CCCCCC", snapshot.config.favorites[0].match,
                           sizeof(snapshot.config.favorites[0].match), reason, sizeof(reason)));
  snprintf(snapshot.config.favorites[0].label, sizeof(snapshot.config.favorites[0].label), "Anna");
  setOgn(snapshot, 0, "FLRDDBBBB");
  snprintf(snapshot.config.favorites[1].match, sizeof(snapshot.config.favorites[1].match), "Bernd");
  setOgn(snapshot, 2, "FNT22CCCC");  // slot with an OGN callsign only
  // Anna on three channels, somebody unknown flying right next to her with a similar name.
  addTarget(snapshot, "11AAAA", 0, true, 9000);
  addTarget(snapshot, "DDBBBB", 1, true, 2000);
  addTarget(snapshot, "CCCCCC", 2, true, 4000);
  Target& stranger = addTarget(snapshot, "99EEEE", 0, true);
  snprintf(stranger.name, sizeof(stranger.name), "Anna 2");
  ognPosition(snapshot, 0, 20, OgnFlightState::Unknown);
  mergeDisplayTargets(snapshot);
  assert(snapshot.targetCount == 2);
  FavoriteSightings sightings;
  collectFavoriteSightings(snapshot, 1000000, sightings);
  const FavoriteSighting& anna = sightings.slots[0];
  assert(anna.configured && anna.visible && anna.matches == 1 && !strcmp(anna.name, "Anna"));
  assert(anna.sources == 7 && anna.state == FAVORITE_STATE_FLYING && anna.ageMs == 2000);
  assert(anna.hasAltitude && anna.lat == 47.12345);
  // The radio reception wins; the OGN position of the same person adds no second entry.
  assert(sightings.slots[1].configured && !sightings.slots[1].visible);
  assert(sightings.slots[2].configured && !sightings.slots[2].visible);
  for (int i = 3; i < FAVORITES; ++i) assert(!sightings.slots[i].configured);
  std::vector<std::string> blocks = favoriteStatusBlocks(sightings);
  std::string text = joined(blocks);
  assert(blocks.size() == 3 && has(blocks[0], "ist 1 von 3 eingerichteten sichtbar"));
  assert(has(blocks[1], "Anna: fliegend") && has(blocks[1], "H\xC3\xB6he 1834 m"));
  assert(has(blocks[1], "Quelle Funk (FANET, FLARM, ADS-L)"));
  assert(has(blocks[1], "vor 2 s") && has(blocks[1], "Position 47.12345, 11.54321"));
  assert(has(blocks[1], "https://www.openstreetmap.org/?mlat=47.12345&mlon=11.54321#map=15/47.12345/11.54321"));
  assert(!has(text, "Bernd") && !has(text, "Anna 2") && !has(text, "46.5"));

  // Without radio reception the OGN position of the slot is used; OGN never says "flying".
  Snapshot& ognOnly = freshSnapshot();
  snprintf(ognOnly.config.favorites[0].label, sizeof(ognOnly.config.favorites[0].label), "Anna");
  snprintf(ognOnly.config.favorites[0].match, sizeof(ognOnly.config.favorites[0].match), "FLARM:DDBBBB");
  setOgn(ognOnly, 0, "FLRDDBBBB");
  setOgn(ognOnly, 1, "FLRDDBBBB");  // the same callsign entered twice
  setOgn(ognOnly, 2, "FNT22CCCC");
  ognPosition(ognOnly, 0, 125, OgnFlightState::Unknown);
  ognPosition(ognOnly, 1, 125, OgnFlightState::Unknown);
  ognPosition(ognOnly, 2, 181, OgnFlightState::Ground);  // older than three minutes
  mergeDisplayTargets(ognOnly);
  collectFavoriteSightings(ognOnly, 1000000, sightings);
  assert(sightings.slots[0].visible && sightings.slots[0].sources == FAVORITE_SOURCE_OGN);
  assert(sightings.slots[0].state == FAVORITE_STATE_UNKNOWN && sightings.slots[0].ageMs == 125000);
  assert(!sightings.slots[1].visible && !sightings.slots[2].visible);
  blocks = favoriteStatusBlocks(sightings);
  assert(has(blocks[1], "Anna: Zustand nicht gemeldet") && has(blocks[1], "H\xC3\xB6he 950 m"));
  assert(has(blocks[1], "Quelle OGN (Internet)") && has(blocks[1], "vor 2 min"));
  assert(has(blocks[1], "Position 46.50000, 10.25000"));

  // The device behind a slot's OGN callsign is the same person when it is received by radio.
  Snapshot& device = freshSnapshot();
  setOgn(device, 2, "FNT22CCCC");
  addTarget(device, "22CCCC", 0, false);
  ognPosition(device, 2, 10, OgnFlightState::Ground);
  mergeDisplayTargets(device);
  collectFavoriteSightings(device, 1000000, sightings);
  assert(sightings.slots[2].visible && sightings.slots[2].sources == 1);
  assert(sightings.slots[2].state == FAVORITE_STATE_WALKING && !sightings.slots[2].hasAltitude);
  assert(has(favoriteText(sightings.slots[2], NOW), "FNT22CCCC: zu Fu\xC3\x9F\nH\xC3\xB6he nicht gemeldet"));

  // Two different devices that carry the favourite's name stay one entry and are pointed out.
  Snapshot& twins = freshSnapshot();
  snprintf(twins.config.favorites[0].match, sizeof(twins.config.favorites[0].match), "Bernd");
  snprintf(addTarget(twins, "110001", 0, true, 8000).name, 49, "Bernd");
  snprintf(addTarget(twins, "110002", 0, false, 3000).name, 49, "Bernd");
  mergeDisplayTargets(twins);
  collectFavoriteSightings(twins, 1000000, sightings);
  assert(sightings.slots[0].matches == 2 && sightings.slots[0].ageMs == 3000);
  assert(has(favoriteText(sightings.slots[0], NOW), "2 empfangene Funkziele passen"));

  // Nobody visible, nobody configured.
  Snapshot& quiet = freshSnapshot();
  snprintf(quiet.config.favorites[0].match, sizeof(quiet.config.favorites[0].match), "Bernd");
  collectFavoriteSightings(quiet, 1000000, sightings);
  blocks = favoriteStatusBlocks(sightings);
  assert(has(blocks[0], "keiner der 1 eingerichteten Favoriten") && !has(joined(blocks), "Position"));
  collectFavoriteSightings(freshSnapshot(), 1000000, sightings);
  assert(has(favoriteStatusBlocks(sightings)[0], "kein Favorit eingerichtet"));
}

FavoriteSightings seen(uint64_t nowMs, bool visible, uint8_t state, uint32_t ageMs = 0) {
  FavoriteSightings sightings;
  sightings.capturedMs = nowMs;
  sightings.capturedAt = NOW;
  FavoriteSighting& slot = sightings.slots[0];
  slot.configured = true;
  slot.identity = 7;
  snprintf(slot.name, sizeof(slot.name), "Anna");
  slot.visible = visible;
  slot.state = state;
  slot.ageMs = ageMs;
  return sightings;
}

void testWatch() {
  FavoriteWatch watch;
  FavoriteEvent events[FAVORITES];
  uint64_t t = 10*MIN;
  // Primed with nobody visible: the first sighting is announced once.
  watch.prime(seen(t, false, 0));
  assert(watch.evaluate(seen(t, false, 0), t, events) == 0);
  t += 10000;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_FLYING), t, events) == 1);
  assert(events[0].appeared && events[0].slot == 0 && events[0].to == FAVORITE_STATE_FLYING);
  // Position updates with the same state are silent, for hours.
  for (int i = 0; i < 400; ++i) {
    t += 30000;
    assert(watch.evaluate(seen(t, true, FAVORITE_STATE_FLYING), t, events) == 0);
  }
  // Gone for 29 min 59 s and back with the same state: silent.
  const uint64_t last = t;
  t += 10*MIN;
  assert(watch.evaluate(seen(t, false, 0), t, events) == 0);
  t = last + 30*MIN - 1000;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_FLYING), t, events) == 0);
  // The gap counts from the last reception, also when the display still listed the old position.
  const uint64_t again = t;
  t = again + 30*MIN + 2*MIN;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_FLYING, 3*MIN), t, events) == 0);  // received 29 min after
  t += 1000;
  assert(watch.evaluate(seen(t, false, 0), t, events) == 0);
  // Exactly 30 minutes without reception: announced again.
  const uint64_t base = again + 29*MIN;
  t = base + 30*MIN;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_FLYING), t, events) == 1 && events[0].appeared);
  // Back after a short gap with another state: reported at once, exactly once.
  t += 5*MIN;
  assert(watch.evaluate(seen(t, false, 0), t, events) == 0);
  t += 5*MIN;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_WALKING), t, events) == 1);
  assert(!events[0].appeared && events[0].from == FAVORITE_STATE_FLYING &&
         events[0].to == FAVORITE_STATE_WALKING);
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_WALKING), t, events) == 0);
  // Every further reported change is a message, without any waiting time.
  t += 10000;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_FLYING), t, events) == 1);
  assert(events[0].from == FAVORITE_STATE_WALKING && events[0].to == FAVORITE_STATE_FLYING);
  t += 10000;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_GROUND+13), t, events) == 1);
  std::vector<std::string> blocks =
      favoriteEventBlocks(seen(t, true, FAVORITE_STATE_GROUND+13), events, 1);
  assert(blocks.size() == 1 && has(blocks[0], "Zustand ge\xC3\xA4ndert (vorher: fliegend)"));
  assert(has(blocks[0], "Anna: am Boden, braucht medizinische Hilfe"));
  // A state that is no longer reported (OGN instead of radio) is no change,
  // and the reported state coming back afterwards is none either.
  for (int i = 0; i < 10; ++i) {
    t += 30000;
    assert(watch.evaluate(seen(t, true, FAVORITE_STATE_UNKNOWN), t, events) == 0);
  }
  t += 10000;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_GROUND+13), t, events) == 0);

  // Editing the slot starts over: the new person is announced.
  FavoriteSightings other = seen(t, true, FAVORITE_STATE_FLYING);
  other.slots[0].identity = 8;
  assert(watch.evaluate(other, t, events) == 1 && events[0].appeared);
  // Old data from a stopped display publisher never triggers anything.
  watch.reset();
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_FLYING), t + FAVORITE_DATA_MAX_AGE_MS + 1,
                        events) == 0);
  assert(watch.evaluate(FavoriteSightings(), t, events) == 0);

  // Primed with a visible favourite: no second message for it.
  watch.prime(seen(t, true, FAVORITE_STATE_FLYING));
  t += 10000;
  assert(watch.evaluate(seen(t, true, FAVORITE_STATE_FLYING), t, events) == 0);
}

// Off until enabled or "Informiere Favoriten", on until "Favoriten stopp" or
// reset(); the notifier does not ask who can read the topic.
void testNotifier() {
  FavoriteNotifier notifier;
  std::vector<std::string> out;
  uint64_t t = 5*MIN;
  // Off by default: nothing is sent, whoever is visible and whatever changes.
  assert(!notifier.watching());
  for (uint8_t state : {FAVORITE_STATE_FLYING, FAVORITE_STATE_WALKING, FAVORITE_STATE_GROUND}) {
    t += 10000;
    notifier.step(seen(t, true, state), t, out);
    notifier.delivered(true);
    assert(out.empty() && !notifier.watching());
  }

  // The command: current state with the reader notice, then the watch runs.
  notifier.inform(t);
  assert(!notifier.watching());  // on only once the answer is produced
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  notifier.delivered(true);
  assert(out.size() == 3 && has(out[1], "Anna: fliegend") && has(out[1], "openstreetmap.org"));
  assert(has(out[2], "Beobachtung eingeschaltet") && notifier.watching());
  assert(has(out[2], "Wer dieses ntfy-Thema lesen kann, sieht diese Standorte"));
  out.clear();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  assert(out.empty());

  // Sending the command again lists the state again.
  notifier.inform(t);
  notifier.step(seen(t, false, 0), t, out);
  assert(out.size() == 2 && has(out[0], "keiner der 1") && notifier.watching());
  out.clear();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_GROUND), t, out);
  assert(out.size() == 1 && has(out[0], "Favorit sichtbar\nAnna: am Boden"));
  out.clear();

  // The 30-minute rule is unchanged: 29 minutes away is silent, 30 is announced.
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_GROUND), t, out);
  t += 29*MIN;
  notifier.step(seen(t, true, FAVORITE_STATE_GROUND), t, out);
  assert(out.empty());
  t += 30*MIN;
  notifier.step(seen(t, true, FAVORITE_STATE_GROUND), t, out);
  assert(out.size() == 1 && has(out[0], "Favorit sichtbar"));
  out.clear();
  notifier.stop(out);
  out.clear();

  // A message that did not reach the server is produced again; a delivered one is not.
  notifier.inform(t);
  notifier.step(seen(t, false, 0), t, out);
  notifier.delivered(false);
  assert(out.size() == 2 && !notifier.watching());
  out.clear();
  notifier.step(seen(t, false, 0), t, out);
  notifier.delivered(true);
  assert(out.size() == 2 && notifier.watching());
  out.clear();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  notifier.delivered(false);
  assert(out.size() == 1 && has(out[0], "Favorit sichtbar"));
  out.clear();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_GROUND), t, out);
  notifier.delivered(true);
  assert(out.size() == 1 && has(out[0], "Favorit sichtbar\nAnna: am Boden"));
  out.clear();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_GROUND), t, out);
  notifier.delivered(true);
  assert(out.empty());
  notifier.stop(out);
  out.clear();

  // The server refuses the answer to the command: the watch does not start
  // and the command is not repeated behind the user's back.
  notifier.inform(t);
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  notifier.refused();
  assert(out.size() == 3 && !notifier.watching());
  out.clear();
  for (int i = 0; i < 5; ++i) {
    t += 10000;
    notifier.step(seen(t, true, FAVORITE_STATE_WALKING), t, out);
    notifier.delivered(true);
  }
  assert(out.empty() && !notifier.watching());
  // A refused watch message is lost; the watch itself stays as the user set it.
  notifier.inform(t);
  notifier.step(seen(t, false, 0), t, out);
  notifier.delivered(true);
  out.clear();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  notifier.refused();
  assert(out.size() == 1 && notifier.watching());
  out.clear();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  notifier.delivered(true);
  assert(out.empty());
  notifier.stop(out);
  out.clear();

  // A command that could not be answered for 15 minutes is dropped, not
  // answered by surprise later.
  notifier.inform(t);
  for (int i = 0; i < 3; ++i) {
    notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
    notifier.delivered(false);
    assert(out.size() == 3 && !notifier.watching());
    out.clear();
    t += 5*MIN;
  }
  t += 1;
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  notifier.delivered(true);
  assert(out.empty() && !notifier.watching());
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_GROUND), t, out);
  assert(out.empty() && !notifier.watching());

  // "Favoriten stopp" ends the watch only.
  notifier.inform(t);
  notifier.step(seen(t, false, 0), t, out);
  assert(notifier.watching());
  out.clear();
  notifier.stop(out);
  assert(out.size() == 1 && has(out[0], "Favoriten-Beobachtung ausgeschaltet") && !notifier.watching());
  out.clear();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  assert(out.empty());
  notifier.stop(out);
  assert(has(out[0], "war nicht eingeschaltet"));
  out.clear();
  // Stop also cancels a command that is not answered yet.
  notifier.inform(t);
  notifier.stop(out);
  out.clear();
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  assert(out.empty() && !notifier.watching());

  // No current reception data (display off): said so, watch stays off.
  notifier.inform(t);
  notifier.step(FavoriteSightings(), t, out);
  assert(out.size() == 1 && has(out[0], "keine aktuellen Empfangsdaten") && !notifier.watching());
  out.clear();
  // The saved setting starts watching without sending the command first.
  notifier.enable();
  t += 10000;
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  assert(out.size() == 1 && has(out[0], "Anna: fliegend") && notifier.watching());
  out.clear();
  notifier.reset();

  // Restart or saved ntfy settings (reset): off again, also a pending command
  // and a running watch; nothing switches it on but a new command.
  notifier.inform(t);
  notifier.reset();
  notifier.step(seen(t, true, FAVORITE_STATE_FLYING), t, out);
  assert(out.empty() && !notifier.watching());
  notifier.inform(t);
  notifier.step(seen(t, false, 0), t, out);
  notifier.delivered(true);
  assert(notifier.watching());
  out.clear();
  notifier.reset();
  for (int i = 0; i < 5; ++i) {
    t += 10000;
    notifier.step(seen(t, true, i % 2 ? FAVORITE_STATE_FLYING : FAVORITE_STATE_GROUND), t, out);
    notifier.delivered(true);
  }
  assert(out.empty() && !notifier.watching());
}
}  // namespace

int main() {
  testIdentity();
  testWatch();
  testNotifier();
  printf("favorite watch ok\n");
}
