import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class AprsV074Test(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        directory = Path(cls.temp.name)
        (directory / "Arduino.h").write_text(r'''
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <type_traits>
using std::abs;
using std::isnan;
class String : public std::string {
public:
  using std::string::string;
  String(const std::string& s) : std::string(s) {}
  template<class T, std::enable_if_t<std::is_arithmetic_v<T>, int> = 0>
  String(T n) : std::string(std::to_string(n)) {}
  String substring(size_t begin, size_t end) const {
    return substr(begin, end - begin);
  }
  int indexOf(const String& text, size_t start = 0) const {
    size_t pos = find(text, start);
    return pos == npos ? -1 : int(pos);
  }
  bool startsWith(const String& text) const { return rfind(text, 0) == 0; }
  void toUpperCase() {
    std::transform(begin(), end(), begin(), [](unsigned char c) { return std::toupper(c); });
  }
};
struct SerialStub {
  template<class T> void println(const T&) {}
  template<class... T> void printf(const char*, T...) {}
};
inline SerialStub Serial;
inline uint32_t testMillis = 0;
inline uint32_t millis() { return testMillis; }
inline double radians(double value) { return value * 3.14159265358979323846 / 180; }
struct { uint64_t getEfuseMac() { return 0; } } ESP;
#define F(text) text
#define log_i(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGD(...) ((void)0)
#define constrain(x, low, high) ((x) < (low) ? (low) : ((x) > (high) ? (high) : (x)))
''')
        (directory / "RadioLib.h").write_text(r'''
#pragma once
class PhysicalLayer {};
class SX1276 {};
class LLCC68 {};
class SX1262 {};
''')
        (directory / "esp_partition.h").write_text(r'''
#pragma once
#include <cstddef>
constexpr int ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_ANY = 2;
struct esp_partition_t { size_t size; };
inline const esp_partition_t* esp_partition_find_first(int, int, const char*) {
  return nullptr;
}
''')
        (directory / "WiFi.h").write_text(r'''
#pragma once
#include "Arduino.h"
class Client {
public:
  std::string output, input;
  size_t cursor = 0, readable = std::string::npos;
  size_t print(const String& text) { output += text; return text.size(); }
  void flush() {}
  void stop() {}
  int connect(const char*, uint32_t) { return 1; }
  int available() { return cursor < std::min(input.size(), readable); }
  int read() { return available() ? input[cursor++] : -1; }
  bool connected() { return true; }
};
using WiFiClient = Client;
''')
        (directory / "freertos").mkdir()
        (directory / "freertos/FreeRTOS.h").write_text(r'''
#pragma once
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(mux) ((void)(mux))
#define portEXIT_CRITICAL(mux) ((void)(mux))
''')
        (directory / "esp_log.h").write_text(r'''
#pragma once
#define ESP_LOGW(...) ((void)0)
''')
        (directory / "bd_net.h").write_text(r'''
#pragma once
inline void bd_net_reevaluate() {}
''')
        (directory / "bd_state.h").write_text(r'''
#pragma once
struct TestSettings { bool sendAPRS = true; };
inline TestSettings settings;
extern Aprs aprs;
''')
        (directory / "TimeLib.h").write_text(r'''
#pragma once
constexpr int timeSet = 1;
inline int timeStatus() { return timeSet; }
inline int hour() { return 1; }
inline int minute() { return 2; }
inline int second() { return 3; }
''')
        radio = (ROOT / "components/bdgs/radio/bd_radio.cpp").read_text()
        throttle = radio[radio.index("static bool ground_aprs_due("):
                         radio.index("static float bd_radio_packet_rssi(")]
        state = (ROOT / "components/bdgs/core/bd_state.cpp").read_text()
        name_functions = state[state.index("String getDeviceName("):]
        source = directory / "test.cpp"
        source.write_text(
            '#include <cassert>\n#include <cstdlib>\n#include <iostream>\n'
            '#include "Arduino.h"\n#include "WiFi.h"\n'
            '#define private public\n'
            f'#include "{ROOT / "components/bdgs/include/aprs.h"}"\n'
            '#undef private\n'
            f'#include "{ROOT / "components/bdgs/aprs/aprs.cpp"}"\n'
            f'#include "{ROOT / "components/bdgs/core/types.cpp"}"\n'
            'Aprs aprs;\n'
            f'#include "{ROOT / "components/bdgs/net/bd_aprs.cpp"}"\n'
            'void store_lock() {}\nvoid store_unlock() {}\n'
            'float bd_radio_noise_floor() { return NAN; }\n'
            'void aprsconsole_print(String) {}\n'
            + throttle + name_functions + r'''
void check(bool condition, const char* message) {
  if (!condition) { std::cerr << message << '\n'; std::exit(1); }
}
void reports() {
  setenv("TZ", "EST5", 1);
  tzset();
  Client client;
  Aprs aprs;
  aprs.setClient(&client);
  aprs.begin("TestGS", "test");
  aprs.initOk = Aprs::INIT_FULL;
  trackingData td{};
  td.devId = "ABCDEF";
  td.adressType = "FNT";
  td.timestamp = 3723;
  td.lat = 48.0001f;
  td.lon = 11.00015f;
  td.alt = 1000;
  td.heading = 90;
  td.speed = 100;
  td.climb = 1;
  td.snr = 7.5f;
  td.aircraftType = acft_Balloon;
  td.onlineTracking = true;
  aprs.sendTrackingData(&td);
  check(client.output ==
    "FNTABCDEF>OGNFNT,qAS,TestGS:/010203h4800.00N/01100.00EO090/053/A=003280 "
    "!W69! id2EABCDEF +197fpm FNT13 7.5dB\r\n",
    "FANET balloon symbol, UTC, coordinate precision or OGN id is incorrect");

  client.output.clear();
  td.onlineTracking = false;
  aprs.sendTrackingData(&td);
  check(client.output.find("idEEABCDEF") != std::string::npos,
        "FANET offline tracking must set both OGN privacy bits");

  client.output.clear();
  td.srcProto = TRACK_SRC_FLARM;
  td.adressType = "ICA";
  td.nativeAircraftType = 8;
  aprs.sendTrackingData(&td);
  check(client.output ==
    "ICAABCDEF>OGFLR,qAS,TestGS:/010203h4800.00N\\01100.00E^090/053/A=003280 "
    "!W69! id21ABCDEF +197fpm \r\n",
    "FLARM must use its own destination, native category and no fabricated SNR");

  client.output.clear();
  td.noTrack = true;
  aprs.sendTrackingData(&td);
  check(client.output.empty(), "FLARM no-track must not be relayed");
  td.noTrack = false;
  td.srcProto = TRACK_SRC_ADSL;
  td.adressType = "OGN";
  td.nativeAircraftType = 7;
  aprs.sendTrackingData(&td);
  check(client.output ==
    "OGNABCDEF>OGADSL,qAS,TestGS:/010203h4800.00N/01100.00Eg090/053/A=003280 "
    "!W69! id1FABCDEF +197fpm \r\n",
    "ADS-L category 7 must map to OGN paraglider");

  const uint8_t ground[] = {0x07, 0xBD, 0xEF, 0xCD, 0, 0, 0, 0, 0, 0, 0x11};
  uint8_t packet[sizeof(ground)];
  memcpy(packet, ground, sizeof(packet));
  trackingData received{};
  check(unpack_ground_trackingdata(packet, &received, -105, 7),
        "ground packet not decoded");
  check(received.onlineTracking && received.state == state_Walking &&
        received.rssi == -105 && received.snr == 7,
        "ground tracking must preserve online flag and signal metadata");
  packet[10] = 0x10;
  check(unpack_ground_trackingdata(packet, &received, -105, 7) &&
        !received.onlineTracking, "ground offline tracking bit not decoded");

  client.output.clear();
  td.srcProto = TRACK_SRC_FANET;
  td.adressType = "FNT";
  td.state = state_Walking;
  td.onlineTracking = true;
  aprs.sendGroundTrackingData(&td);
  check(client.output ==
    "FNTABCDEF>OGNFNT,qAS,TestGS:/010203h4800.00N\\01100.00En "
    "!W69! id3EABCDEF FNT71 7.5dB\r\n",
    "walking report must use static-object symbol and omit altitude");
  client.output.clear();
  td.state = state_Need_medical_help;
  td.onlineTracking = false;
  aprs.sendGroundTrackingData(&td);
  check(client.output.find("E! !W69! idFEABCDEF FNT7D") != std::string::npos,
        "ground emergency symbol or privacy bits are incorrect");
}
void queuedReports() {
  Client client;
  aprs.setClient(&client);
  aprs.begin("TestGS", "test");
  aprs.initOk = Aprs::INIT_FULL;
  aprs.aprs_connected = true;
  testMillis = 100;
  for (int i = 0; i < 24; ++i) {
    std::string name = "Name" + std::to_string(i);
    bd_aprs_name("ABCDEF", name.c_str(), 7);
    name = "changed";
  }
  check(client.output.empty(), "producer must never write to the socket");
  check(bd_aprs_dropped() == 12, "queue must be bounded and drop oldest reports");
  bd_aprs_drain(true);
  check(client.output.find("Name12") != std::string::npos &&
        client.output.find("Name13") == std::string::npos,
        "drain must own its data and send at most one report per pass");
  for (int i = 0; i < 12; ++i) bd_aprs_drain(true);
  check(client.output.find("Name23") != std::string::npos, "latest report lost");
  client.output.clear();
  testMillis = UINT32_MAX-1000;
  bd_aprs_name("ABCDEF", "stale", 7);
  testMillis += 30000;
  bd_aprs_drain(true);
  check(client.output.empty() && bd_aprs_dropped() == 13,
        "old telemetry must expire across clock wrap");
  bd_aprs_name("ABCDEF", "offline", 7);
  bd_aprs_drain(false);
  check(client.output.empty() && bd_aprs_dropped() == 14,
        "OTA or offline mode must not send telemetry");
  aprs.initOk = Aprs::INIT_CONNECTED;
  bd_aprs_name("ABCDEF", "login pending", 7);
  bd_aprs_drain(true);
  check(client.output.empty(), "telemetry must wait for APRS registration");
  aprs.initOk = Aprs::INIT_FULL;
  bd_aprs_drain(true);
  check(client.output.find("login pending") != std::string::npos,
        "registration must not silently discard queued telemetry");
  client.output.clear();
  trackingData data{};
  data.noTrack = true;
  bd_aprs_tracking(data);
  bd_aprs_drain(true);
  check(client.output.empty(), "no-track target must not enter outbound queue");
}
void fragmentedInput() {
  Client client;
  Aprs local;
  local.setClient(&client);
  local.begin("TestGS", "test");
  client.input = "# logresp TestGS verified, server example\r\n";
  client.readable = 10;
  local.readClient();
  check(local.initOk == Aprs::INIT_NONE, "incomplete line interpreted");
  client.readable = std::string::npos;
  local.readClient();
  check(local.initOk == Aprs::INIT_CONNECTED && local._servername == "example",
        "fragmented login line must survive between passes");
  local.begin("TestGS", "test");
  client.input = std::string(2000, 'x') + "\n# logresp TestGS verified, server next\r\n";
  client.cursor = 0;
  local.readClient();
  check(client.cursor == 1024 && local.initOk == Aprs::INIT_NONE,
        "APRS receive work must be bounded");
  local.readClient();
  check(local.initOk == Aprs::INIT_CONNECTED && local._servername == "next",
        "oversized line must be discarded and parser must recover");
}
void rateLimit() {
  testMillis = 0;
  check(ground_aprs_due(1, 1), "first ground report at time zero blocked");
  check(!ground_aprs_due(1, 1), "duplicate at time zero allowed");
  testMillis = 59999;
  check(!ground_aprs_due(1, 1), "report before one minute allowed");
  testMillis = 60000;
  check(ground_aprs_due(1, 1), "report at one minute blocked");
  check(!ground_aprs_due(1, 1), "duplicate in same millisecond allowed");
  check(ground_aprs_due(2, 1), "different vendor incorrectly throttled");
  check(ground_aprs_due(1, 2), "different address incorrectly throttled");
  testMillis = UINT32_MAX - 1000;
  check(ground_aprs_due(3, 3), "first report before wrap blocked");
  testMillis += 59999;
  check(!ground_aprs_due(3, 3), "wrap allowed report before one minute");
  ++testMillis;
  check(ground_aprs_due(3, 3), "wrap blocked report at one minute");
}
void displayStorage() {
  trackingData fanet{};
  fanet.vid = 0xAB;
  fanet.fanet_id = 0xCDEF;
  fanet.timestamp = 1;
  fanet.srcProto = TRACK_SRC_FANET;
  fanet.aircraftType = acft_Paraglider;
  fanet.state = state_Flying;
  fanet.name = "Anna";
  testMillis = 1234;
  int first = storeTrackingData(fanet);
  check(trackingStore[first].received && trackingStore[first].receivedMs == 1234,
        "display receive age must use monotonic packet time");
  trackingData flarm = fanet;
  flarm.srcProto = TRACK_SRC_FLARM;
  flarm.name = "Markus";
  int second = storeTrackingData(flarm);
  check(first != second, "equal FANET and FLARM addresses must not overwrite each other");
  fanet.timestamp = 100000;
  fanet.name = "";
  testMillis = 5678;
  check(storeTrackingData(fanet) == first, "same protocol/address must update existing slot");
  check(trackingStore[first].name == "Anna", "position updates must preserve received names");
  check(trackingStore[second].name == "Markus", "protocol-separated names were corrupted");
  check(trackingStore[first].receivedMs == 5678, "position update failed to refresh display age");
  fanet.state = state_Walking;
  fanet.aircraftType = acft_Other;
  storeTrackingData(fanet);
  check(trackingStore[first].aircraftType == acft_Paraglider &&
        trackingStore[first].state == state_Walking,
        "ground packets must retain a known paraglider type for the pedestrian icon");
  setDeviceName(fanet.vid, fanet.fanet_id, "AnnaLive");
  check(trackingStore[first].name == "AnnaLive", "FANET name packet did not update target");
  check(trackingStore[second].name == "Markus", "FANET name packet overwrote a FLARM target");
}
int main(int argc, char** argv) {
  check(argc == 2, "test mode missing");
  if (std::string(argv[1]) == "reports") reports();
  else if (std::string(argv[1]) == "storage") displayStorage();
  else if (std::string(argv[1]) == "queue") queuedReports();
  else if (std::string(argv[1]) == "input") fragmentedInput();
  else rateLimit();
}
''')
        cls.binary = directory / "test"
        result = subprocess.run(
            ["g++", "-std=c++17", "-I", str(directory),
             "-I", str(ROOT / "components/bdgs/include"),
             str(source), "-o", str(cls.binary)],
            capture_output=True, text=True,
        )
        if result.returncode:
            raise RuntimeError(result.stderr)

    def test_protocol_reports_and_ground_online_flag(self):
        result = subprocess.run([str(self.binary), "reports"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_ground_rate_limit_exact_boundary_and_millis_wrap(self):
        result = subprocess.run([str(self.binary), "rate"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_display_packet_age_and_protocol_separated_storage(self):
        result = subprocess.run([str(self.binary), "storage"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_outbound_queue_ownership_capacity_deadline_and_privacy(self):
        result = subprocess.run([str(self.binary), "queue"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_fragmented_and_oversized_input_is_bounded_and_recovers(self):
        result = subprocess.run([str(self.binary), "input"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
