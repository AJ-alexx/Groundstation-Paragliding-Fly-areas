// The firmware's DHV-XC client (dhv.cpp, unchanged) against a local HTTP
// endpoint: tests/dhv_mock_api.py answers the request of the official widget
// with invented fixture flights. Only the transport is replaced: the stand-in
// for esp_http_client below sends the firmware's request to 127.0.0.1 instead
// of api.dhv.de, without TLS. This proves what the client does with such
// answers. It does not prove that the real service is reachable or answers
// like this today, and it does not measure the ESP32's TLS, WLAN or heap.
#include "dhv.h"
#include "dhv_json.h"
#include "fetch_policy.h"
#include "esp_heap_caps.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <cassert>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>
#include <string>
#include <vector>

#define CONFIG_APP_PROJECT_VER "test"
using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1;
// Values of ESP-IDF 5.5 (esp_http_client.h, esp_tls_errors.h).
constexpr int ESP_ERR_HTTP_EAGAIN = 0x7007;
constexpr int ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME = 0x8001,
    ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST = 0x8004, ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT = 0x8006,
    ESP_ERR_ESP_TLS_TCP_CLOSED_FIN = 0x8008, ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED = 0x801A;
constexpr int portMAX_DELAY = -1, pdTRUE = 1;
// Deadlines run 20 times faster than on the device: 250 ms per socket step, 1.5 s per request.
constexpr int TIME_SCALE = 20;
using SemaphoreHandle_t = int*;
int allocationLimit = -1, allocationCount = 0;
std::map<void*, size_t> psramAllocations;
size_t psramLive = 0, psramPeak = 0, psramLargest = 0;
static int semaphore = 0, lockDepth = 0, port = 0, delays = 0, opened = 0, closed = 0;
static bool wifiConnected = true, otaUploadInProgress = false;
static uint32_t clockMs = 1000;
static const time_t clockTime = 1800000000;
static char lastLog[400], lastWarning[400];

static uint32_t millis() { return clockMs; }
static time_t mockTime(time_t*) { return clockTime; }
static int64_t esp_timer_get_time() {
  using namespace std::chrono;
  return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count()*TIME_SCALE;
}
static int pdMS_TO_TICKS(int ms) { return ms; }
static void vTaskDelay(int) { assert(lockDepth == 0); ++delays; }
static SemaphoreHandle_t xSemaphoreCreateMutex() { return &semaphore; }
static int xSemaphoreTake(SemaphoreHandle_t, int) { assert(lockDepth++ == 0); return pdTRUE; }
static void xSemaphoreGive(SemaphoreHandle_t) { assert(--lockDepth == 0); }
static bool ota_gs_busy() { return false; }
static bool displayIsEnabled() { return true; }
static bool displayTrackingActive() { return false; }
static void bd_net_receive_tick() {}
static bool bd_net_call(void (*fn)(void*), void* context, uint32_t timeout) {
  assert(timeout == 4000 && lockDepth == 0);
  fn(context);
  return true;
}
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGI(tag, ...) snprintf(lastLog, sizeof(lastLog), __VA_ARGS__)
#define ESP_LOGW(tag, ...) snprintf(lastWarning, sizeof(lastWarning), __VA_ARGS__)

