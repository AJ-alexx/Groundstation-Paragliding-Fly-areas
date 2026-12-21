#include "bd_ntfy.h"

#include <Preferences.h>
#include <algorithm>
#include <atomic>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "bd_state.h"
#include "bd_net.h"
#include "bd_web.h"
#include "sites.h"
#include "display_model.h"
#include "esp_heap_caps.h"
#include "ota_gs.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace {
struct Config {
  uint32_t version = 2;
  bool enabled = false;
  bool favoritesEnabled = true;
  char server[193] = "https://ntfy.sh";
  char topic[65] = {};
  char token[161] = {};
};
struct ConfigV1 {
  uint32_t version = 1;
  bool enabled = false;
  char server[193] = "https://ntfy.sh";
  char topic[65] = {};
  char token[161] = {};
};
Config config;
flat::Notice notice;
SemaphoreHandle_t mutex = nullptr;
std::atomic<bool> ready{false};
uint32_t revision = 1;
char connection[100] = "ntfy startet";
char replyState[100] = {};
constexpr const char* REPLY_TAG = flat::NTFY_REPLY_TAG;
// Latest favourite sightings from the display publisher.
flat::FavoriteSightings latestSightings;
portMUX_TYPE sightingsMux = portMUX_INITIALIZER_UNLOCKED;
using Command = flat::NtfyCommand;

uint64_t clockMs() { return static_cast<uint64_t>(esp_timer_get_time())/1000; }

void status(const char* text, bool reply = false) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  snprintf(reply ? replyState : connection, 100, "%s", text);
  xSemaphoreGive(mutex);
}

bool validToken(const char* token) {
  if (strlen(token) > 160) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(token); *p; ++p)
    if (*p < 33 || *p > 126) return false;
  return true;
}

bool current(uint32_t value) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const bool same = revision == value && config.enabled;
  xSemaphoreGive(mutex);
  return same;
}

esp_http_client_handle_t clientFor(const Config& settings, const std::string& url) {
  esp_http_client_config_t options = {};
  options.url = url.c_str();
  options.crt_bundle_attach = esp_crt_bundle_attach;
  options.timeout_ms = 5000;
  options.buffer_size = options.buffer_size_tx = 1024;
  options.disable_auto_redirect = true;
  auto client = esp_http_client_init(&options);
  if (client && settings.token[0]) {
    const std::string auth = std::string("Bearer ")+settings.token;
    if (esp_http_client_set_header(client, "Authorization", auth.c_str()) != ESP_OK) {
      esp_http_client_cleanup(client);
      return nullptr;
    }
  }
  return client;
}

bool publish(const Config& settings, const std::string& message,
             const char* title = "Bodenstation: Antwort") {
  JsonDocument response;
  response["topic"] = settings.topic;
  response["title"] = title;
  response["message"] = message;
  response["tags"].to<JsonArray>().add(REPLY_TAG);
  std::string body;
  serializeJson(response, body);
  const std::string url = std::string(settings.server)+"/";
  auto client = clientFor(settings, url);
  int http = 0;
  if (client) {
    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    const esp_err_t opened = esp_http_client_open(client, body.size());
    size_t written = 0;
    while (opened == ESP_OK && written < body.size()) {
      const int count = esp_http_client_write(client, body.data()+written, body.size()-written);
      if (count <= 0) break;
      written += count;
    }
    if (opened == ESP_OK && written == body.size() &&
        esp_http_client_fetch_headers(client) >= 0)
      http = esp_http_client_get_status_code(client);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
  }
  if (http >= 200 && http < 300) {
    status("Rueckmeldung gesendet", true);
    return true;
  }
  char error[100];
  snprintf(error, sizeof(error), "Rueckmeldung fehlgeschlagen (HTTP %d)", http);
  status(error, true);
  ESP_LOGE("ntfy", "%s", error);
  return false;
}

