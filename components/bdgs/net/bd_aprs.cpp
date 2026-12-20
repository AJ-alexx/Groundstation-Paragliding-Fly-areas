#include "bd_aprs.h"

#include <type_traits>
#include "bd_net.h"
#include "bd_state.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

namespace {
enum class Kind { Tracking, Ground, Weather, Name };
struct Report {
  Kind kind;
  uint32_t queuedMs;
  time_t timestamp;
  char id[7], prefix[4];
  float lat, lon, snr;
  union {
    struct {
      float alt, speed, climb, heading;
      int rssi;
      trck_acft_type aircraft;
      trck_state state;
      uint8_t protocol, nativeAircraft;
      bool online;
    } tracking;
    struct {
      float temp, heading, speed, gust, humidity, baro, rain1h, rain24h;
      bool hasTemp, hasHumidity, hasBaro, hasRain;
    } weather;
    char name[64];
  };
};
static_assert(std::is_trivially_copyable<Report>::value, "Queue owns no heap objects");
constexpr size_t CAPACITY = 12;
constexpr uint32_t MAX_AGE_MS = 30000;
Report queue[CAPACITY];
size_t head = 0, count = 0;
uint32_t dropped = 0;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

void push(Report& item) {
  item.queuedMs = millis();
  portENTER_CRITICAL(&mux);
  if (count == CAPACITY) {
    head = (head+1) % CAPACITY;
    --count;
    ++dropped;
  }
  queue[(head+count) % CAPACITY] = item;
  ++count;
  portEXIT_CRITICAL(&mux);
  bd_net_reevaluate();
}

bool pop(Report& item) {
  portENTER_CRITICAL(&mux);
  const bool found = count != 0;
  if (found) {
    item = queue[head];
    head = (head+1) % CAPACITY;
    --count;
  }
  portEXIT_CRITICAL(&mux);
  return found;
}
}

uint32_t bd_aprs_dropped() {
  portENTER_CRITICAL(&mux);
  const uint32_t result = dropped;
  portEXIT_CRITICAL(&mux);
  return result;
}

void bd_aprs_tracking(const trackingData& data, bool ground) {
  if (!settings.sendAPRS || !aprs.connected() || data.noTrack) return;
  Report item = {};
  item.kind = ground ? Kind::Ground : Kind::Tracking;
  snprintf(item.id, sizeof(item.id), "%s", data.devId.c_str());
  snprintf(item.prefix, sizeof(item.prefix), "%s", data.adressType.c_str());
  item.timestamp = data.timestamp;
  item.lat = data.lat;
  item.lon = data.lon;
  item.snr = data.snr;
  auto& value = item.tracking;
  value.online = data.onlineTracking;
  value.state = data.state;
  if (!ground) {
    value.alt = data.alt;
    value.speed = data.speed;
    value.climb = data.climb;
    value.heading = data.heading;
    value.rssi = data.rssi;
    value.aircraft = data.aircraftType;
    value.protocol = data.srcProto;
    value.nativeAircraft = data.nativeAircraftType;
  }
  push(item);
}

void bd_aprs_weather(const weatherData& data) {
  if (!settings.sendAPRS || !aprs.connected()) return;
  Report item = {};
  item.kind = Kind::Weather;
  snprintf(item.id, sizeof(item.id), "%s", data.devId.c_str());
  item.timestamp = data.timestamp;
  item.lat = data.lat;
  item.lon = data.lon;
  item.snr = data.snr;
  auto& value = item.weather;
  value.hasTemp = data.bTemp;
  if (data.bTemp) value.temp = data.temp;
  value.heading = data.wHeading;
  value.speed = data.wSpeed;
  value.gust = data.wGust;
  value.hasHumidity = data.bHumidity;
  if (data.bHumidity) value.humidity = data.Humidity;
  value.hasBaro = data.bBaro;
  if (data.bBaro) value.baro = data.Baro;
  value.hasRain = data.bRain;
  if (data.bRain) {
    value.rain1h = data.rain1h;
    value.rain24h = data.rain24h;
  }
  push(item);
}

void bd_aprs_name(const String& id, const char* name, float snr) {
  if (!settings.sendAPRS || !aprs.connected()) return;
  Report item = {};
  item.kind = Kind::Name;
  snprintf(item.id, sizeof(item.id), "%s", id.c_str());
  snprintf(item.name, sizeof(item.name), "%s", name);
  item.snr = snr;
  push(item);
}

void bd_aprs_drain(bool networkReady) {
  static uint32_t lastDropped = 0;
  const uint32_t losses = bd_aprs_dropped();
  if (losses != lastDropped) {
    ESP_LOGW("aprs", "Outbound telemetry dropped: %lu", (unsigned long)losses);
    lastDropped = losses;
  }
  if (networkReady && settings.sendAPRS && aprs.connected() && !aprs.ready()) return;
  Report item;
  // A slow socket gets at most one report per reception-service pass.
  for (size_t budget = 0; budget < CAPACITY && pop(item); ++budget) {
    if (!networkReady || !settings.sendAPRS || !aprs.connected() ||
        millis()-item.queuedMs >= MAX_AGE_MS) {
      portENTER_CRITICAL(&mux);
      ++dropped;
      portEXIT_CRITICAL(&mux);
      continue;
    }
    if (item.kind == Kind::Name) {
      aprs.sendNameData(item.id, item.name, item.snr);
    } else if (item.kind == Kind::Weather) {
      weatherData data = {};
      data.devId = item.id;
      data.timestamp = item.timestamp;
      data.lat = item.lat;
      data.lon = item.lon;
      data.snr = item.snr;
      const auto& value = item.weather;
      data.bTemp = value.hasTemp;
      data.temp = value.temp;
      data.wHeading = value.heading;
      data.wSpeed = value.speed;
      data.wGust = value.gust;
      data.bHumidity = value.hasHumidity;
      data.Humidity = value.humidity;
      data.bBaro = value.hasBaro;
      data.Baro = value.baro;
      data.bRain = value.hasRain;
      data.rain1h = value.rain1h;
      data.rain24h = value.rain24h;
      if (!aprs.sendWeatherData(&data)) ESP_LOGW("aprs", "Weather report not sent");
    } else {
      trackingData data = {};
      data.devId = item.id;
      data.adressType = item.prefix;
      data.timestamp = item.timestamp;
      data.lat = item.lat;
      data.lon = item.lon;
      data.snr = item.snr;
      const auto& value = item.tracking;
      data.onlineTracking = value.online;
      data.state = value.state;
      data.alt = value.alt;
      data.speed = value.speed;
      data.climb = value.climb;
      data.heading = value.heading;
      data.rssi = value.rssi;
      data.aircraftType = value.aircraft;
      data.srcProto = value.protocol;
      data.nativeAircraftType = value.nativeAircraft;
      if (item.kind == Kind::Ground) aprs.sendGroundTrackingData(&data);
      else aprs.sendTrackingData(&data);
    }
    break;
  }
}
