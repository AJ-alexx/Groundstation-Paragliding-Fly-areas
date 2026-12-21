#include "dhv.h"
#include "dhv_json.h"
#include "fetch_policy.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <functional>
#include <map>
#include <new>
#include <string>
#include <vector>

// Host stand-ins for the firmware services dhv.cpp uses. All flights are
// invented fixtures in the shape the official widget reads, never live values.
#define CONFIG_APP_PROJECT_VER "test"
using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1;
// Values of ESP-IDF 5.5 (esp_http_client.h, esp_tls_errors.h).
constexpr int ESP_ERR_HTTP_EAGAIN = 0x7007, ESP_ERR_HTTP_CONNECT = 0x7002;
constexpr int ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME = 0x8001,
    ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST = 0x8004, ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT = 0x8006,
    ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED = 0x801A, ESP_ERR_MBEDTLS_SSL_READ_FAILED = 0x801D;
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, MALLOC_CAP_INTERNAL = 4;
constexpr int portMAX_DELAY = -1, pdTRUE = 1;
using SemaphoreHandle_t = int*;
static int semaphore = 0, lockDepth = 0, cleanups = 0, receiveTicks = 0, delays = 0, redirections = 0;
static bool wifiConnected = true, otaUploadInProgress = false, otaBusy = false, displayOn = true;
static bool runNetwork = true, takeMutex = true;
static bool trackingActive = false;
static size_t freeInternal = 100000;
static int failAllocation = -1, allocationCount = 0;
static uint32_t clockMs = 1000;
static int64_t clockUs = 0, readUs = 0;
static time_t clockTime = 1800000000;
static std::map<void*, size_t> allocations;
static std::function<void()> duringDownload;

static uint32_t millis() { return clockMs; }
static time_t mockTime(time_t*) { return clockTime; }
static int64_t esp_timer_get_time() { return clockUs; }
static int pdMS_TO_TICKS(int ms) { return ms; }
static void vTaskDelay(int ticks) { assert(ticks == 1000 && lockDepth == 0); ++delays; }
static SemaphoreHandle_t xSemaphoreCreateMutex() { return &semaphore; }
static int xSemaphoreTake(SemaphoreHandle_t handle, int) {
  assert(handle);
  if (!takeMutex) return 0;
  assert(lockDepth++ == 0);
  return pdTRUE;
}
static void xSemaphoreGive(SemaphoreHandle_t handle) { assert(handle && --lockDepth == 0); }
static bool ota_gs_busy() { return otaBusy; }
static bool displayIsEnabled() { return displayOn; }
static bool displayTrackingActive() { return trackingActive; }
static void bd_net_receive_tick() { ++receiveTicks; }
static bool bd_net_call(void (*fn)(void*), void* context, uint32_t timeout) {
  // As long as the widget and forecast downloads wait: the net task may be
  // in an upload of received data. Never with the lock held.
  assert(timeout == 4000 && lockDepth == 0);
  if (!runNetwork) return false;
  fn(context);
  return true;
}
static char lastLog[400], lastWarning[400];
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGI(tag, ...) snprintf(lastLog, sizeof(lastLog), __VA_ARGS__)
#define ESP_LOGW(tag, ...) snprintf(lastWarning, sizeof(lastWarning), __VA_ARGS__)

