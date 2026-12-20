import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


class OgnTest(unittest.TestCase):
    def test_runtime_filter_privacy_reconfiguration_and_reconnect(self):
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            for name in ["freertos", "lwip"]:
                (directory / name).mkdir()
            (directory / "freertos/FreeRTOS.h").write_text("""
#pragma once
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(mux) ((void)(mux))
#define portEXIT_CRITICAL(mux) ((void)(mux))
""")
            (directory / "lwip/sockets.h").write_text("#include <sys/socket.h>\n")
            (directory / "esp_log.h").write_text("""
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGD(...) ((void)0)
""")
            (directory / "Arduino.h").write_text("""
#pragma once
#include <stdint.h>
extern uint32_t testMillis;
inline uint32_t millis() { return testMillis; }
""")
            (directory / "WiFiClient.h").write_text("""
#pragma once
#include <sys/socket.h>
#include <unistd.h>
#include <stdint.h>
extern int peerSocket;
extern bool allowConnect;
class WiFiClient {
  int socket_ = -1;
 public:
  ~WiFiClient() { stop(); }
  int connect(const char*, uint16_t) {
    if (!allowConnect) return 0;
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets)) return 0;
    socket_ = sockets[0];
    peerSocket = sockets[1];
    return 1;
  }
  void stop() {
    if (socket_ >= 0) close(socket_);
    if (peerSocket >= 0) close(peerSocket);
    socket_ = peerSocket = -1;
  }
  bool connected() { return socket_ >= 0; }
  int fd() { return socket_; }
  int available() {
    char byte;
    return socket_ >= 0 && recv(socket_, &byte, 1, MSG_PEEK | MSG_DONTWAIT) > 0;
  }
  int read() {
    unsigned char byte;
    return recv(socket_, &byte, 1, MSG_DONTWAIT) == 1 ? byte : -1;
  }
};
""")
            executable = directory / "ogn_runtime"
            subprocess.run([
                "g++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
                "-I", str(directory), "-I", str(DISPLAY),
                str(ROOT / "tests/ogn_runtime_test.cpp"),
                str(DISPLAY / "ogn.cpp"), str(DISPLAY / "ogn_model.cpp"),
                "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True, timeout=10)

    def test_position_altitude_privacy_age_and_local_priority(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "ogn_test"
            subprocess.run([
                "g++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
                "-I", str(DISPLAY), str(ROOT / "tests/ogn_model_test.cpp"),
                *[str(DISPLAY / name) for name in [
                    "ogn_model.cpp", "display_model.cpp", "forecast_model.cpp", "widget_model.cpp",
                    "sites_model.cpp", "sites_db.cpp"]],
                "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
