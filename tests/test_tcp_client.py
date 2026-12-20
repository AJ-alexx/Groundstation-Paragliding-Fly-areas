import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class TcpWriteTest(unittest.TestCase):
    def test_deadline_partial_writes_errors_and_clock_wrap(self):
        source = (ROOT / "components/compat/TcpClient.cpp").read_text()
        write = source[source.index("size_t WiFiClient::write(const uint8_t*"):]
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            test = directory / "test.cpp"
            test.write_text(r'''
#include <cassert>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <sys/socket.h>
uint32_t now = 0;
uint32_t millis() { return now; }
void delay(uint32_t duration) { now += duration; }
constexpr uint32_t WRITE_TIMEOUT_MS = 250;
#define ESP_LOGD(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
int mode = 0, calls = 0;
int fake_send(int, const uint8_t*, size_t size, int flags) {
  assert(flags & MSG_DONTWAIT);
  ++calls;
  if (mode == 0) { errno = EAGAIN; return -1; }
  if (mode == 1) return size > 2 ? 2 : int(size);
  if (mode == 2) { errno = ECONNRESET; return -1; }
  if (mode == 3) { now += 100; return 1; }
  errno = EINTR;
  return -1;
}
#define send fake_send
struct WiFiClient {
  int fd_ = 1;
  void stop() { fd_ = -1; }
  size_t write(const uint8_t*, size_t);
  size_t write(uint8_t);
};
''' + write + r'''
int main() {
  uint8_t bytes[10] = {};
  for (uint32_t start : {0u, UINT32_MAX-100}) {
    now = start;
    mode = calls = 0;
    WiFiClient client;
    assert(client.write(bytes, sizeof(bytes)) == 0);
    assert(client.fd_ == -1 && now-start == 250 && calls == 50);
  }
  now = 0;
  mode = 1;
  WiFiClient partial;
  assert(partial.write(bytes, sizeof(bytes)) == sizeof(bytes));
  assert(partial.fd_ == 1);
  mode = 2;
  assert(partial.write(bytes, 1) == 0 && partial.fd_ == -1);
  now = 0;
  mode = 3;
  WiFiClient progress;
  assert(progress.write(bytes, sizeof(bytes)) == 3);
  assert(progress.fd_ == -1 && now == 300);
  now = 0;
  mode = 4;
  WiFiClient interrupted;
  assert(interrupted.write(bytes, 1) == 0);
  assert(interrupted.fd_ == -1 && now == 250);
}
''')
            binary = directory / "test"
            subprocess.run(
                ["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 str(test), "-o", str(binary)], check=True,
            )
            subprocess.run([str(binary)], check=True)
