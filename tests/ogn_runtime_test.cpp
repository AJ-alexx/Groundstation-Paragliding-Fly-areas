#include "ogn.h"

#include <cassert>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/socket.h>

uint32_t testMillis = 0;
int peerSocket = -1;
bool allowConnect = true;

static void receive(const std::string& line) {
  assert(send(peerSocket, line.data(), line.size(), 0) == int(line.size()));
  ognTick(true);
}

int main() {
  flat::OgnFavorite config[flat::OGN_FAVORITES];
  config[0].enabled = true;
  strcpy(config[0].callsign, "FLRABC123");
  ognConfigure(config, true);
  assert(ognTick(true));
  char login[160] = {};
  assert(recv(peerSocket, login, sizeof(login)-1, MSG_DONTWAIT) > 0);
  assert(strstr(login, "pass -1") && strstr(login, "filter b/FLRABC123\r\n"));
  receive("# logresp N0CALL unverified, server SYNTHETIC\r\n");
  char status[96];
  ognRead(nullptr, status, sizeof(status));
  assert(strstr(status, "OGN verbunden"));
  const time_t now = time(nullptr);
  char utc[16];
  const auto* tm = gmtime(&now);
  strftime(utc, sizeof(utc), "%H%M%S", tm);
  const std::string packet = std::string("FLRABC123>OGFLR,qAS,SYNTHETIC:/")+utc+
      "h4912.34N/00845.67E'180/050/A=005000 !W12! id06ABC123 +200fpm\r\n";
  receive(std::string(600, 'x')+"\n"+packet);
  flat::OgnPosition positions[flat::OGN_FAVORITES];
  ognRead(positions);
  assert(positions[0].available && positions[0].hasAltitude && positions[0].altitude == 1524);
  assert(!positions[1].available);
  flat::OgnFavorite mismatched[flat::OGN_FAVORITES];
  mismatched[0] = config[0];
  strcpy(mismatched[0].callsign, "FNTABC123");
  ognRead(positions, nullptr, 0, mismatched);
  assert(!positions[0].available);
  ognRead(positions, nullptr, 0, config);
  assert(positions[0].available);
  const auto timestamp = positions[0].timestamp;
  testMillis = 1000;
  assert(ognTick(false));
  ognRead(positions);
  assert(positions[0].timestamp == timestamp && positions[0].available);
  testMillis = 61000;
  ognTick(true);
  receive("# logresp N0CALL unverified, server SYNTHETIC\r\n");
  std::string hidden = packet;
  hidden.replace(hidden.find(" id")+3, 2, "86");
  receive(hidden);
  ognRead(positions);
  assert(!positions[0].available);
  receive(packet);
  ognRead(positions);
  assert(positions[0].available);
  assert(!ognTick(true, true));
  ognRead(positions, status, sizeof(status));
  assert(!positions[0].available && strstr(status, "Night power saving"));
  strcpy(config[0].callsign, "FNTABC123");
  ognConfigure(config, true);
  ognRead(positions);
  assert(!positions[0].available);
  ognTick(true);
  testMillis += 21000;
  ognTick(true);
  ognRead(nullptr, status, sizeof(status));
  assert(strstr(status, "Zeitueberschreitung"));
  ognConfigure(config, false);
  assert(!ognTick(true));
  ognRead(nullptr, status, sizeof(status));
  assert(!strcmp(status, "OGN aus"));
}