struct Answer {
  int http = 200;
  std::string body;
  int64_t length = -2;  // -2 = Content-Length of body, -1 = the connection ends before a header
  bool complete = true;
  int waits = 0;        // socket steps of 5 s that pass before the header arrives
  esp_err_t open = ESP_OK;
  int layer = 0, tls = 0, certificate = 0, socketError = 0;  // what the transport recorded
};
static std::deque<Answer> answers;
static std::vector<std::string> requested;
struct esp_http_client_config_t {
  const char* url;
  const char* user_agent;
  esp_err_t (*crt_bundle_attach)(void*);
  int timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect;
};
struct Client {
  Answer answer;
  size_t offset = 0;
  bool header = false;
};
using esp_http_client_handle_t = Client*;
static esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }
static const char* esp_err_to_name(esp_err_t code) {
  return code == ESP_ERR_HTTP_CONNECT ? "ESP_ERR_HTTP_CONNECT" : "ESP_FAIL";
}
static Client* esp_http_client_init(const esp_http_client_config_t* options) {
  assert(options->crt_bundle_attach && options->disable_auto_redirect);
  assert(options->timeout_ms == 5000 && options->buffer_size_tx == 1024);
  assert(!strncmp(options->url, "https://api.dhv.de/xc//fli/flights?navpars=", 43));
  assert(!strncmp(options->user_agent, "xiaoBreezeGSflat/test (+https://github.com/", 43));
  requested.push_back(options->url);
  return new Client();
}
static esp_err_t esp_http_client_set_header(Client*, const char* name, const char* value) {
  assert(!strcmp(name, "Accept") && !strcmp(value, "application/json"));
  return ESP_OK;
}
static int esp_http_client_get_errno(Client* client) { return client->answer.socketError; }
static esp_err_t esp_http_client_get_and_clear_last_tls_error(Client* client, int* code, int* flags) {
  *code = client->answer.tls;
  *flags = client->answer.certificate;
  return client->answer.layer;
}
static esp_err_t esp_http_client_open(Client* client, int) {
  assert(lockDepth == 0);
  if (answers.empty()) return ESP_FAIL;
  client->answer = answers.front();
  client->offset = 0;
  client->header = false;
  answers.pop_front();
  if (client->answer.open != ESP_OK) return client->answer.open;
  if (duringDownload) {
    auto hook = duringDownload;
    duringDownload = nullptr;
    hook();
  }
  return ESP_OK;
}
static int64_t esp_http_client_fetch_headers(Client* client) {
  if (client->answer.waits) {  // as ESP-IDF: nothing arrived within timeout_ms
    --client->answer.waits;
    clockUs += 5000000;
    return -ESP_ERR_HTTP_EAGAIN;
  }
  if (client->answer.length == -1) return ESP_FAIL;
  client->header = true;
  return client->answer.length == -2 ? int64_t(client->answer.body.size()) : client->answer.length;
}
// As ESP-IDF: -1 until a status line has been read.
static int esp_http_client_get_status_code(Client* client) {
  return client->header ? client->answer.http : -1;
}
static esp_err_t esp_http_client_set_redirection(Client*) { ++redirections; return ESP_OK; }
static esp_err_t esp_http_client_clear_response_buffer(Client*) { return ESP_OK; }
static int esp_http_client_read(Client* client, char* output, int capacity) {
  clockUs += readUs;
  const auto count = std::min(client->answer.body.size()-client->offset, size_t(capacity));
  memcpy(output, client->answer.body.data()+client->offset, count);
  client->offset += count;
  return int(count);
}
static bool esp_http_client_is_complete_data_received(Client* client) {
  return client->answer.complete && client->offset == client->answer.body.size();
}
static void esp_http_client_close(Client*) {}
static void esp_http_client_cleanup(Client* client) { ++cleanups; delete client; }
static void* heap_caps_malloc(size_t size, int capabilities) {
  assert(capabilities == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));  // no internal fallback
  if (allocationCount++ == failAllocation) return nullptr;
  void* memory = malloc(size);
  assert(memory);
  allocations[memory] = size;
  return memory;
}
static size_t heap_caps_get_free_size(uint32_t caps) {
  return caps == (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) ? freeInternal : 100000;
}
static size_t heap_caps_get_minimum_free_size(uint32_t) { return 90000; }
static size_t heap_caps_get_largest_free_block(uint32_t) { return 80000; }
static void trackedFree(void* memory) {
  if (memory) { assert(allocations.erase(memory) == 1); free(memory); }
}

static std::map<std::string, std::string> nvs;
static bool nvsOpens = true, nvsWrites = true;
static int nvsCommits = 0;
struct Preferences {
  bool begin(const char* name, bool readOnly) {
    assert(!strcmp(name, "flat_dhv") && !readOnly);
    return nvsOpens;
  }
  bool clear() { nvs.clear(); return true; }
  bool isKey(const char* key) { return nvs.count(key) != 0; }
  size_t getBytesLength(const char* key) { return nvs[key].size(); }
  size_t getBytes(const char* key, void* output, size_t size) {
    memcpy(output, nvs[key].data(), size);
    return size;
  }
  size_t putBytes(const char* key, const void* data, size_t size) {
    if (!nvsWrites) return 0;
    nvs[key].assign(static_cast<const char*>(data), size);
    ++nvsCommits;
    return size;
  }
  void end() {}
};

#define free trackedFree
#define time mockTime
#include "dhv_runtime.inc"
#undef time
#undef free

static std::string flights(const char* date, int count, int firstId, int points,
                           const char* club = "Testverein e.V.") {
  std::string text;
  for (int i = 0; i < count; ++i) {
    char row[512];
    snprintf(row, sizeof(row),
        "%s{\"IDFlight\":\"%d\",\"FirstName\":\"Pilot\",\"LastName\":\"Nr%d\",\"ClubName\":\"%s\","
        "\"FlightDate\":\"%s\",\"FlightStartTime\":\"%s 11:00:00\",\"FlightEndTime\":\"%s 13:30:00\","
        "\"FlightDuration\":\"9000\",\"TakeoffWaypointName\":\"Testberg\","
        "\"BestTaskDistance\":\"50000\",\"BestTaskPoints\":\"%d.25\",\"Ignored\":{\"deep\":[1,2,3]}}",
        i ? "," : "", firstId+i, firstId+i, club, date, date, date, points-i);
    text += row;
  }
  return text;
}

static Answer list(const std::string& rows, long total = -1) {
  Answer answer;
  answer.body = "{\"success\":true," +
      (total >= 0 ? "\"meta\":{\"totalCount\":" + std::to_string(total) + "}," : std::string()) +
      "\"data\":[" + rows + "]}";
  return answer;
}

static bool save(const char* json, std::string* message = nullptr) {
  JsonDocument request;
  assert(!deserializeJson(request, json));
  char error[128] = {};
  const bool saved = dhvSaveSettings(request.as<JsonVariantConst>(), error, sizeof(error));
  assert(saved == !error[0] && lockDepth == 0);
  if (message) *message = error;
  return saved;
}

static std::string setting(const char* key) {
  JsonDocument response;
  dhvReadSettings(response);
  assert(lockDepth == 0);
  return response[key].is<const char*>() ? response[key].as<const char*>() : "<missing>";
}