// One HTTP request for the report and favourite commands. Returns what the
// server said, or transport = false when there was no HTTP answer.
flat::HttpReply request(const Config& settings, const std::string& url, const std::string& token,
                        const std::string* json) {
  flat::HttpReply reply;
  Config access = settings;
  strlcpy(access.token, token.c_str(), sizeof(access.token));
  auto client = clientFor(access, url);
  if (!client) return reply;
  bool opened = false;
  if (json) {
    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    opened = esp_http_client_open(client, json->size()) == ESP_OK;
    size_t written = 0;
    while (opened && written < json->size()) {
      const int count = esp_http_client_write(client, json->data()+written, json->size()-written);
      if (count <= 0) { opened = false; break; }
      written += count;
    }
  } else {
    opened = esp_http_client_open(client, 0) == ESP_OK;
  }
  if (opened && esp_http_client_fetch_headers(client) >= 0) {
    reply.status = esp_http_client_get_status_code(client);
    reply.transport = reply.status > 0;
    char buffer[256];
    const int count = esp_http_client_read(client, buffer, sizeof(buffer));
    if (count > 0) reply.body.assign(buffer, count);
  }
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  return reply;
}

bool validId(const char* id) {
  if (!id || !*id || strlen(id) > 64) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(id); *p; ++p)
    if (!isalnum(*p) && *p != '_' && *p != '-') return false;
  return true;
}

