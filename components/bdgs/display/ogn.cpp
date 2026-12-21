#include "ogn.h"

#include <atomic>
#include <Arduino.h>
#include <WiFiClient.h>
#include <errno.h>
#include <freertos/FreeRTOS.h>
#include <lwip/sockets.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include "esp_log.h"

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static flat::OgnFavorite configured[flat::OGN_FAVORITES];
static flat::OgnPosition cached[flat::OGN_FAVORITES];
static uint32_t revision = 0;
static char statusText[96] = "OGN aus";

static void status(const char* text) {
  portENTER_CRITICAL(&mux);
  snprintf(statusText, sizeof(statusText), "%s", text);
  portEXIT_CRITICAL(&mux);
}

void ognConfigure(const flat::OgnFavorite* favorites, bool displayEnabled) {
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < flat::OGN_FAVORITES; ++i) {
    const bool enabled = displayEnabled && favorites[i].enabled;
    if (configured[i].enabled != enabled ||
        strcmp(configured[i].callsign, favorites[i].callsign)) {
      configured[i] = favorites[i];
      configured[i].enabled = enabled;
      cached[i] = flat::OgnPosition();
      ++revision;
    }
  }
  portEXIT_CRITICAL(&mux);
}

void ognRead(flat::OgnPosition* positions, char* text, size_t capacity,
             const flat::OgnFavorite* expected) {
  portENTER_CRITICAL(&mux);
  if (positions) {
    for (int i = 0; i < flat::OGN_FAVORITES; ++i)
      positions[i] = expected && (expected[i].enabled != configured[i].enabled ||
          strcmp(expected[i].callsign, configured[i].callsign)) ?
          flat::OgnPosition() : cached[i];
  }
  if (text && capacity) snprintf(text, capacity, "%s", statusText);
  portEXIT_CRITICAL(&mux);
}

static std::atomic<bool> reconnectNow{false};
void ognRequestReconnect() { reconnectNow = true; }

bool ognTick(bool networkReady, bool nightActive) {
  static WiFiClient client;
  static flat::OgnFavorite active[flat::OGN_FAVORITES];
  static uint32_t activeRevision = 0, lastAttempt = 0, lastRx = 0, lastTx = 0;
  static bool attempted = false, loggedIn = false, dropping = false;
  static char line[flat::OGN_LINE_LIMIT+1], outgoing[160];
  static size_t used = 0, sent = 0, pending = 0;
  uint32_t current;
  portENTER_CRITICAL(&mux);
  current = revision;
  if (current != activeRevision) memcpy(active, configured, sizeof(active));
  portEXIT_CRITICAL(&mux);
  if (current != activeRevision) {
    activeRevision = current;
    client.stop();
    attempted = false;
    pending = used = 0;
    dropping = loggedIn = false;
  }
  bool enabled = false;
  for (const auto& favorite : active) enabled = enabled || favorite.enabled;
  if (nightActive) {
    client.stop();
    pending = used = 0;
    dropping = loggedIn = false;
    portENTER_CRITICAL(&mux);
    for (auto& position : cached) position = flat::OgnPosition();
    portEXIT_CRITICAL(&mux);
    status(enabled ? "OGN aus: Night power saving" : "OGN aus");
    return false;
  }
  if (!enabled || !networkReady) {
    client.stop();
    pending = used = 0;
    dropping = loggedIn = false;
    status(enabled ? "OGN wartet auf WLAN / OTA-Ende" : "OGN aus");
    return enabled;
  }
  if (time(nullptr) <= 1700000000) {
    client.stop();
    pending = used = 0;
    dropping = loggedIn = false;
    status("OGN wartet auf gueltige Uhrzeit (NTP)");
    return true;
  }
  const uint32_t now = millis();
  auto fail = [&](const char* text) {
    ESP_LOGW("ogn", "%s", text);
    status(text);
    client.stop();
    lastAttempt = now;
    attempted = true;
    pending = used = 0;
    dropping = loggedIn = false;
  };
  const bool reconnect = reconnectNow.exchange(false);
  if (!client.connected()) {
    if (attempted && !reconnect && now-lastAttempt < 60000) return true;
    lastAttempt = now;
    attempted = true;
    if (!flat::ognLogin(active, outgoing, sizeof(outgoing))) {
      fail("OGN: ungueltige Favoriten-Konfiguration");
      return true;
    }
    status("OGN verbindet (nur Empfang)");
    if (!client.connect(flat::OGN_HOST, flat::OGN_PORT)) {
      fail("OGN-Verbindung fehlgeschlagen; neuer Versuch in 60s");
      return true;
    }
    lastRx = lastTx = now;
    pending = strlen(outgoing);
    sent = used = 0;
    dropping = loggedIn = false;
    status("OGN wartet auf Serverbestaetigung");
  }
  if (pending) {
    const int written = send(client.fd(), outgoing+sent, pending-sent, MSG_DONTWAIT);
    if (written > 0) {
      sent += written;
      if (sent == pending) { pending = sent = 0; lastTx = now; }
    } else if (written < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
      fail("OGN: Senden der Empfangsanmeldung fehlgeschlagen");
      return true;
    }
  }
  // Bound work per network tick; never forward OGN packets into radio/APRS uplink stores.
  for (int budget = 0; budget < 2048 && client.available(); ++budget) {
    const int byte = client.read();
    if (byte < 0) break;
    lastRx = now;
    if (byte == '\n') {
      if (!dropping) {
        line[used] = '\0';
        if (!strncmp(line, "# logresp N0CALL unverified", 27) ||
            !strncmp(line, "# logresp N0CALL verified", 25)) {
          loggedIn = true;
          status("OGN verbunden (nur Empfang; Positionen max. 3min alt)");
        } else if (line[0] != '#' && loggedIn) {
          const char* end = strchr(line, '>');
          if (end && end-line == 9) {
            for (int i = 0; i < flat::OGN_FAVORITES; ++i) {
              if (!active[i].enabled || strncmp(active[i].callsign, line, 9)) continue;
              flat::OgnPosition position;
              const auto result = flat::parseOgnPosition(line, time(nullptr), position);
              portENTER_CRITICAL(&mux);
              if (revision == activeRevision) {
                if (result == flat::OgnParseResult::Hidden) cached[i] = flat::OgnPosition();
                else if (result == flat::OgnParseResult::Position &&
                         position.timestamp >= cached[i].timestamp) cached[i] = position;
              }
              portEXIT_CRITICAL(&mux);
            }
          }
        }
      }
      used = 0;
      dropping = false;
    } else if (!dropping && byte != '\r') {
      if (byte == 0 || used == flat::OGN_LINE_LIMIT) {
        dropping = true;
        ESP_LOGD("ogn", "Discarding malformed/oversized APRS line");
      } else line[used++] = char(byte);
    }
  }
  if ((!loggedIn && now-lastAttempt > 20000) || now-lastRx > 240000 ||
      (pending && now-lastTx > 20000)) {
    fail("OGN: Server-Zeitueberschreitung; neuer Versuch in 60s");
  } else if (loggedIn && !pending && now-lastTx >= 120000) {
    strcpy(outgoing, "# keepalive\r\n");
    pending = strlen(outgoing);
    sent = 0;
    lastTx = now;
  }
  return true;
}
