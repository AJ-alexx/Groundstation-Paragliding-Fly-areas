#include "widget_model.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_TIMEOUT = 1,
    ESP_ERR_HTTP_MAX_REDIRECT = 2, ESP_ERR_HTTP_REDIRECT_DOWNGRADE = 3,
    ESP_ERR_INVALID_ARG = 4;
constexpr size_t MAX_BODY = 262144;

struct Response {
  int status;
  std::string body;
  int64_t length = -2;
  esp_err_t redirectError = ESP_OK;
  int64_t elapsedUs = 0;
};
struct Client {
  size_t index = 0, offset = 0;
  std::string cached;
};
using esp_http_client_handle_t = Client*;
struct esp_http_client_config_t {
  const char* url = nullptr;
  esp_err_t (*crt_bundle_attach)(void*) = nullptr;
  int timeout_ms = 0, buffer_size = 0, buffer_size_tx = 0;
  bool disable_auto_redirect = false;
};
static std::vector<Response> responses;
static int opens = 0, redirects = 0, clears = 0, cleanups = 0;
static int64_t clockUs = 0;

static int64_t esp_timer_get_time() { return clockUs; }
static esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }
static const char* esp_err_to_name(esp_err_t error) {
  switch (error) {
    case ESP_ERR_TIMEOUT: return "ESP_ERR_TIMEOUT";
    case ESP_ERR_HTTP_MAX_REDIRECT: return "ESP_ERR_HTTP_MAX_REDIRECT";
    case ESP_ERR_HTTP_REDIRECT_DOWNGRADE: return "ESP_ERR_HTTP_REDIRECT_DOWNGRADE";
    case ESP_ERR_INVALID_ARG: return "ESP_ERR_INVALID_ARG";
    default: return "ESP_FAIL";
  }
}
static Client* esp_http_client_init(const esp_http_client_config_t* options) {
  assert(options->crt_bundle_attach && options->disable_auto_redirect);
  assert(std::strncmp(options->url, "https://", 8) == 0);
  return new Client;
}
static esp_err_t esp_http_client_open(Client* client, int) {
  client->index = opens++;
  client->offset = 0;
  assert(client->index < responses.size());
  return ESP_OK;
}
static int64_t esp_http_client_fetch_headers(Client* client) {
  const auto& response = responses[client->index];
  clockUs += response.elapsedUs;
  if (response.status != 200) client->cached += response.body;
  return response.length == -2 ? static_cast<int64_t>(response.body.size()) : response.length;
}
static int esp_http_client_get_status_code(Client* client) {
  return responses[client->index].status;
}
static esp_err_t esp_http_client_set_redirection(Client* client) {
  ++redirects;
  return responses[client->index].redirectError;
}
static esp_err_t esp_http_client_close(Client*) { return ESP_OK; }
static esp_err_t esp_http_client_clear_response_buffer(Client* client) {
  ++clears;
  client->cached.clear();
  return ESP_OK;
}
static int esp_http_client_read(Client* client, char* buffer, int capacity) {
  if (!client->cached.empty()) {
    const size_t count = std::min(client->cached.size(), static_cast<size_t>(capacity));
    std::memcpy(buffer, client->cached.data(), count);
    client->cached.erase(0, count);
    return static_cast<int>(count);
  }
  const auto& body = responses[client->index].body;
  const size_t count = std::min(body.size()-client->offset, static_cast<size_t>(capacity));
  std::memcpy(buffer, body.data()+client->offset, count);
  client->offset += count;
  return static_cast<int>(count);
}
static bool esp_http_client_is_complete_data_received(Client* client) {
  return client->cached.empty() && client->offset == responses[client->index].body.size();
}
static esp_err_t esp_http_client_cleanup(Client* client) {
  ++cleanups;
  delete client;
  return ESP_OK;
}

#include "widget_download.inc"

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string mode = argv[1], svgBody = "<svg>widget</svg>";
  bool expected = true;
  const char* message = "";
  if (mode == "direct") {
    responses = {{200, svgBody}};
  } else if (mode == "chain") {
    responses = {{301, "old body"}, {307, "another body"}, {308, "third body"}, {200, svgBody}};
  } else if (mode == "loop") {
    responses = {{301, "loop"}, {301, "loop"}, {301, "loop"}, {301, "loop"}};
    expected = false;
    message = "ESP_ERR_HTTP_MAX_REDIRECT";
  } else if (mode == "downgrade" || mode == "missing_location") {
    responses = {{301, "redirect"}};
    responses[0].redirectError = mode == "downgrade" ? ESP_ERR_HTTP_REDIRECT_DOWNGRADE
                                                   : ESP_ERR_INVALID_ARG;
    expected = false;
    message = esp_err_to_name(responses[0].redirectError);
  } else if (mode == "deadline") {
    responses = {{301, "first"}, {301, "second"}};
    responses[0].elapsedUs = responses[1].elapsedUs = 16000000;
    expected = false;
    message = "ESP_ERR_TIMEOUT";
  } else if (mode == "oversize") {
    responses = {{301, "redirect"}, {200, "svg"}};
    responses[1].length = MAX_BODY+1;
    expected = false;
    message = "HTTP 200";
  } else if (mode == "not_found") {
    responses = {{301, "redirect"}, {404, "not found"}};
    expected = false;
    message = "HTTP 404";
  } else {
    const int code = std::stoi(mode);
    responses = {{code, "redirect HTML must not become SVG"}, {200, svgBody}};
    responses[1].length = 0;  // A chunked final response remains supported.
  }
  flat::WidgetConfig config;
  config.station = 47800;
  std::string svg;
  char error[96] = {};
  assert(download(config, svg, error, sizeof(error)) == expected);
  assert(cleanups == 1);
  if (expected) {
    assert(svg == svgBody && !error[0]);
    assert(clears == redirects);
  } else {
    assert(std::strstr(error, message));
  }
  if (mode == "chain") assert(opens == 4 && redirects == 3);
  if (mode == "loop") assert(opens == 4 && redirects == 3);
  if (mode == "downgrade" || mode == "missing_location") assert(opens == 1);
  if (mode == "deadline") assert(opens == 2);
}