void event(uint32_t generation, const std::string& line,
           time_t baseline, std::string& cursor, std::string (&recent)[32], unsigned& index,
           std::vector<std::string>& replies, std::vector<Command>& commands) {
  JsonDocument document;
  if (deserializeJson(document, line) || !document.is<JsonObject>()) {
    ESP_LOGW("ntfy", "Invalid ntfy event");
    status("Ungueltige ntfy-Antwort");
    return;
  }
  if (strcmp(document["event"] | "", "message") || !current(generation)) return;
  const char* id = document["id"] | "";
  if (!validId(id)) { status("Ungueltige ntfy-Nachrichten-ID"); return; }
  cursor = id;
  const int64_t sent = document["time"] | int64_t(0);
  if (sent < baseline) return;
  for (const auto& seen : recent) if (seen == id) return;
  recent[index++ % 32] = id;
  for (JsonVariantConst tag : document["tags"].as<JsonArrayConst>())
    if (strcmp(tag | "", REPLY_TAG) == 0) return;
  if (!document["message"].is<const char*>()) {
    replies.emplace_back("Keine Textnachricht erhalten. Sende Hilfe.");
    return;
  }
  const JsonString text = document["message"].as<JsonString>();
  const flat::ParsedNotice parsed = flat::parseNotice(std::string(text.c_str(), text.size()));
  if (parsed.command == flat::NoticeCommand::Help) {
    replies.emplace_back(flat::ntfyHelp());
    return;
  }
  if (parsed.command == flat::NoticeCommand::Invalid) {
    replies.push_back(parsed.error);
    return;
  }
  if (parsed.command != flat::NoticeCommand::Message &&
      parsed.command != flat::NoticeCommand::Stop) {
    // Answered by the ntfy task after this poll; the display stays as it is.
    commands.push_back({parsed.command, sent});
    return;
  }
  const uint64_t ageMs = static_cast<uint64_t>(std::max<int64_t>(0, time(nullptr)-sent))*1000;
  if (parsed.command == flat::NoticeCommand::Message && ageMs >= parsed.durationMs) {
    replies.emplace_back("Nachricht ist bereits abgelaufen und wird nicht angezeigt.");
    return;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  if (revision != generation || !config.enabled) {
    xSemaphoreGive(mutex);
    return;
  }
  ++notice.revision;
  notice.durationMs = parsed.command == flat::NoticeCommand::Stop ? 0 : parsed.durationMs-ageMs;
  notice.startedMs = clockMs();
  notice.alternate = parsed.alternate;
  snprintf(notice.text, sizeof(notice.text), "%s", parsed.text.c_str());
  xSemaphoreGive(mutex);
  replies.emplace_back(parsed.command == flat::NoticeCommand::Stop ?
      "Stopp erhalten. Die normale Ansicht wird fortgesetzt." :
      "Nachricht erhalten, wird ausgefuehrt.");
}

bool poll(const Config& settings, uint32_t generation, time_t baseline,
          std::string& cursor, std::string (&recent)[32], unsigned& index,
          std::vector<Command>& commands) {
  const std::string since = cursor.empty() ? std::to_string(baseline) : cursor;
  const std::string url = std::string(settings.server)+"/"+settings.topic+"/json?poll=1&since="+since;
  auto client = clientFor(settings, url);
  if (!client) { status("Kein Speicher fuer ntfy-HTTPS"); return false; }
  const esp_err_t opened = esp_http_client_open(client, 0);
  bool ok = false;
  std::vector<std::string> replies;
  if (opened == ESP_OK && esp_http_client_fetch_headers(client) >= 0 &&
      esp_http_client_get_status_code(client) == 200) {
    status("ntfy verbunden");
    char buffer[512];
    std::string line;
    bool oversized = false, tooLarge = false;
    int count = 0;
    const uint64_t started = clockMs();
    do {
      count = esp_http_client_read(client, buffer, sizeof(buffer));
      for (int i = 0; i < count && replies.size()+commands.size() < 8; ++i) {
        if (buffer[i] == '\n') {
          if (!oversized && !line.empty())
            event(generation, line, baseline, cursor, recent, index, replies, commands);
          line.clear();
          oversized = false;
        } else if (line.size() < 8192) line += buffer[i];
        else { oversized = tooLarge = true; }
      }
    } while (count > 0 && replies.size()+commands.size() < 8 && current(generation) &&
             clockMs()-started < 30000);
    if (!oversized && !line.empty() && current(generation))
      event(generation, line, baseline, cursor, recent, index, replies, commands);
    ok = count >= 0 && (replies.size()+commands.size() >= 8 ||
        esp_http_client_is_complete_data_received(client)) && !tooLarge;
    if (!ok) {
      status(tooLarge ? "ntfy-Ereignis zu gross" : "ntfy-Abruf unvollstaendig");
      ESP_LOGW("ntfy", "Incomplete or oversized ntfy response");
    }
  } else {
    char error[100];
    snprintf(error, sizeof(error), "ntfy: HTTP %d / %s",
             esp_http_client_get_status_code(client), esp_err_to_name(opened));
    status(error);
    ESP_LOGW("ntfy", "%s", error);
  }
  esp_http_client_close(client);
  esp_http_client_cleanup(client);
  for (const auto& reply : replies) {
    // Long answers (the help) go out in parts that the push path does not cut.
    for (const auto& part : flat::ntfyTextParts(reply))
      if (!current(generation) || !publish(settings, part)) break;
  }
  return ok;
}

// Every request is its own net-task turn, so pilot forwarding and other
// fetches get their turn between the parts of a long answer.
class Io : public flat::NtfyIo {
 public:
  Io(const Config& settings, uint32_t generation) : settings_(settings), generation_(generation) {}
  flat::HttpReply post(const std::string& url, const std::string& token,
                       const std::string& json) override {
    return run(url, token, &json);
  }
  uint64_t nowMs() override { return clockMs(); }
  int64_t epoch() override { return time(nullptr); }
  void wait(uint32_t ms) override {
    for (uint32_t waited = 0; waited < ms && active(); waited += 500)
      vTaskDelay(pdMS_TO_TICKS(500));
  }
  bool active() override { return current(generation_); }
 private:
  flat::HttpReply run(const std::string& url, const std::string& token, const std::string* json) {
    flat::HttpReply reply;
    bd_net_run([&]() { if (!ota_gs_busy()) reply = request(settings_, url, token, json); });
    return reply;
  }
  const Config& settings_;
  uint32_t generation_;
};

class Data : public flat::NtfyData {
 public:
  bool sitesBlocks(int day, std::vector<std::string>& blocks) override {
    // The answer is built completely before it is sent; it lives in PSRAM.
    if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 768*1024) return false;
    settings_lock();
    const double latitude = ::settings.latitude, longitude = ::settings.longitude;
    settings_unlock();
    const bool stationValid = isRequiredSetupComplete() &&
        flat::validPosition(latitude, longitude);
    return sitesReportBlocks(latitude, longitude, stationValid, day, blocks);
  }
  void sightings(flat::FavoriteSightings& output) override {
    portENTER_CRITICAL(&sightingsMux);
    output = latestSightings;
    portEXIT_CRITICAL(&sightingsMux);
  }
  void status(const char* text) override { ::status(text, true); }
};

