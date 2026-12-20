#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

// "Jetzt aktualisieren": a double click on the station overview asks every
// online source to fetch again now instead of at its next regular time.
//
// The request only marks the sources as due. They still fetch through their
// own tasks, one after the other in the net task, with the usual guards
// (WLAN, time, free RAM, firmware update, spacing under live reception). A
// source that the service has rate-limited (HTTP 429) is left alone and
// reported as blocked. One request runs at a time: while a source of the
// previous request has not fetched yet, another double click changes nothing.

namespace flat {

constexpr uint8_t REFRESH_WEATHER = 1,  // station forecast
    REFRESH_SITES = 2,                  // launch-site forecasts
    REFRESH_WIDGETS = 4,                // weather-station widgets
    REFRESH_DHV = 8;                    // DHV-XC lists

enum class RefreshNote : uint8_t {
  None,      // nothing asked for since the start
  Running,   // asked for; at least one source has not fetched yet
  Finished,  // every source has made its attempt - not: every attempt succeeded
  NoWifi,    // refused: no WLAN, or no valid time yet
};

struct RefreshStatus {
  RefreshNote note = RefreshNote::None;
  uint8_t pending = 0;  // REFRESH_* sources still to fetch
  uint8_t blocked = 0;  // REFRESH_* sources left alone because of a rate limit
};

class RefreshRequest {
 public:
  // A double click. True: mark the sources as due now, then call triggered().
  // `pending` are the sources of an earlier request that have not fetched yet.
  bool request(bool online, uint8_t pending) {
    if (note_ == RefreshNote::Running && pending) return false;  // one at a time
    blocked_ = 0;
    if (!online) {
      note_ = RefreshNote::NoWifi;
      return false;
    }
    note_ = RefreshNote::Running;
    return true;
  }
  void triggered(uint8_t blocked) { blocked_ = blocked; }
  RefreshStatus status(uint8_t pending) {
    if (note_ == RefreshNote::Running && !pending) note_ = RefreshNote::Finished;
    RefreshStatus result;
    result.note = note_;
    result.pending = note_ == RefreshNote::Running ? pending : 0;
    result.blocked = blocked_;
    return result;
  }
 private:
  RefreshNote note_ = RefreshNote::None;
  uint8_t blocked_ = 0;
};

// One short line for the station overview; empty before the first request.
inline void refreshStatusText(const RefreshStatus& status, char* output, size_t size) {
  if (!size) return;
  output[0] = '\0';
  // Appends and cuts off at the end of the line instead of formatting with a fixed width.
  const auto add = [&](const char* text) {
    size_t used = strlen(output);
    while (*text && used + 1 < size) output[used++] = *text++;
    output[used] = '\0';
  };
  const auto names = [&](uint8_t sources) {
    if (sources & REFRESH_WEATHER) add(" Wetter");
    if (sources & REFRESH_SITES) add(" Gelaende");
    if (sources & REFRESH_WIDGETS) add(" Widgets");
    if (sources & REFRESH_DHV) add(" DHV-XC");
  };
  if (status.note == RefreshNote::NoWifi) {
    add("nicht moeglich: kein WLAN / keine Uhrzeit");
    return;
  }
  if (status.note == RefreshNote::Running) {
    add("angefordert, laeuft:");
    names(status.pending);
  } else if (status.note == RefreshNote::Finished) {
    add("Abrufe ausgefuehrt");
  } else {
    return;
  }
  if (status.blocked) {
    add(" | gesperrt:");
    names(status.blocked);
  }
}

}  // namespace flat