struct esp_http_client_config_t {
  const char* url;
  const char* user_agent;
  esp_err_t (*crt_bundle_attach)(void*);
  int timeout_ms, buffer_size, buffer_size_tx;
  bool disable_auto_redirect;
};
struct Client {
  std::string url, agent, accept, raw, location;
  int timeoutMs = 0, fd = -1, status = 0, layer = 0, socketError = 0;
  int64_t length = -1, received = 0, chunkLeft = -1;
  bool chunked = false, finished = false;
  enum { TIMEOUT = -1, ENDED = 0, DATA = 1 };
  int fill() {  // one socket step of at most timeoutMs, as esp_transport_read
    char buffer[2048];
    const ssize_t count = recv(fd, buffer, sizeof(buffer), 0);
    if (count > 0) { raw.append(buffer, size_t(count)); return DATA; }
    if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return TIMEOUT;
    layer = count ? 0 : ESP_ERR_ESP_TLS_TCP_CLOSED_FIN;
    socketError = count ? errno : 0;
    return ENDED;
  }
  // As the body functions of esp_http_client: -ESP_ERR_HTTP_EAGAIN when a step
  // passes without data, ESP_FAIL when the connection ends.
  int wait() {
    const int got = fill();
    return got == DATA ? 1 : got == TIMEOUT ? -ESP_ERR_HTTP_EAGAIN : ESP_FAIL;
  }
};
using esp_http_client_handle_t = Client*;
static esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }
static const char* esp_err_to_name(esp_err_t) { return "ESP_FAIL"; }
static Client* esp_http_client_init(const esp_http_client_config_t* options) {
  // The product always asks the real host, with certificate checks and no auto-redirect.
  assert(options->crt_bundle_attach == esp_crt_bundle_attach && options->disable_auto_redirect);
  assert(!strncmp(options->url, "https://api.dhv.de/", 19) && options->buffer_size_tx >= 512);
  Client* client = new Client();
  client->url = options->url;
  client->agent = options->user_agent;
  client->timeoutMs = options->timeout_ms;
  return client;
}
static esp_err_t esp_http_client_set_header(Client* client, const char* name, const char* value) {
  assert(!strcmp(name, "Accept"));
  client->accept = value;
  return ESP_OK;
}
static int esp_http_client_get_errno(Client* client) {
  const int value = client->socketError;
  client->socketError = 0;
  return value;
}
static esp_err_t esp_http_client_get_and_clear_last_tls_error(Client* client, int* code, int* flags) {
  const int layer = client->layer;
  *code = *flags = client->layer = 0;  // no TLS towards the local test server
  return layer;
}
static void esp_http_client_close(Client* client) {
  if (client->fd >= 0) { close(client->fd); ++closed; }
  client->fd = -1;
}
static esp_err_t esp_http_client_open(Client* client, int) {
  assert(lockDepth == 0 && client->fd < 0 && client->url.compare(0, 18, "https://api.dhv.de") == 0);
  client->fd = socket(AF_INET, SOCK_STREAM, 0);
  ++opened;
  sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_port = htons(uint16_t(port));
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  timeval timeout = {0, client->timeoutMs*1000/TIME_SCALE};
  setsockopt(client->fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
  if (connect(client->fd, reinterpret_cast<sockaddr*>(&address), sizeof(address))) {
    client->layer = ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST;
    client->socketError = errno;
    return ESP_FAIL;
  }
  // Only what the firmware sets; esp_http_client adds nothing else to a GET.
  const std::string request = "GET "+client->url.substr(18)+" HTTP/1.1\r\nUser-Agent: "+
      client->agent+"\r\nHost: api.dhv.de\r\n"+
      (client->accept.empty() ? "" : "Accept: "+client->accept+"\r\n")+"\r\n";
  return send(client->fd, request.data(), request.size(), 0) == ssize_t(request.size()) ?
      ESP_OK : ESP_FAIL;
}
static int64_t esp_http_client_fetch_headers(Client* client) {
  // As esp_http_client: status -1 until the header is complete; a step without
  // data is reported as "again", the end of the connection as a failure.
  client->status = -1;
  size_t end;
  while ((end = client->raw.find("\r\n\r\n")) == std::string::npos) {
    const int got = client->fill();
    if (got == Client::TIMEOUT) return -ESP_ERR_HTTP_EAGAIN;
    if (got == Client::ENDED) return ESP_FAIL;
  }
  const std::string original = client->raw.substr(0, end+2);
  std::string head = original;
  client->raw.erase(0, end+4);
  std::transform(head.begin(), head.end(), head.begin(), [](unsigned char c) { return tolower(c); });
  client->status = atoi(head.c_str()+9);
  const size_t length = head.find("\r\ncontent-length:");
  const size_t location = head.find("\r\nlocation:");
  client->chunked = head.find("\r\ntransfer-encoding: chunked") != std::string::npos;
  client->length = length == std::string::npos ? -1 : atoll(head.c_str()+length+17);
  if (location != std::string::npos) {
    const size_t at = location+11+(head[location+11] == ' ');
    client->location = original.substr(at, head.find("\r\n", at)-at);
  }
  // As esp_http_client: 0 stands for "no usable Content-Length".
  return client->length > 0 ? client->length : 0;
}
static int esp_http_client_get_status_code(Client* client) { return client->status; }
static esp_err_t esp_http_client_set_redirection(Client* client) {
  // As ESP-IDF: an HTTPS origin may only be redirected to https://.
  if (client->location.compare(0, 8, "https://")) return ESP_FAIL;
  client->url = client->location;
  return ESP_OK;
}
static esp_err_t esp_http_client_clear_response_buffer(Client* client) {
  client->raw.clear();
  client->received = 0;
  client->chunkLeft = -1;
  client->finished = false;
  return ESP_OK;
}
static int esp_http_client_read(Client* client, char* output, int capacity) {
  if (client->finished) return 0;
  if (!client->chunked) {
    if (client->length > 0 && client->received == client->length) return 0;
    if (client->raw.empty()) {
      const int got = client->wait();
      if (got < 0) return got == ESP_FAIL && client->length <= 0 ? 0 : got;
    }
    size_t count = std::min(client->raw.size(), size_t(capacity));
    if (client->length > 0) count = std::min<size_t>(count, client->length-client->received);
    memcpy(output, client->raw.data(), count);
    client->raw.erase(0, count);
    client->received += count;
    return int(count);
  }
  for (;;) {
    if (client->chunkLeft < 0) {  // next chunk header
      const size_t line = client->raw.find("\r\n");
      if (line == std::string::npos) {
        const int got = client->wait();
        if (got < 0) return got;
        continue;
      }
      client->chunkLeft = strtol(client->raw.c_str(), nullptr, 16);
      client->raw.erase(0, line+2);
      if (!client->chunkLeft) { client->finished = true; return 0; }
    }
    if (client->raw.empty()) {
      const int got = client->wait();
      if (got < 0) return got;
    }
    const size_t count = std::min({client->raw.size(), size_t(capacity), size_t(client->chunkLeft)});
    memcpy(output, client->raw.data(), count);
    client->raw.erase(0, count);
    client->chunkLeft -= count;
    if (!client->chunkLeft) {
      while (client->raw.size() < 2) if (client->fill() != Client::DATA) return ESP_FAIL;
      client->raw.erase(0, 2);
      client->chunkLeft = -1;
    }
    return int(count);
  }
}
static bool esp_http_client_is_complete_data_received(Client* client) {
  return client->chunked || client->length <= 0 ? client->finished :
      client->received == client->length;
}
static void esp_http_client_cleanup(Client* client) {
  esp_http_client_close(client);
  delete client;
}

struct Preferences {  // settings storage in memory; NVS itself is covered by dhv_runtime_test
  static std::string& blob() { static std::string value; return value; }
  bool begin(const char*, bool) { return true; }
  bool clear() { blob().clear(); return true; }
  bool isKey(const char*) { return !blob().empty(); }
  size_t getBytesLength(const char*) { return blob().size(); }
  size_t getBytes(const char*, void* output, size_t size) { memcpy(output, blob().data(), size); return size; }
  size_t putBytes(const char*, const void* data, size_t size) {
    blob().assign(static_cast<const char*>(data), size);
    return size;
  }
  void end() {}
};

#define free heap_caps_free
#define time mockTime
#include "dhv_runtime.inc"
#undef time
#undef free

static void configure(const char* first, const char* second) {
  char json[160], error[128] = {};
  snprintf(json, sizeof(json), "{\"dhvClub1\":\"%s\",\"dhvLabel1\":\"\",\"dhvClub2\":\"%s\",\"dhvLabel2\":\"\"}",
           first, second);
  JsonDocument request;
  assert(!deserializeJson(request, json));
  assert(dhvSaveSettings(request.as<JsonVariantConst>(), error, sizeof(error)) && !error[0]);
}

// One refresh of every configured club, as the widget worker would do over time.
static flat::Snapshot refreshAll() {
  clockMs += flat::DHV_REFRESH_MS;
  for (int i = 0; i < flat::DHV_CLUBS; ++i) dhvTick();
  assert(lockDepth == 0 && opened == closed);
  flat::Snapshot snapshot;
  dhvRead(snapshot.dhv);
  assert(dhvLock(snapshot));
  return snapshot;
}

static std::string status(int club) {
  JsonDocument response;
  dhvReadStatus(response);
  char key[16];
  snprintf(key, sizeof(key), "dhvStatus%d", club);
  return response[static_cast<const char*>(key)].as<const char*>();
}

static void expectError(const char* club, const char* text) {
  configure(club, "");
  const auto shown = refreshAll();
  if (!strstr(shown.dhv.clubs[0].error, text)) {
    fprintf(stderr, "club %s: expected '%s', got '%s'\n", club, text, shown.dhv.clubs[0].error);
    assert(false);
  }
  // Nothing of a refused answer is shown, and nothing of it stays in memory.
  assert(!shown.dhv.clubs[0].data && shown.dhv.pages[0] == 1 && psramAllocations.size() == 1);
  dhvUnlock();
}

static flat::Snapshot expectList(const char* club) {
  configure(club, "");
  const auto shown = refreshAll();
  if (shown.dhv.clubs[0].error[0] || !shown.dhv.clubs[0].data) {
    fprintf(stderr, "club %s: expected a list, got '%s'\n", club, shown.dhv.clubs[0].error);
    assert(false);
  }
  return shown;
}

int main(int argc, char** argv) {
  assert(argc == 2);
  port = atoi(argv[1]);
  dhvBegin(false);
  // Settings and both flight lists are one PSRAM block; nothing else is kept.
  const size_t idle = psramLive;
  assert(state && psramAllocations.size() == 1 && idle == sizeof(DhvState));
  printf("PSRAM kept (this host): %zu bytes for settings and five lists of at most %d flights\n",
         idle, flat::DHV_FETCH_LIMIT);

  // Two clubs, each asked for with its own ID and shown with its own flights.
  configure("112", "102");
  auto shown = refreshAll();
  const flat::DhvClub& alpha = *shown.dhv.clubs[0].data;
  const flat::DhvClub& beta = *shown.dhv.clubs[1].data;
  assert(!strcmp(alpha.name, "Testverein Alpha e.V.") && !strcmp(beta.name, "Testverein Beta e.V."));
  // Twelve flights on the newest day: two pages, most points first, every field
  // filled, and no older flight although the answer contained one.
  assert(alpha.latest == 12 && alpha.shown == 12 && alpha.count == 13 && !alpha.truncated);
  assert(shown.dhv.pages[0] == 2 && !strcmp(alpha.flights[12].date, "2026-07-20"));
  for (int i = 0; i < 12; ++i) {
    const flat::DhvFlight& f = alpha.flights[i];
    const int number = 4200+i;
    assert(!strcmp(f.date, "2026-08-01") && f.hasPoints && f.points == 200-i*7.25f);
    assert(f.id == uint32_t(number) && !strcmp(f.place, "Testberg"));
    char pilot[32], start[8], landing[8];
    snprintf(pilot, sizeof(pilot), "Fixture Pilot %d", number);
    snprintf(start, sizeof(start), "11:%02d", number%60);
    snprintf(landing, sizeof(landing), "15:%02d", number%60);
    assert(!strcmp(f.pilot, pilot) && !strcmp(f.start, start) && !strcmp(f.landing, landing));
    assert(f.hasKm && f.km == int(f.points*600)/1000.0f);
    assert(f.hasDuration && f.duration == uint32_t(14400+number%60*10));
    float speed = 0;
    assert(flat::dhvAverageSpeed(f, speed) && speed > 5 && speed < 35);
  }
  // One flight on the newest day, filled up with the five next older ones:
  // each with its own date across month and year ends, days descending.
  assert(beta.latest == 1 && beta.shown == 6 && shown.dhv.pages[1] == 1 && !beta.truncated);
  const char* dates[] = {"2027-01-01", "2026-12-31", "2026-12-31", "2026-11-30", "2026-02-28",
                         "2026-02-28"};
  const float points[] = {20, 80, 72.75f, 60, 70, 62.75f};
  for (int i = 0; i < 6; ++i)
    assert(!strcmp(beta.flights[i].date, dates[i]) && beta.flights[i].points == points[i]);
  dhvUnlock();
  assert(status(1).find("Verein laut DHV-XC: Testverein Alpha e.V. | 12 Fluege am 01.08.2026") == 0);
  assert(status(2).find("Verein laut DHV-XC: Testverein Beta e.V. | 1 Flug am 01.01.2027") == 0);
  assert(psramLive == idle && psramAllocations.size() == 1);

  // One club alone works; the second slot stays empty.
  configure("103", "");
  shown = refreshAll();
  assert(shown.dhv.clubs[0].data && !shown.dhv.clubs[0].data->count && shown.dhv.pages[0] == 1);
  assert(!shown.dhv.pages[1] && !shown.dhv.clubs[1].data && !shown.dhv.clubs[0].error[0]);
  dhvUnlock();
  assert(status(1).find("keine Fluege gefunden") != std::string::npos && status(2).empty());

  // 6 / 7 flights on the newest day make 1 / 2 pages.
  configure("106", "107");
  shown = refreshAll();
  assert(shown.dhv.pages[0] == 1 && shown.dhv.pages[1] == 2);
  assert(shown.dhv.clubs[0].data->latest == 6 && shown.dhv.clubs[1].data->latest == 7);
  assert(shown.dhv.clubs[0].data->shown == 6 && shown.dhv.clubs[1].data->shown == 7);
  dhvUnlock();

  // More than twelve flights on the newest day (13 and 75): the best twelve on
  // two pages, said to be a selection, with a single small request each.
  configure("113", "150");
  delays = 0;
  psramPeak = psramLive;
  psramLargest = 0;
  shown = refreshAll();
  for (int club = 0; club < 2; ++club) {
    const flat::DhvClub& list = *shown.dhv.clubs[club].data;
    assert(list.truncated && list.latest == 12 && list.shown == 12 && shown.dhv.pages[club] == 2);
    for (int i = 0; i < 12; ++i)
      assert(list.flights[i].points == (club ? 700 : 200)-i*7.25f);
  }
  dhvUnlock();
  assert(!delays && status(2).find("| mehr als 12 Fluege am 02.08.2026, die besten 12 werden gezeigt |") !=
         std::string::npos);
  // Measured on this host. The list and the answer have the same size on the
  // ESP32; the JSON working memory depends on the pointer size.
  printf("One refresh (13 flights, answer of about 26 kB): peak %zu bytes above the kept block, "
         "largest block %zu bytes\n", psramPeak-idle, psramLargest);
  assert(psramLargest < 40000 && psramPeak-idle < 80000);

  // A service that returns fewer flights than asked for is followed part by part
  // instead of being cut off after its first answer.
  configure("151", "");
  shown = refreshAll();
  assert(shown.dhv.clubs[0].data->truncated && shown.dhv.clubs[0].data->latest == 12 && delays == 1);
  assert(shown.dhv.clubs[0].data->flights[11].points == 300-11*7.25f);
  dhvUnlock();

  // Values the service leaves out stay "not delivered"; nothing is made up.
  configure("165", "167");
  shown = refreshAll();
  const flat::DhvClub& sparse = *shown.dhv.clubs[0].data;
  assert(sparse.count == 2 && sparse.flights[0].id == 6501 && sparse.flights[1].id == 6500);
  const flat::DhvFlight& gaps = sparse.flights[1];
  assert(!gaps.hasPoints && !gaps.hasKm && !gaps.hasDuration && !gaps.landing[0] && gaps.start[0]);
  assert(!strcmp(gaps.pilot, "Pilot 6500") && !strncmp(gaps.place, "Testtal", 7));
  float speed = 0;
  assert(!flat::dhvAverageSpeed(gaps, speed));
  // A redirect to the same host over HTTPS is followed, as a browser does for the widget.
  assert(shown.dhv.clubs[1].data && shown.dhv.clubs[1].data->latest == 2);
  dhvUnlock();
  // An answer without a length header (chunked) gives the same list as with one.
  configure("169", "101");
  psramLargest = 0;
  shown = refreshAll();
  assert(shown.dhv.clubs[0].data->truncated && shown.dhv.clubs[1].data->truncated);
  assert(!memcmp(shown.dhv.clubs[0].data->flights, shown.dhv.clubs[1].data->flights,
                 sizeof(shown.dhv.clubs[0].data->flights)));
  dhvUnlock();
  assert(psramLargest == flat::DHV_BODY_LIMIT);  // the bounded buffer, never more

  // What the board showed as "HTTP -1": the service needs longer than one
  // socket step (8 s device time here) before it sends anything. Waiting on
  // within the request's time gives the list.
  shown = expectList("181");
  assert(shown.dhv.clubs[0].data->latest == 3);
  dhvUnlock();
  // The same pause in the middle of the answer.
  shown = expectList("184");
  assert(shown.dhv.clubs[0].data->latest == 4);
  dhvUnlock();

  // A failure after a good list: the list stays with its date, the status names the error.
  configure("160", "");
  shown = refreshAll();
  assert(shown.dhv.clubs[0].data->latest == 7 && !shown.dhv.clubs[0].error[0]);
  dhvUnlock();
  shown = refreshAll();
  assert(shown.dhv.clubs[0].data->latest == 7 && !strcmp(shown.dhv.clubs[0].error, "DHV-XC HTTP 500: Serverfehler"));
  dhvUnlock();
  assert(status(1).find("7 Fluege am 12.07.2026") != std::string::npos);
  assert(status(1).find("| Letzter Abruf: DHV-XC HTTP 500: Serverfehler") != std::string::npos);

  // Answers that must not be shown at all.
  expectError("161", "kein gueltiges JSON");
  expectError("162", "groesser als 128 KiB");        // announced as too large: not even read
  expectError("172", "groesser als 128 KiB");        // too large without announcing it
  expectError("163", "unvollstaendig / Zeitlimit");  // the service stalls
  expectError("164", "mehrere Vereine");             // the club filter was ignored
  expectError("154", "nicht nach Punkten sortiert"); // more than twelve, best twelve unknown
  expectError("166", "meldet Fehler: Zu viele Anfragen");
  expectError("174", "Weiterleitung nicht moeglich");  // never from HTTPS to HTTP
  expectError("175", "DHV-XC HTTP 404: Adresse nicht gefunden");
  expectError("176", "DHV-XC HTTP 403: Zugriff verweigert");
  // Without an HTTP status the message names the step that failed, never "HTTP -1".
  expectError("182", "DHV-XC: keine Antwort des Servers nach 30 s");
  assert(strstr(lastWarning, "no answer header") && strstr(lastWarning, "timeout"));
  expectError("183", "DHV-XC: Verbindung endet ohne Antwort (esp 0x8008, tls -0x0000, cert 0x0, errno 0)");
  port = 1;  // nobody listens: the service is unreachable
  char refused[96];
  snprintf(refused, sizeof(refused), "DHV-XC: Server nicht erreichbar (esp 0x8004, tls -0x0000, cert 0x0, errno %d)",
           ECONNREFUSED);
  expectError("101", refused);
  port = atoi(argv[1]);
  assert(strstr(lastLog, "Club 101: DHV-XC: Server nicht erreichbar") &&
         strstr(lastLog, "Internal heap free"));
  assert(strstr(lastWarning, "connect failed"));

  configure("", "");
  assert(psramLive == idle && psramAllocations.size() == 1);
  printf("dhv-xc client against the local test API: ok\n");
}