void runNtfy(void*) {
  uint32_t generation = 0;
  std::string cursor, recent[32];
  unsigned index = 0;
  time_t baseline = 0;
  static flat::NtfyResponder responder;
  for (;;) {
    Config settings;
    xSemaphoreTake(mutex, portMAX_DELAY);
    settings = config;
    const uint32_t value = revision;
    xSemaphoreGive(mutex);
    if (!settings.enabled || value != generation) responder.reset();
    if (!settings.enabled) status("ntfy ausgeschaltet");
    else if (!wifiConnected) status("ntfy wartet auf WLAN");
    else if (time(nullptr) < 1700000000) status("ntfy wartet auf Uhrzeit");
    else {
      if (value != generation) {
        generation = value;
        baseline = time(nullptr);
        cursor.clear();
        for (auto& id : recent) id.clear();
        responder.configure(settings.favoritesEnabled);
      }
      bool ok = false;
      std::vector<Command> commands;
      const bool ran = bd_net_run([&]() {
        if (ota_gs_busy()) {
          status("ntfy wartet auf Sensor-Update");
          return;
        }
        ok = poll(settings, generation, baseline, cursor, recent, index, commands);
      });
      if (!ran) status("ntfy: Netzwerk beschaeftigt");
      if (current(generation)) {
        Io io(settings, generation);
        Data data;
        responder.run(io, data, {settings.server, settings.topic, settings.token}, commands);
      }
      for (int i = 0; i < (ok ? 5 : 15) && current(generation); ++i)
        vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
}

void ntfyBegin(bool resetSettings) {
  mutex = xSemaphoreCreateMutex();
  if (!mutex) { ESP_LOGE("ntfy", "Cannot allocate mutex"); return; }
  Preferences storage;
  if (!storage.begin("flat_ntfy", false)) {
    status("ntfy-Einstellungen nicht verfuegbar");
    ESP_LOGE("ntfy", "Cannot open settings");
    return;
  }
  if (resetSettings) {
    if (!storage.clear()) ESP_LOGE("ntfy", "Cannot reset settings");
  } else if (storage.isKey("config")) {
    const size_t length = storage.getBytesLength("config");
    Config loaded;
    bool valid = false;
    if (length == sizeof(loaded) &&
        storage.getBytes("config", &loaded, sizeof(loaded)) == sizeof(loaded)) {
      loaded.server[192] = loaded.topic[64] = loaded.token[160] = '\0';
      valid = loaded.version == 2;
      if (valid) config = loaded;
    } else if (length == sizeof(ConfigV1)) {
      ConfigV1 previous;
      valid = storage.getBytes("config", &previous, sizeof(previous)) == sizeof(previous);
      previous.server[192] = previous.topic[64] = previous.token[160] = '\0';
      if (valid && previous.version == 1) {
        config.enabled = previous.enabled;
        snprintf(config.server, sizeof(config.server), "%s", previous.server);
        snprintf(config.topic, sizeof(config.topic), "%s", previous.topic);
        snprintf(config.token, sizeof(config.token), "%s", previous.token);
      } else valid = false;
    }
    if (!valid || !flat::validNtfyServer(config.server) ||
        (config.topic[0] && !flat::validNtfyTopic(config.topic)) ||
        !validToken(config.token) || (config.enabled && !config.topic[0])) {
      ESP_LOGE("ntfy", "Invalid stored configuration; ntfy remains disabled");
      config = Config();
    }
  }
  storage.end();
  if (xTaskCreate(runNtfy, "ntfy", 10240, nullptr, 1, nullptr) != pdPASS) {
    status("ntfy-Task konnte nicht gestartet werden");
    ESP_LOGE("ntfy", "Cannot start task");
  } else ready = true;
}

void ntfyReadSettings(JsonDocument& response, bool includeSecret) {
  if (!mutex) { response["ntfyStatus"] = "ntfy nicht verfuegbar"; return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  response["ntfyEnabled"] = config.enabled;
  response["ntfyFavoritesEnabled"] = config.favoritesEnabled;
  response["ntfyServer"] = config.server;
  response["ntfyTopic"] = config.topic;
  response["ntfyTokenSet"] = config.token[0] != '\0';
  if (includeSecret) response["ntfyToken"] = config.token;
  xSemaphoreGive(mutex);
  response["ntfyStatus"] = ntfyStatus();
}

bool ntfySaveSettings(JsonVariantConst request, String& error) {
  if (!mutex || !ready) { error = "ntfy-Dienst nicht verfuegbar"; return false; }
  const char* server = request["ntfyServer"], *topic = request["ntfyTopic"];
  const char* token = request["ntfyToken"];
  if (!request["ntfyEnabled"].is<bool>() || !request["ntfyClearToken"].is<bool>() ||
      !server || !topic || !token || !flat::validNtfyServer(server) ||
      (*topic && !flat::validNtfyTopic(topic)) || !validToken(token) ||
      (request["ntfyEnabled"].as<bool>() && !*topic)) {
    error = "ntfy: HTTPS-Server, Thema (1-64 Zeichen) und Token pruefen.";
    return false;
  }
  xSemaphoreTake(mutex, portMAX_DELAY);
  Config next = config;
  next.enabled = request["ntfyEnabled"];
  if (request["ntfyFavoritesEnabled"].is<bool>())
    next.favoritesEnabled = request["ntfyFavoritesEnabled"].as<bool>();
  snprintf(next.server, sizeof(next.server), "%s", server);
  snprintf(next.topic, sizeof(next.topic), "%s", topic);
  if (request["ntfyClearToken"].as<bool>()) next.token[0] = '\0';
  if (*token) snprintf(next.token, sizeof(next.token), "%s", token);
  Preferences storage;
  const bool opened = storage.begin("flat_ntfy", false);
  const bool saved = opened && storage.putBytes("config", &next, sizeof(next)) == sizeof(next);
  if (opened) storage.end();
  if (saved) {
    config = next;
    ++revision;
    notice.durationMs = 0;
    ++notice.revision;
    replyState[0] = '\0';
  }
  xSemaphoreGive(mutex);
  if (!saved) error = "ntfy-Einstellungen konnten nicht gespeichert werden.";
  return saved;
}

String ntfyStatus() {
  if (!mutex) return "ntfy nicht verfuegbar";
  char text[204];
  xSemaphoreTake(mutex, portMAX_DELAY);
  snprintf(text, sizeof(text), "%s%s%s", connection, replyState[0] ? "; " : "", replyState);
  xSemaphoreGive(mutex);
  return text;
}

uint32_t ntfyDisplayState() {
  if (!mutex) return 0;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const uint32_t state = notice.revision*2+(flat::noticeVisible(notice, clockMs()) ? 1 : 0);
  xSemaphoreGive(mutex);
  return state;
}

void ntfyReadNotice(flat::Notice& output) {
  if (!mutex) { output = flat::Notice(); return; }
  xSemaphoreTake(mutex, portMAX_DELAY);
  output = notice;
  output.visible = flat::noticeVisible(notice, clockMs());
  xSemaphoreGive(mutex);
}

void ntfyFavoriteSightings(const flat::FavoriteSightings& latest) {
  portENTER_CRITICAL(&sightingsMux);
  latestSightings = latest;
  portEXIT_CRITICAL(&sightingsMux);
}
