import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class ForwardSchedulingTest(unittest.TestCase):
    def test_one_upload_per_pass_failure_backoff_and_ota_priority(self):
        source = (ROOT / "components/bdgs/net/bd_net.cpp").read_text()
        process = source[source.index("static void process_forward_queue()"):
                         source.index("String getInternetConnectionStatus()")]
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            test = directory / "test.cpp"
            test.write_text(r'''
#include <cassert>
#include <cstdint>
#include <string>
class String : public std::string {
 public:
  using std::string::string;
  String(const std::string& value) : std::string(value) {}
  String(int value) : std::string(std::to_string(value)) {}
};
String operator+(const String& value, int number) {
  return std::string(value) + std::to_string(number);
}
uint32_t now = 0;
uint32_t millis() { return now; }
bool connected = true, ota = false;
int queued = 4, posts = 0, code = 200, handovers = 0, noted = 0;
bool bd_net_sta_connected() { return connected; }
bool ota_gs_busy() { return ota; }
void run_handed_over_call() { ++handovers; }
void bd_diag_note_upload(int) { ++noted; }
void webconsole_print(const String&) {}
struct { String deviceName = "TestGS"; } settings;
struct ForwardQueueItem { String url, payload; };
bool forward_queue_pop(ForwardQueueItem*) {
  if (!queued) return false;
  --queued;
  return true;
}
struct HTTPClient {
  void setTimeout(int) {}
  void begin(const String&) {}
  void addHeader(const String&, const String&) {}
  int POST(const String&) { ++posts; return code; }
  void end() {}
};
#define HTTPTIMEOUT 8000
#define ESP_LOGD(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
int s_last_forward_code = 0;
uint32_t s_last_forward_ms = 0;
''' + process + r'''
int main() {
  process_forward_queue();
  assert(posts == 1 && queued == 3 && noted == 1 && handovers == 1);
  process_forward_queue();
  assert(posts == 1);
  now = 250;
  ota = true;
  process_forward_queue();
  assert(posts == 1 && queued == 3 && handovers == 2);
  ota = false;
  code = -1;
  process_forward_queue();
  assert(posts == 2 && queued == 2);
  now += 29999;
  process_forward_queue();
  assert(posts == 2);
  ++now;
  connected = false;
  process_forward_queue();
  assert(posts == 2);
  connected = true;
  code = 200;
  process_forward_queue();
  assert(posts == 3 && queued == 1);
  now = UINT32_MAX-100;
  code = 503;
  process_forward_queue();
  assert(posts == 4 && queued == 0);
  ++queued;
  now += 29999;
  process_forward_queue();
  assert(posts == 4);
  ++now;
  code = 200;
  process_forward_queue();
  assert(posts == 5 && queued == 0);
}
''')
            binary = directory / "test"
            subprocess.run(
                ["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 str(test), "-o", str(binary)], check=True,
            )
            subprocess.run([str(binary)], check=True)