static void reboot(bool reset = false) {
  if (state) {
    trackedFree(state);
    state = nullptr;
  }
  assert(allocations.empty() && lockDepth == 0);
  answers.clear();
  requested.clear();
  failAllocation = -1;
  allocationCount = 0;
  dhvBegin(reset);
}

static flat::Snapshot locked() {
  flat::Snapshot snapshot;
  dhvRead(snapshot.dhv);
  assert(dhvLock(snapshot));
  return snapshot;
}

int main() {
  // Nothing stored: no club, no request, and the settings are still reported.
  reboot();
  assert(state && setting("dhvClub1").empty() && setting("dhvLabel2").empty());
  assert(setting("dhvClub3").empty() && setting("dhvClub5").empty());
  assert(setting("dhvStatus1").empty());
  dhvTick();
  assert(requested.empty());
  flat::DhvView view;
  dhvRead(view);
  assert(flat::dhvPageCount(view) == 1 && view.pages[flat::DHV_GENERAL] == 1);

  // Invalid settings never reach NVS.
  std::string error;
  const char* invalid[] = {
      "{\"dhvClub1\":\"5\",\"dhvLabel1\":\"\",\"dhvClub2\":\"\"}",
      "{\"dhvClub1\":5,\"dhvLabel1\":\"\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}",
      "{\"dhvClub1\":\"Testverein\",\"dhvLabel1\":\"\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}",
      "{\"dhvClub1\":\"5&x=1\",\"dhvLabel1\":\"\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}",
      "{\"dhvClub1\":\"\",\"dhvLabel1\":\"Name ohne ID\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}",
      "{\"dhvClub1\":\"5\",\"dhvLabel1\":\" Rand\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}",
      "{\"dhvClub1\":\"5\",\"dhvLabel1\":\"a\\tb\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}",
      "{\"dhvClub1\":\"5\",\"dhvLabel1\":\"0123456789012345678901234567890123456789012345678\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}",
      "{\"dhvClub1\":\"5\",\"dhvLabel1\":\"\",\"dhvClub2\":\"5\",\"dhvLabel2\":\"\"}"};
  for (const char* json : invalid) assert(!save(json, &error) && error.find("DHV-XC") == 0);
  assert(!nvsCommits && nvs.empty() && setting("dhvClub1").empty());

  // Saved means committed: both clubs survive a restart unchanged.
  const char* both = "{\"dhvClub1\":\"54321\",\"dhvLabel1\":\"Mein Club\",\"dhvClub2\":\"-45\","
      "\"dhvLabel2\":\"G\\u00e4ste\",\"cmd\":\"save_dhv\"}";
  assert(save(both) && nvsCommits == 1 && nvs["config"].size() == sizeof(flat::DhvConfig));
  reboot();
  assert(setting("dhvClub1") == "54321" && setting("dhvLabel1") == "Mein Club");
  assert(setting("dhvClub2") == "-45" && setting("dhvLabel2") == "G\xC3\xA4ste");
  // A failed commit is reported and changes nothing, in NVS or in use.
  nvsWrites = false;
  const char* single = "{\"dhvClub1\":\"900\",\"dhvLabel1\":\"\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}";
  assert(!save(single, &error) && error.find("NVS") != std::string::npos);
  nvsWrites = true;
  nvsOpens = false;
  assert(!save(single, &error) && error.find("NVS") != std::string::npos);
  nvsOpens = true;
  takeMutex = false;
  assert(!save(single, &error) && error.find("beschaeftigt") != std::string::npos);
  takeMutex = true;
  assert(nvsCommits == 1 && setting("dhvClub1") == "54321" && setting("dhvClub2") == "-45");

  // No request without Internet, time, a running display, or during OTA.
  wifiConnected = false; dhvTick(); wifiConnected = true;
  clockTime = 1000; dhvTick(); clockTime = 1800000000;
  otaBusy = true; dhvTick(); otaBusy = false;
  otaUploadInProgress = true; dhvTick(); otaUploadInProgress = false;
  displayOn = false; dhvTick(); displayOn = true;
  assert(requested.empty() && !cleanups);
  auto waiting = locked();
  assert(waiting.dhv.pages[0] == 1 && !waiting.dhv.clubs[0].data && !waiting.dhv.clubs[0].error[0]);
  assert(!strcmp(waiting.dhv.clubs[0].id, "54321") && !strcmp(waiting.dhv.clubs[0].label, "Mein Club"));
  dhvUnlock();

  // First club: seven flights on the newest day, complete after one request.
  answers.push_back(list(flights("2026-07-12", 7, 100, 90)+","+flights("2026-07-05", 3, 200, 50), 400));
  dhvTick();
  char url[flat::DHV_URL_CAPACITY];
  assert(flat::dhvUrl("54321", 0, url, sizeof(url)));
  assert(requested.size() == 1 && requested[0] == url && cleanups == 1 && receiveTicks > 0);
  assert(requested[0].find("&clubid=54321") != std::string::npos && !delays);
  auto shown = locked();
  assert(shown.dhv.pages[0] == 2 && shown.dhv.pages[1] == 1);
  const auto& first = shown.dhv.clubs[0];
  assert(first.data && first.data->latest == 7 && first.data->shown == 7 && first.data->count == 10);
  assert(!strcmp(first.data->name, "Testverein e.V.") && first.fetched == clockTime && !first.error[0]);
  assert(!first.loading && !shown.dhv.clubs[1].data);
  dhvUnlock();
  assert(setting("dhvStatus1").find("Verein laut DHV-XC: Testverein e.V. | 7 Fluege am 12.07.2026 | Stand ") == 0);
  assert(setting("dhvStatus2") == "Wartet auf Internet / NTP-Uhrzeit / Display");

  // The second club follows on the next pass; a list naming two clubs is refused.
  answers.push_back(list(flights("2026-07-11", 2, 300, 20)+","+flights("2026-07-11", 1, 310, 5, "Fremdverein")));
  dhvTick();
  assert(requested.size() == 2 && requested[1].find("&clubid=-45") != std::string::npos);
  assert(setting("dhvStatus2").find("mehrere Vereine") != std::string::npos);
  shown = locked();
  assert(!shown.dhv.clubs[1].data && strstr(shown.dhv.clubs[1].error, "mehrere Vereine"));
  assert(!strcmp(shown.dhv.clubs[1].label, "G\xC3\xA4ste") && shown.dhv.clubs[0].data);
  dhvUnlock();

  // Nothing is fetched again before its time: 5 min after an error, 30 min after success.
  dhvTick();
  clockMs += flat::DHV_RETRY_MS-1;
  dhvTick();
  assert(requested.size() == 2);
  clockMs += 1;
  // Without a total from the service only an empty answer ends the list.
  answers.push_back(list(flights("2026-07-11", 2, 300, 20, "Zweiter Verein")));
  answers.push_back(list(""));
  delays = 0;
  dhvTick();
  assert(requested.size() == 4 && requested[2].find("&clubid=-45") != std::string::npos);
  assert(requested[3].find("%22start%22%3A2%2C") != std::string::npos && delays == 1);
  assert(setting("dhvStatus2").find("Verein laut DHV-XC: Zweiter Verein | 2 Fluege am 11.07.2026") == 0);
  dhvTick();
  assert(requested.size() == 4);

  // A failed refresh keeps the last list and says so.
  clockMs += flat::DHV_REFRESH_MS;
  clockTime += 1800;
  Answer down;
  down.http = 503;
  down.body = "<html>";
  answers.push_back(down);
  dhvTick();
  assert(requested.size() == 5 && requested[4].find("&clubid=54321") != std::string::npos);
  shown = locked();
  assert(shown.dhv.clubs[0].data && shown.dhv.clubs[0].data->latest == 7);
  assert(!strcmp(shown.dhv.clubs[0].error, "DHV-XC HTTP 503: Serverfehler"));
  assert(shown.dhv.clubs[0].fetched == clockTime-1800);
  dhvUnlock();
  assert(setting("dhvStatus1").find("| Letzter Abruf: DHV-XC HTTP 503") != std::string::npos);
  // A club without any flight is a result, not an error: one page that says so.
  answers.push_back(list("", 0));
  dhvTick();
  assert(requested.size() == 6 && requested[5].find("&clubid=-45") != std::string::npos);
  assert(setting("dhvStatus2").find("keine Fluege gefunden") != std::string::npos);
  shown = locked();
  assert(shown.dhv.clubs[1].data && !shown.dhv.clubs[1].data->count && shown.dhv.pages[1] == 1);
  assert(!shown.dhv.clubs[1].error[0]);
  dhvUnlock();

  // One club alone. The service returns fewer flights than asked for: the rest
  // is requested behind what arrived, until the thirteenth flight shows that
  // the day had more than the twelve that are shown.
  reboot();
  assert(save(single));
  answers.push_back(list(flights("2026-07-12", 10, 1000, 400), 35));
  answers.push_back(list(flights("2026-07-12", 10, 1010, 390), 35));
  delays = 0;
  dhvTick();
  char second[flat::DHV_URL_CAPACITY];
  assert(flat::dhvUrl("900", 10, second, sizeof(second)));
  assert(requested.size() == 2 && requested[1] == second && delays == 1);
  // The serial log states what the refresh needed, measured around the refresh itself.
  assert(strstr(lastLog, "Club 900: list updated; 2 request(s), largest answer "));
  assert(strstr(lastLog, "Internal heap free 100000 -> 100000, lowest since boot 90000 -> 90000"));
  shown = locked();
  assert(shown.dhv.clubs[0].data->latest == 12 && shown.dhv.pages[0] == 2 && !shown.dhv.pages[1]);
  assert(shown.dhv.clubs[0].data->truncated && shown.dhv.clubs[0].data->flights[11].id == 1011);
  dhvUnlock();
  assert(setting("dhvStatus1").find("| mehr als 12 Fluege am 12.07.2026, die besten 12 werden gezeigt |") !=
         std::string::npos && setting("dhvStatus2").empty());
  // A later part fails: the complete older list stays, no half day is shown.
  clockMs += flat::DHV_REFRESH_MS;
  answers.push_back(list(flights("2026-07-13", 10, 2000, 400), 60));
  Answer broken = list(flights("2026-07-13", 10, 2010, 390), 60);
  broken.complete = false;
  answers.push_back(broken);
  dhvTick();
  shown = locked();
  assert(!strcmp(shown.dhv.clubs[0].data->flights[0].date, "2026-07-12"));
  assert(strstr(shown.dhv.clubs[0].error, "unvollstaendig"));
  dhvUnlock();
  // More than twelve flights that are not ordered by points: the best twelve
  // cannot be told, so nothing new is shown.
  clockMs += flat::DHV_RETRY_MS;
  answers.push_back(list(flights("2026-07-14", 6, 3100, 40)+","+flights("2026-07-14", 7, 3200, 90), 50));
  dhvTick();
  shown = locked();
  assert(!strcmp(shown.dhv.clubs[0].data->flights[0].date, "2026-07-12"));
  assert(strstr(shown.dhv.clubs[0].error, "nicht nach Punkten sortiert"));
  dhvUnlock();

  // Network task busy: a short retry instead of the five-minute error pause.
  clockMs += flat::DHV_RETRY_MS;
  runNetwork = false;
  dhvTick();
  runNetwork = true;
  // The page keeps its list and its last real error; the short wait is no news.
  assert(setting("dhvStatus1").find("Netzwerk beschaeftigt") == std::string::npos);
  assert(setting("dhvStatus1").find("nicht nach Punkten sortiert") != std::string::npos);
  size_t count = requested.size();
  clockMs += flat::DHV_BUSY_MS-1;
  dhvTick();
  assert(requested.size() == count);
  clockMs += 1;
  answers.push_back(list(flights("2026-07-14", 1, 3000, 9), 1));
  dhvTick();
  assert(requested.size() == count+1 && setting("dhvStatus1").find("1 Flug am 14.07.2026") != std::string::npos);

  // Transport limits: redirects followed, oversized / late / missing answers refused.
  const auto attempt = [&](Answer answer, const char* expected) {
    clockMs += flat::DHV_REFRESH_MS;
    clockUs = 0;
    answers.clear();
    answers.push_back(answer);
    if (answer.http == 301) answers.push_back(list(flights("2026-07-15", 1, 4000, 9), 1));
    const int before = cleanups;
    dhvTick();
    assert(cleanups == before+1 && lockDepth == 0);
    const std::string status = setting("dhvStatus1");
    if (status.find(expected) == std::string::npos) {
      fprintf(stderr, "expected '%s' in '%s'\n", expected, status.c_str());
      assert(false);
    }
  };
  Answer moved;
  moved.http = 301;
  attempt(moved, "1 Flug am 15.07.2026");
  assert(redirections == 1);
  Answer huge = list(flights("2026-07-16", 1, 5000, 9));
  huge.length = flat::DHV_BODY_LIMIT+1;
  attempt(huge, "groesser als 128 KiB");
  Answer chunked = list(flights("2026-07-16", 1, 5000, 9), 1);
  chunked.length = 0;
  attempt(chunked, "1 Flug am 16.07.2026");
  Answer endless;
  endless.body.assign(flat::DHV_BODY_LIMIT+1, ' ');
  endless.length = 0;
  attempt(endless, "groesser als 128 KiB");
  Answer wrongLength = list(flights("2026-07-17", 1, 6000, 9));
  wrongLength.length = 5;
  attempt(wrongLength, "laenger als angekuendigt");
  // No HTTP status at all. The board reported this as "HTTP -1: HTTP-Fehler";
  // now the failed step and what the transport recorded are named.
  Answer noHeader = list(flights("2026-07-17", 1, 6000, 9));
  noHeader.length = -1;
  attempt(noHeader, "Letzter Abruf: DHV-XC: Verbindung endet ohne Antwort");
  assert(setting("dhvStatus1").find("HTTP -1") == std::string::npos);
  noHeader.layer = ESP_ERR_MBEDTLS_SSL_READ_FAILED;
  noHeader.tls = 0x7780;
  attempt(noHeader, "DHV-XC: Verbindung endet ohne Antwort (esp 0x801D, tls -0x7780, cert 0x0, errno 0)");
  // A header that takes three socket steps is waited for, with the reception
  // service running in between; one that never comes ends after 30 s.
  Answer slow = list(flights("2026-07-16", 1, 6100, 9), 1);
  slow.waits = 3;
  int ticks = receiveTicks;
  attempt(slow, "1 Flug am 16.07.2026 | Stand");
  assert(receiveTicks >= ticks+4 && setting("dhvStatus1").find("Letzter Abruf") == std::string::npos);
  shown = locked();
  assert(shown.dhv.clubs[0].data->flights[0].id == 6100 && !shown.dhv.clubs[0].error[0]);
  dhvUnlock();
  Answer silent = slow;
  silent.waits = 1000;
  ticks = receiveTicks;
  attempt(silent, "Letzter Abruf: DHV-XC: keine Antwort des Servers nach 30 s");
  assert(receiveTicks == ticks+6 && clockUs == 30000000);
  // The connection itself: name resolution, reachability, certificate.
  Answer offline;
  offline.open = ESP_ERR_HTTP_CONNECT;
  offline.layer = ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME;
  attempt(offline, "DHV-XC: Server per DNS nicht gefunden (esp 0x8001, tls -0x0000, cert 0x0, errno 0)");
  assert(strstr(lastWarning, "connect failed after 0 redirect(s)") &&
         strstr(lastWarning, "ESP_ERR_HTTP_CONNECT"));
  offline.layer = ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST;
  offline.socketError = 113;
  attempt(offline, "DHV-XC: Server nicht erreichbar (esp 0x8004, tls -0x0000, cert 0x0, errno 113)");
  offline.layer = ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED;
  offline.socketError = 0;
  offline.tls = 0x2700;
  offline.certificate = 8;
  attempt(offline, "DHV-XC: TLS-Handshake abgelehnt (esp 0x801A, tls -0x2700, cert 0x8, errno 0)");
  offline = Answer();
  offline.open = ESP_FAIL;
  attempt(offline, "Letzter Abruf: DHV-XC: keine Verbindung");
  // Every message fits the status text of a club.
  Answer denied;
  denied.http = 403;
  attempt(denied, "DHV-XC HTTP 403: Zugriff verweigert");
  readUs = 31000000;
  attempt(list(flights("2026-07-17", 1, 6000, 9)), "Zeitlimit");
  readUs = 0;
  Answer empty;
  attempt(empty, "unvollstaendig");
  otaBusy = false;
  attempt(list("{\"IDFlight\":\"1\"}"), "ohne gueltiges Datum");
  shown = locked();
  assert(!strcmp(shown.dhv.clubs[0].data->flights[0].date, "2026-07-16"));  // last good list
  dhvUnlock();

  // Without any list yet, the busy network is the reason shown.
  assert(save("{\"dhvClub1\":\"900\",\"dhvLabel1\":\"\",\"dhvClub2\":\"950\",\"dhvLabel2\":\"\"}"));
  runNetwork = false;
  dhvTick();
  runNetwork = true;
  assert(setting("dhvStatus2").find("Netzwerk beschaeftigt") != std::string::npos);
  assert(save(single));

  // PSRAM exhausted at any point of a refresh: an error, the old list, no leak.
  const size_t steady = allocations.size();
  bool failed = false, succeeded = false;
  for (int n = 0; n < 400 && !succeeded; ++n) {
    clockMs += flat::DHV_REFRESH_MS;
    answers.clear();
    answers.push_back(list(flights("2026-07-20", 2, 7000, 9), 2));
    allocationCount = 0;
    failAllocation = n;
    dhvTick();
    failAllocation = -1;
    assert(allocations.size() == steady && lockDepth == 0);
    shown = locked();
    const bool fresh = !strcmp(shown.dhv.clubs[0].data->flights[0].date, "2026-07-20");
    if (fresh) succeeded = !shown.dhv.clubs[0].error[0];
    else {
      failed = true;
      assert(strstr(shown.dhv.clubs[0].error, "PSRAM"));
      assert(!strcmp(shown.dhv.clubs[0].data->flights[0].date, "2026-07-16"));
    }
    dhvUnlock();
  }
  assert(failed && succeeded);

  // Only another ID drops a list; a new display name keeps it.
  assert(save("{\"dhvClub1\":\"900\",\"dhvLabel1\":\"Neuer Name\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}"));
  shown = locked();
  assert(shown.dhv.clubs[0].data && !strcmp(shown.dhv.clubs[0].label, "Neuer Name"));
  dhvUnlock();
  // The club is replaced while its list is on the way: the answer is discarded,
  // the old club's flights never appear under the new ID.
  clockMs += flat::DHV_REFRESH_MS;
  answers.clear();
  answers.push_back(list(flights("2026-07-21", 3, 8000, 9), 3));
  const char* other = "{\"dhvClub1\":\"901\",\"dhvLabel1\":\"\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}";
  duringDownload = [&]() { assert(save(other)); };
  dhvTick();
  shown = locked();
  assert(!strcmp(shown.dhv.clubs[0].id, "901") && !shown.dhv.clubs[0].data);
  assert(!shown.dhv.clubs[0].error[0] && shown.dhv.pages[0] == 1);
  dhvUnlock();
  assert(allocations.size() == 1);  // only the service state itself
  answers.push_back(list(flights("2026-07-22", 1, 9000, 9, "Verein 901"), 1));
  dhvTick();
  assert(requested.back().find("&clubid=901") != std::string::npos);
  assert(setting("dhvStatus1").find("Verein laut DHV-XC: Verein 901") == 0);

  // Group image: flights of the configured club dated today.
  setenv("TZ", "UTC0", 1);
  tzset();
  const time_t fetchedAt = clockTime;
  dhvRead(view);
  // Fetched just now, newest flight 22.07.2026, today is another day: a proven empty day.
  assert(view.today == flat::DhvToday::None);
  clockTime = fetchedAt+flat::DHV_TODAY_VALID_SECONDS;
  dhvRead(view);
  assert(view.today == flat::DhvToday::None);
  clockTime = fetchedAt+flat::DHV_TODAY_VALID_SECONDS+1;  // too old to prove anything
  dhvRead(view);
  assert(view.today == flat::DhvToday::Unknown);
  clockTime = 1000;  // no valid clock: no "today"
  dhvRead(view);
  assert(view.today == flat::DhvToday::Unknown);
  std::tm flightDay = {};
  flightDay.tm_year = 126; flightDay.tm_mon = 6; flightDay.tm_mday = 22; flightDay.tm_hour = 12;
  clockTime = timegm(&flightDay);  // the day of the loaded flight
  dhvRead(view);
  assert(view.today == flat::DhvToday::Flights);
  clockTime = fetchedAt;
  // Removing a club frees its list; contention keeps the previous page counts.
  dhvRead(view);
  assert(view.pages[0] == 1);
  takeMutex = false;
  view.pages[0] = 9;
  dhvRead(view);
  assert(view.pages[0] == 9);
  takeMutex = true;
  assert(save("{\"dhvClub1\":\"\",\"dhvLabel1\":\"\",\"dhvClub2\":\"\",\"dhvLabel2\":\"\"}"));
  dhvRead(view);
  assert(flat::dhvPageCount(view) == 1 && view.pages[flat::DHV_GENERAL] == 1 && allocations.size() == 1);
  assert(view.today == flat::DhvToday::Unknown);  // no club configured: nothing to prove

  // Damaged or foreign NVS content configures nothing; a reset clears it.
  assert(save(both));
  nvs["config"][5] = 'x';  // club ID is no number any more
  reboot();
  assert(setting("dhvClub1").empty() && setting("dhvClub2").empty());
  nvs["config"] = "short";
  reboot();
  assert(setting("dhvClub1").empty());
  assert(save(both));
  reboot(true);
  assert(nvs.empty() && setting("dhvClub1").empty());

  // General requests wait without opening HTTPS while the heap is short.
  const size_t beforeGeneral = requested.size();
  freeInternal = flat::FETCH_INTERNAL_FLOOR - 1;
  dhvGeneralTick();
  assert(requested.size() == beforeGeneral);
  shown = locked();
  assert(strstr(shown.dhv.clubs[flat::DHV_GENERAL].error, "interner RAM"));
  dhvUnlock();
  freeInternal = flat::FETCH_INTERNAL_FLOOR;
  clockMs += flat::DHV_BUSY_MS;
  // The unfiltered page accepts different clubs and never fills up with older days.
  answers.push_back(list(flights("2026-07-22", 1, 20000, 50, "A") + "," +
                         flights("2026-07-22", 1, 20001, 40, "B") + "," +
                         flights("2026-07-21", 1, 20002, 90, "C"), 3));
  dhvGeneralTick();
  assert(requested.back().find("&clubid=") == std::string::npos);
  shown = locked();
  assert(shown.dhv.pages[flat::DHV_GENERAL] == 1);
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data);
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->latest == 2);
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->shown == 2);
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->flights[0].id == 20000);
  dhvUnlock();

  // A full latest day is capped at one page and ordered by points.
  clockMs += flat::DHV_REFRESH_MS;
  answers.push_back(list(flights("2026-07-23", 13, 21000, 100), 13));
  dhvGeneralTick();
  shown = locked();
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->shown == 6);
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->flights[5].id == 21005);
  dhvUnlock();

  // Pilots received without a break no longer keep the list from loading.
  // Traffic arriving during a request does not throw the request away ...
  clockMs += flat::DHV_REFRESH_MS;
  answers.push_back(list(flights("2026-07-24", 13, 23000, 100), 13));
  duringDownload = []() { trackingActive = true; };
  dhvGeneralTick();
  duringDownload = nullptr;
  shown = locked();
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->flights[0].id == 23000);
  assert(!shown.dhv.clubs[flat::DHV_GENERAL].error[0]);
  dhvUnlock();
  // ... a list of several requests is one refresh and is finished ...
  clockMs += flat::DHV_REFRESH_MS;
  const size_t beforePaged = requested.size();
  answers.push_back(list(flights("2026-07-25", 12, 25000, 100), 30));
  answers.push_back(list(flights("2026-07-25", 1, 25100, 20) + "," +
                         flights("2026-07-24", 1, 25200, 90), 30));
  dhvGeneralTick();
  assert(requested.size() == beforePaged + 2);
  shown = locked();
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->flights[0].id == 25000);
  assert(!shown.dhv.clubs[flat::DHV_GENERAL].error[0]);
  dhvUnlock();
  // ... and the next refresh keeps its distance from the one before, so
  // forwarding has the net task in between: said so, old list kept.
  state->general.retryMs = 0;
  const size_t beforeSpaced = requested.size();
  clockMs += flat::FETCH_TRACKING_SPACING_MS - 1;
  dhvGeneralTick();
  assert(requested.size() == beforeSpaced);
  shown = locked();
  assert(strstr(shown.dhv.clubs[flat::DHV_GENERAL].error, "Funkempfang"));
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->flights[0].id == 25000);
  dhvUnlock();
  // Reception still lasting, the spacing over: it loads.
  state->general.retryMs = 0;
  clockMs += 1;
  answers.push_back(list(flights("2026-07-26", 13, 21000, 100), 13));
  dhvGeneralTick();
  assert(requested.size() == beforeSpaced + 1);
  shown = locked();
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->flights[0].id == 21000);
  assert(!shown.dhv.clubs[flat::DHV_GENERAL].error[0]);
  dhvUnlock();
  // The club lists were never held back by reception and are not spaced.
  trackingActive = false;

  // Falling below the internal heap floor during a request also preserves the cache.
  clockMs += flat::DHV_REFRESH_MS;
  answers.push_back(list(flights("2026-07-24", 13, 24000, 100), 13));
  duringDownload = []() { freeInternal = flat::FETCH_INTERNAL_FLOOR - 1; };
  dhvGeneralTick();
  shown = locked();
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->flights[0].id == 21000);
  assert(strstr(shown.dhv.clubs[flat::DHV_GENERAL].error, "interner RAM"));
  dhvUnlock();
  freeInternal = 100000;

  {
    // "Jetzt aktualisieren": the club lists and the general list are due at
    // once, each fetched exactly once, however often it was asked.
    assert(save(both));
    answers.push_back(list(flights("2026-07-27", 2, 31000, 50), 2));
    answers.push_back(list(flights("2026-07-27", 2, 32000, 50), 2));
    dhvTick();
    dhvTick();
    clockMs += 1000;
    const size_t before = requested.size();
    dhvTick();
    dhvTick();
    dhvGeneralTick();
    assert(requested.size() == before && !dhvRefreshPending());  // nothing due
    assert(dhvRequestRefresh() && dhvRequestRefresh() && dhvRefreshPending());
    assert(!dhvRefreshSucceeded());
    assert(requested.size() == before);  // the request itself fetches nothing
    answers.push_back(list(flights("2026-07-27", 3, 31000, 50), 3));
    answers.push_back(list(flights("2026-07-27", 3, 32000, 50), 3));
    answers.push_back(list(flights("2026-07-27", 4, 33000, 50), 4));
    dhvTick();
    dhvTick();
    assert(dhvRefreshPending());  // the general list is still open
    assert(!dhvRefreshSucceeded());
    dhvGeneralTick();
    assert(requested.size() == before + 3 && !dhvRefreshPending());
    assert(dhvRefreshSucceeded());
    dhvTick();
    dhvTick();
    dhvGeneralTick();
    assert(requested.size() == before + 3);  // and not a second time
    // A busy network is retried within seconds; the request stays open.
    assert(dhvRequestRefresh());
    runNetwork = false;
    dhvGeneralTick();
    assert(dhvRefreshPending());
    runNetwork = true;
    clockMs += flat::DHV_BUSY_MS;
    answers.push_back(list(flights("2026-07-27", 4, 33000, 50), 4));
    dhvGeneralTick();
    answers.push_back(list(flights("2026-07-27", 3, 31000, 50), 3));
    answers.push_back(list(flights("2026-07-27", 3, 32000, 50), 3));
    dhvTick();
    dhvTick();
    assert(!dhvRefreshPending());
    // "Too many requests" (HTTP 429): that list waits out its five minutes.
    // A request within them leaves it alone and says so; the others refresh.
    clockMs += flat::DHV_REFRESH_MS;
    Answer limited;
    limited.http = 429;
    limited.body = "{}";
    answers.push_back(limited);
    dhvGeneralTick();
    shown = locked();
    assert(strstr(shown.dhv.clubs[flat::DHV_GENERAL].error, "zu viele Anfragen"));
    dhvUnlock();
    const size_t limitedAt = requested.size();
    assert(!dhvRequestRefresh());        // blocked: reported, not hidden
    assert(!dhvRefreshSucceeded());
    dhvGeneralTick();
    assert(requested.size() == limitedAt);  // the limited list was not asked
    answers.push_back(list(flights("2026-07-27", 3, 31000, 50), 3));
    answers.push_back(list(flights("2026-07-27", 3, 32000, 50), 3));
    dhvTick();
    dhvTick();
    assert(requested.size() == limitedAt + 2 && !dhvRefreshPending());
    assert(!dhvRefreshSucceeded());
    // After its retry time the list loads by itself and can be asked again.
    clockMs += flat::DHV_RETRY_MS;
    answers.push_back(list(flights("2026-07-26", 13, 21000, 100), 13));
    dhvGeneralTick();
    assert(requested.size() == limitedAt + 3);
    assert(dhvRequestRefresh());
    answers.push_back(list(flights("2026-07-27", 3, 31000, 50), 3));
    answers.push_back(list(flights("2026-07-27", 3, 32000, 50), 3));
    answers.push_back(list(flights("2026-07-26", 13, 21000, 100), 13));
    dhvTick();
    dhvTick();
    dhvGeneralTick();
    assert(!dhvRefreshPending());
    clockMs += flat::DHV_REFRESH_MS;
  }
  // An incorrectly ordered large result is rejected; the old list is marked stale.
  clockMs += flat::DHV_BUSY_MS;
  answers.push_back(list(flights("2026-07-24", 7, 22000, 50) + "," +
                         flights("2026-07-24", 6, 22100, 100), 13));
  dhvGeneralTick();
  shown = locked();
  assert(shown.dhv.clubs[flat::DHV_GENERAL].data->flights[0].id == 21000);
  assert(strstr(shown.dhv.clubs[flat::DHV_GENERAL].error, "nicht nach Punkten sortiert"));
  dhvUnlock();

  // Without PSRAM or settings storage the service reports itself unavailable:
  // no settings, so a backup cannot export "no clubs" by mistake.
  for (int mode = 0; mode < 2; ++mode) {
    if (state) { trackedFree(state); state = nullptr; }
    failAllocation = mode ? -1 : 0;
    nvsOpens = mode == 0;
    allocationCount = 0;
    dhvBegin(false);
    failAllocation = -1;
    nvsOpens = true;
    assert(!state && allocations.empty());
    assert(setting("dhvClub1") == "<missing>" && setting("dhvStatus1").find("nicht verfuegbar") != std::string::npos);
    assert(!save(both, &error) && error.find("nicht verfuegbar") != std::string::npos);
    dhvTick();
    flat::Snapshot snapshot;
    snapshot.dhv.pages[0] = 3;
    dhvRead(snapshot.dhv);
    assert(!flat::dhvPageCount(snapshot.dhv) && !dhvLock(snapshot) && lockDepth == 0);
  }
  printf("dhv-xc refresh, cache, retries, club changes, settings, NVS and PSRAM limits: ok\n");
}
