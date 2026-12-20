import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class WebsocketBufferTest(unittest.TestCase):
    def test_psram_buffers_failures_retry_and_full_size_frames(self):
        source = (ROOT / "components/bdgs/web/bd_ws_out.cpp").read_text()
        source = "\n".join(
            line for line in source.splitlines() if not line.startswith('#include "')
        )
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            test = directory / "test.cpp"
            test.write_text(r'''
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

class String : public std::string {
 public:
  using std::string::string;
  String(const std::string& value) : std::string(value) {}
  bool isEmpty() const { return empty(); }
};

int errors = 0;
#define ESP_LOGE(tag, ...) ((void)(tag), ++errors)
#define ESP_LOGW(tag, ...) ((void)(tag))
#define ESP_LOGI(tag, ...) ((void)(tag))
constexpr int ESP_OK = 0, portMAX_DELAY = 0;
constexpr uint32_t MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2, MALLOC_CAP_INTERNAL = 4;
using SemaphoreHandle_t = void*;
using httpd_handle_t = void*;
constexpr int HTTPD_WS_TYPE_TEXT = 1;
struct httpd_ws_frame_t { int type; uint8_t* payload; size_t len; };
struct BdWsOutStats { int clients; uint32_t dropped, resyncs, oversize, jobsLost; };
bool bd_ws_has_clients();
int bd_ws_client_count();

bool failAllocation = false, failMutex = false;
int allocations = 0, releases = 0, mutexes = 0;
size_t allocatedBytes = 0;
uint32_t allocationCaps = 0;
uint8_t* allocation = nullptr;
void* heap_caps_malloc(size_t size, uint32_t caps) {
  ++allocations;
  allocatedBytes = size;
  allocationCaps = caps;
  if (failAllocation) return nullptr;
  allocation = static_cast<uint8_t*>(malloc(size + 32));
  assert(allocation);
  memset(allocation, 0xa5, size + 32);
  return allocation + 16;
}
void heap_caps_free(void* memory) {
  assert(memory == allocation + 16);
  free(allocation);
  allocation = nullptr;
  ++releases;
}
size_t heap_caps_get_free_size(uint32_t) { return 100000; }
size_t heap_caps_get_largest_free_block(uint32_t) { return 100000; }
SemaphoreHandle_t xSemaphoreCreateMutex() {
  ++mutexes;
  return failMutex ? nullptr : &mutexes;
}
void xSemaphoreTake(SemaphoreHandle_t mutex, int) { assert(mutex); }
void xSemaphoreGive(SemaphoreHandle_t mutex) { assert(mutex); }
uint32_t millis() { return 1; }
int httpd_sess_trigger_close(httpd_handle_t, int) { return ESP_OK; }
int httpd_queue_work(httpd_handle_t, void (*)(void*), void*) { return ESP_OK; }
int httpd_ws_send_frame_async(httpd_handle_t, int, httpd_ws_frame_t*) { return ESP_OK; }
bool ota_verbose_ws = false, flarm_verbose_ws = false, adsl_verbose_ws = false;
size_t strlcpy(char* out, const char* text, size_t cap) {
  if (cap) {
    const size_t count = strlen(text) < cap - 1 ? strlen(text) : cap - 1;
    memcpy(out, text, count);
    out[count] = '\0';
  }
  return strlen(text);
}
const std::string status(200, 's');
size_t bd_ws_status_json(char* out, size_t cap) {
  if (cap <= status.size()) return 0;
  memcpy(out, status.c_str(), status.size() + 1);
  return status.size();
}
''' + source + r'''
int main(int argc, char** argv) {
  assert(argc == 2);
  httpd_handle_t server = &argc;
  const std::string mode = argv[1];
  if (mode == "allocation") {
    failAllocation = true;
    assert(!bd_ws_out_begin(server));
    assert(allocations == 1 && mutexes == 0 && releases == 0 && errors == 1);
    assert(!s_server && !s_mutex && !s_frame);
    assert(!s_rings[0].buf && !s_rings[1].buf);
    failAllocation = false;
  } else if (mode == "mutex") {
    failMutex = true;
    assert(!bd_ws_out_begin(server));
    assert(allocations == 1 && mutexes == 1 && releases == 1 && errors == 1);
    assert(!s_server && !s_mutex && !s_frame && !allocation);
    assert(!s_rings[0].buf && !s_rings[1].buf);
    failMutex = false;
  } else {
    assert(mode == "frames");
  }
  assert(bd_ws_out_begin(server));
  assert(allocationCaps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  assert(allocatedBytes == 2 * 16384 + 8192 + 1);
  const int allocated = allocations, created = mutexes;
  const int fd = 5;
  bd_ws_out_add_client(fd);
  const std::string maximum(8192, 'x');
  bd_ws_send(fd, String(maximum));
  assert(bd_ws_out_begin(server));
  assert(allocations == allocated && mutexes == created);
  assert(take_frame(fd) == maximum.size());
  assert(!memcmp(s_frame, maximum.data(), maximum.size()));

  for (int i = 0; i < 10; ++i) {
    const std::string text(5000, char('a' + i));
    bd_ws_broadcast(String(text));
    assert(take_frame(fd) == text.size());
    assert(!memcmp(s_frame, text.data(), text.size()));
  }
  bd_ws_request_status(fd);
  assert(take_frame(fd) == status.size());
  assert(!strcmp(s_frame, status.c_str()));
  bd_ws_note_dropped();
  assert(take_frame(fd) == strlen("{\"resync\":true}"));
  assert(!strcmp(s_frame, "{\"resync\":true}"));
  assert(take_frame(fd) == 0);
  for (int i = 0; i < 16; ++i) {
    assert(allocation[i] == 0xa5);
    assert(allocation[16 + allocatedBytes + i] == 0xa5);
  }
  heap_caps_free(allocation + 16);
}
''')
            binary = directory / "test"
            subprocess.run(
                ["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 str(test), "-o", str(binary)], check=True,
            )
            for mode in ["allocation", "mutex", "frames"]:
                with self.subTest(mode=mode):
                    subprocess.run([str(binary), mode], check=True, timeout=10)
