import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def run_cpp(source):
    with tempfile.TemporaryDirectory() as directory:
        directory = Path(directory)
        test = directory / "test.cpp"
        test.write_text(source)
        binary = directory / "test"
        subprocess.run(
            ["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
             str(test), "-o", str(binary)], check=True,
        )
        subprocess.run([str(binary)], check=True)


class WatchdogTest(unittest.TestCase):
    def test_startup_reconfigures_the_runtime_deadline_and_preserves_idle_watch(self):
        source = (ROOT / "components/bdgs/app/bd_app.cpp").read_text()
        setup = source[source.index("static void configure_task_watchdog()"):
                       source.index("// --- boot banner")]
        run_cpp(r'''
#include <cassert>
#include <cstdint>
#define CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0 0
#define CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1 1
#define ESP_ERROR_CHECK(result) assert((result) == 0)
struct esp_task_wdt_config_t {
  uint32_t timeout_ms, idle_core_mask;
  bool trigger_panic;
};
esp_task_wdt_config_t actual = {5000, 2, false};
int esp_task_wdt_reconfigure(const esp_task_wdt_config_t* config) {
  actual = *config;
  return 0;
}
''' + setup + r'''
int main() {
  configure_task_watchdog();
  // The Kconfig maximum is 60 s, so a defaults-only change is insufficient.
  assert(actual.timeout_ms == 120000 && actual.trigger_panic);
  assert(actual.idle_core_mask == 2);
}
''')

    def test_waiting_caller_does_not_hide_an_idle_deadlock(self):
        source = (ROOT / "components/bdgs/net/bd_net.cpp").read_text()
        wait = source[source.index("static void wait_for_net_call("):
                      source.index("bool bd_net_call(")]
        run_cpp(r'''
#include <cassert>
#include <initializer_list>
#define ESP_OK 0
#define pdTRUE 1
#define pdMS_TO_TICKS(n) (n)
#define portENTER_CRITICAL(mux) ((void)0)
#define portEXIT_CRITICAL(mux) ((void)0)
using SemaphoreHandle_t = int;
enum { CALL_IDLE, CALL_QUEUED, CALL_RUNNING };
int s_call_state = CALL_RUNNING, attempts = 0, feeds = 0;
bool watched = true;
int esp_task_wdt_status(void*) { return watched ? ESP_OK : -1; }
int xSemaphoreTake(int, int) { return ++attempts > 3 ? pdTRUE : 0; }
void bd_watchdog_feed() { ++feeds; }
''' + wait + r'''
int main() {
  wait_for_net_call(0);
  assert(feeds == 3);
  for (int state : {CALL_IDLE, CALL_QUEUED}) {
    s_call_state = state;
    feeds = attempts = 0;
    wait_for_net_call(0);
    assert(feeds == 0);
  }
  s_call_state = CALL_RUNNING;
  watched = false;
  feeds = attempts = 0;
  wait_for_net_call(0);
  assert(feeds == 0);
}
''')

    def test_unrelated_ota_packets_cannot_extend_the_ack_deadline(self):
        source = (ROOT / "components/bdgs/ota/ota_gs.cpp").read_text()
        wait = source[source.index("static bool waitForAck("):
                      source.index("static bool sendStart(")]
        run_cpp(r'''
#include <cassert>
#include <cstdint>
#include <cstddef>
uint32_t now = UINT32_MAX-15;
uint32_t millis() { return now; }
struct OtaAckInfo {};
bool matching = false;
int packets = 0;
bool waitForPacket(uint8_t*, size_t&, uint32_t timeout) {
  assert(timeout > 0 && timeout <= 40);
  now += timeout < 10 ? timeout : 10;
  ++packets;
  return true;
}
bool parseOtaAck(uint8_t*, size_t, uint32_t, OtaAckInfo&) { return matching; }
''' + wait + r'''
int main() {
  const uint32_t started = now;
  OtaAckInfo info;
  assert(!waitForAck(1, info, 40));
  assert(now-started == 40 && packets == 4);
  matching = true;
  assert(waitForAck(1, info, 40));
}
''')

    def test_radio_silence_exclusions_and_device_fault_recovery(self):
        source = (ROOT / "components/bdgs/radio/bd_radio.cpp").read_text()
        state = source[source.index("static bool s_radio_fault"):
                       source.index("// --- interrupt / light-sleep wake")]
        tick = source[source.index("static void radio_watchdog_tick()"):
                      source.index("static void radio_task(")]
        run_cpp(r'''
#include <cassert>
#include <cstdint>
template <typename... Args> void log_error(Args...) {}
#define ESP_LOGE(tag, format, ...) log_error(__VA_ARGS__)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
#define RADIOLIB_ERR_NONE 0
#define RADIOLIB_ERR_CHIP_NOT_FOUND -2
#define RADIOLIB_ERR_SPI_CMD_TIMEOUT -3
#define RADIOLIB_ERR_SPI_CMD_INVALID -4
#define RADIOLIB_ERR_SPI_CMD_FAILED -5
#define RADIOLIB_SX127X_REG_OP_MODE 1
#define RADIOLIB_SX127X_RXCONTINUOUS 5
#define RADIOLIB_SX126X_CMD_GET_STATUS 0xc0
#define RADIOLIB_SX126X_STATUS_MODE_RX 0x50
#define RADIOLIB_MODULE_SPI_WIDTH_STATUS 0
#define BD_PIN_LORA_DIO1 1
#define pdMS_TO_TICKS(n) (n)
using gpio_num_t = int;
enum RadioModuleType { RADIO_MODULE_SX1276, RADIO_MODULE_SX1262 };
enum RadioMode { RADIO_MODE_FANET, RADIO_MODE_FLARM_LOW, RADIO_MODE_ADSL_LOW };
uint32_t now = 0;
uint32_t millis() { return now; }
int starts = 0, inits = 0, reboots = 0, reads = 0;
int16_t startCode = 0, spiCode = 0;
bool ota = false, otaUploadInProgress = false, initOk = true;
bool receivedFlag = false, s_rx_asleep = false, packetDuringRead = false;
uint8_t chipStatus = 0x50;
struct { bool receiveFanet = true, receiveFlarm = true, receiveAdsl = true; } settings;
bool ota_gs_busy() { return ota; }
void webconsole_print(const char*) {}
void vTaskDelay(int) {}
void esp_restart() { ++reboots; }
void gpio_intr_disable(int) {}
void irq_pin_restore() {}
struct Radio {
  int16_t startReceive() { ++starts; return startCode; }
} phy;
Radio* radio_phy = &phy;
RadioModuleType lora_module = RADIO_MODULE_SX1262;
RadioMode radio_mode = RADIO_MODE_FANET;
struct Module {
  enum { BITS_0 = 0 };
  struct { uint8_t widths[1] = {8}; } spiConfig;
  uint8_t SPIreadRegister(int) { ++reads; return chipStatus == 0x50 ? 5 : 0; }
  int16_t SPIreadStream(int, uint8_t* status, int, bool, bool) {
    assert(spiConfig.widths[0] == BITS_0);
    ++reads;
    *status = chipStatus;
    if (packetDuringRead) receivedFlag = true;
    return spiCode;
  }
} module;
Module* s_module = &module;
''' + state + r'''
bool init_lora_radio() {
  ++inits;
  radio_phy = initOk ? &phy : nullptr;
  if (initOk) chipStatus = 0x50;
  return initOk;
}
bool configure_lora_radio(bool) {
  radio_mode = RADIO_MODE_FANET;
  return bd_radio_start_receive() == 0;
}
''' + tick + r'''
void reset() {
  now = 0;
  starts = inits = reboots = reads = 0;
  startCode = spiCode = 0;
  ota = otaUploadInProgress = s_rx_asleep = receivedFlag = packetDuringRead = false;
  initOk = true;
  chipStatus = 0x50;
  radio_phy = &phy;
  lora_module = RADIO_MODULE_SX1262;
  settings.receiveFanet = settings.receiveFlarm = settings.receiveAdsl = true;
  s_radio_fault = s_radio_config_fault = false;
  s_radio_recovery_stage = s_radio_bad_checks = 0;
  s_radio_health_ms = s_radio_recovery_ms = 0;
}
int main() {
  reset();
  // A whole day without packets is healthy, in every protocol mode.
  for (int i = 1; i <= 2880; ++i) {
    now = i * 30000u;
    radio_mode = static_cast<RadioMode>(i % 3);
    radio_watchdog_tick();
    assert(module.spiConfig.widths[0] == 8);
  }
  radio_note_read_error(-7); // bad frame, not a device/SPI fault
  assert(!s_radio_fault && starts == 0 && inits == 0 && reboots == 0);
  reset();
  chipStatus = 0x20;
  s_rx_asleep = true;
  now = 30000;
  radio_watchdog_tick();
  s_rx_asleep = false;
  ota = true;
  radio_watchdog_tick();
  ota = false;
  otaUploadInProgress = true;
  radio_watchdog_tick();
  otaUploadInProgress = false;
  settings.receiveFanet = settings.receiveFlarm = settings.receiveAdsl = false;
  radio_watchdog_tick();
  assert(reads == 0 && starts == 0);
  settings.receiveFanet = true;
  packetDuringRead = true;
  radio_watchdog_tick();
  assert(starts == 0);
  receivedFlag = packetDuringRead = false;
  now += 30000;
  radio_watchdog_tick();
  assert(starts == 0); // first non-RX sample
  now += 30000;
  radio_watchdog_tick();
  assert(starts == 1 && inits == 0 && reboots == 0);
  now += 30000;
  radio_watchdog_tick();
  initOk = false;
  now += 30000;
  radio_watchdog_tick();
  assert(inits == 1 && reboots == 0);
  now += 29999;
  radio_watchdog_tick();
  assert(reboots == 0);
  ++now;
  radio_watchdog_tick();
  assert(reboots == 1);
  reset();
  // Partial modem configuration needs reinitialization even if RX can start.
  s_radio_fault = s_radio_config_fault = true;
  now = UINT32_MAX - 10000;
  radio_watchdog_tick();
  assert(starts == 1 && s_radio_fault);
  now += 30000;
  radio_watchdog_tick();
  assert(inits == 1 && !s_radio_fault && !s_radio_config_fault);
  now += 300000;
  radio_watchdog_tick();
  assert(s_radio_recovery_stage == 0);
  radio_note_read_error(RADIOLIB_ERR_SPI_CMD_FAILED);
  radio_watchdog_tick();
  assert(starts == 3 && reboots == 0);
}
''')

    def test_internet_fallback_continuous_failures_and_pause_windows(self):
        source = (ROOT / "components/bdgs/net/bd_net.cpp").read_text()
        probe = source[source.index("static bool internet_probe("):
                       source.index("// --- state")]
        run_cpp(r'''
#include <cassert>
#include <cstdint>
#include <string>
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
#define CONFIG_BDGS_INTERNET_CHECK_S 1
#define pdMS_TO_TICKS(n) (n)
using String = std::string;
uint32_t now = 1, s_internet_last_check_ms = 0, s_internet_failed_since_ms = 0;
const uint32_t INTERNET_WATCHDOG_MS = 300000;
bool connected = true, ota = false, otaUploadInProgress = false;
bool s_internet_ever_connected = false, s_internet_primary_failed = false;
String s_internet_status = "not avaliable";
int primaryCode = 200, fallbackCode = -1, primaryCalls = 0, fallbackCalls = 0;
int reboots = 0, clients = 0;
uint32_t millis() { return now; }
bool bd_net_sta_connected() { return connected; }
bool ota_gs_busy() { return ota; }
int ap_client_count() { return clients; }
void webconsole_print(const char*) {}
void service_reception() {}
void vTaskDelay(int) {}
void esp_restart() { ++reboots; }
uint32_t ms_since(uint32_t n, uint32_t then) {
  const int32_t diff = static_cast<int32_t>(n - then);
  return diff > 0 ? static_cast<uint32_t>(diff) : 0;
}
struct HTTPClient {
  bool primary = false;
  void setTimeout(int) {}
  bool begin(const char* url) {
    primary = std::string(url).find("breezedude") != std::string::npos;
    return true;
  }
  int GET() {
    if (primary) { ++primaryCalls; return primaryCode; }
    ++fallbackCalls;
    return fallbackCode;
  }
  void end() {}
};
''' + probe + r'''
int main() {
  update_internet_status();
  assert(s_internet_status == "ok" && fallbackCalls == 0);
  primaryCode = -1;
  fallbackCode = 204;
  for (int i = 0; i < 100; ++i) {
    now += 15001;
    update_internet_status();
  }
  assert(reboots == 0 && s_internet_status == "ok" && fallbackCalls == 100);
  fallbackCode = -1;
  now += 1000000;
  update_internet_status();
  assert(reboots == 0 && s_internet_failed_since_ms);
  now += 299999;
  update_internet_status();
  assert(reboots == 0);
  connected = false;
  update_internet_status();
  assert(!s_internet_failed_since_ms);
  connected = true;
  now += 15001;
  update_internet_status();
  assert(reboots == 0);
  ota = true;
  now += 300001;
  update_internet_status();
  assert(!s_internet_failed_since_ms && reboots == 0);
  ota = false;
  now += 15001;
  update_internet_status();
  clients = 1;
  now += 300001;
  update_internet_status();
  assert(!s_internet_failed_since_ms && reboots == 0);
  clients = 0;
  now += 15001;
  update_internet_status();
  now += 300001;
  update_internet_status();
  assert(reboots == 1);
  // No reboot loop on a station that has never reached the internet.
  reboots = 0;
  s_internet_ever_connected = false;
  for (int i = 0; i < 100; ++i) {
    now += 15001;
    update_internet_status();
  }
  assert(reboots == 0);
}
''')
