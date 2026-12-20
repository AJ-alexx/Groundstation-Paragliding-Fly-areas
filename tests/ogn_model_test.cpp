#include "display_model.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

int main(int argc, char**) {
  flat::OgnFavorite favorites[flat::OGN_FAVORITES];
  favorites[0].enabled = true;
  strcpy(favorites[0].callsign, "FNT000001");
  char login[160];
  assert(flat::ognLogin(favorites, login, sizeof(login)));
  if (argc > 1) { fputs(login, stdout); return 0; }
  assert(strstr(login, "pass -1") && strstr(login, "filter b/FNT000001\r\n"));
  strcpy(favorites[1].callsign, "FLRABC123");
  favorites[1].enabled = true;
  assert(flat::ognLogin(favorites, login, sizeof(login)));
  assert(strstr(login, "filter b/FNT000001/FLRABC123\r\n"));
  assert(!flat::ognLogin(favorites, login, 16));
  strcpy(favorites[1].callsign, "FLRABC12*");
  assert(!flat::ognLogin(favorites, login, sizeof(login)));
  assert(!flat::validOgnCallsign("FLRABC123/FLR000001"));

  constexpr int64_t midnight = 1728000000;
  constexpr int64_t now = midnight+43230;
  const std::string packet =
      "FLRABC123>OGFLR,qAS,SYNTHETIC:/120000h4912.34N/00845.67E'180/050/A=005000"
      " !W12! id06ABC123 +200fpm";
  flat::OgnPosition position;
  assert(flat::parseOgnPosition(packet.c_str(), now, position) == flat::OgnParseResult::Position);
  assert(position.available && position.hasAltitude);
  assert(std::abs(position.altitude-1524) < 0.01);
  assert(std::abs(position.lat-(49+12.34/60)) < 0.000001);
  assert(std::abs(position.lon-(8+45.67/60)) < 0.000001);
  assert(position.timestamp == midnight+43200);
  assert(position.state == flat::OgnFlightState::Unknown);
  assert(flat::ognFresh(position, midnight+43379));
  assert(!flat::ognFresh(position, midnight+43380));
  assert(!flat::ognFresh(position, 0));
  for (const char* flags : {"86", "46", "C6"}) {
    std::string hidden = packet;
    hidden.replace(hidden.find(" id")+3, 2, flags);
    assert(flat::parseOgnPosition(hidden.c_str(), now, position) == flat::OgnParseResult::Hidden);
  }
  std::string mismatch = packet;
  mismatch.replace(mismatch.find("id06")+4, 6, "ABC124");
  assert(flat::parseOgnPosition(mismatch.c_str(), now, position) == flat::OgnParseResult::Invalid);
  assert(flat::parseOgnPosition(packet.c_str(), midnight+43380, position) == flat::OgnParseResult::Invalid);
  assert(flat::parseOgnPosition((packet+" 31dly").c_str(), now, position) == flat::OgnParseResult::Invalid);
  std::string delayed = packet;
  delayed.replace(delayed.find("qAS"), 3, "OGNDELAY*");
  assert(flat::parseOgnPosition(delayed.c_str(), now, position) == flat::OgnParseResult::Invalid);
  for (const char* stamp : {"120101", "126000", "240000", "11x000"}) {
    std::string invalid = packet;
    invalid.replace(invalid.find(":/")+2, 6, stamp);
    assert(flat::parseOgnPosition(invalid.c_str(), now, position) == flat::OgnParseResult::Invalid);
  }
  std::string rollover = packet;
  rollover.replace(rollover.find(":/")+2, 6, "235930");
  assert(flat::parseOgnPosition(rollover.c_str(), midnight+86420, position) == flat::OgnParseResult::Position);
  assert(position.timestamp == midnight+86370);
  std::string negative = packet;
  negative.replace(negative.find("A=")+2, 6, "-00100");
  assert(flat::parseOgnPosition(negative.c_str(), now, position) == flat::OgnParseResult::Position);
  assert(position.altitude < 0);
  std::string malformed = packet;
  malformed.replace(malformed.find("A=")+2, 6, "00x000");
  assert(flat::parseOgnPosition(malformed.c_str(), now, position) == flat::OgnParseResult::Invalid);
  std::string oversized = packet+std::string(512, ' ');
  assert(flat::parseOgnPosition(oversized.c_str(), now, position) == flat::OgnParseResult::Invalid);
  const char* ground =
      "FNTABC123>OGNFNT,qAS,SYNTHETIC:/120000h4912.34N\\00845.67En !W12! id3EABC123 FNT79";
  assert(flat::parseOgnPosition(ground, now, position) == flat::OgnParseResult::Position);
  assert(position.state == flat::OgnFlightState::Ground && !position.hasAltitude);

  flat::Snapshot snapshot;
  snapshot.config.widgets.forecast = false;
  snapshot.config.widgets.hiddenPages = flat::HIDE_CLOUDS;  // its own switch since flat.37
  snapshot.now = now;
  snapshot.config.ogn[0].enabled = true;
  strcpy(snapshot.config.ogn[0].callsign, "FLRABC123");
  strcpy(snapshot.config.favorites[0].match, "FLARM:ABC123");
  assert(flat::parseOgnPosition(packet.c_str(), now, snapshot.ogn[0]) == flat::OgnParseResult::Position);
  flat::collectOgnFavorites(snapshot);
  assert(snapshot.ognCount == 1 && snapshot.ognOrder[0] == 0);
  // The rotation starts with the reception group image; the OGN page follows.
  assert(flat::widgetPage(snapshot.config.widgets, 0, 30000, snapshot.ognCount).kind == flat::DisplayPageKind::Ogn);
  snapshot.config.ogn[1] = snapshot.config.ogn[0];
  snapshot.ogn[1] = snapshot.ogn[0];
  flat::collectOgnFavorites(snapshot);
  assert(snapshot.ognCount == 1);
  snapshot.targetCount = 1;
  strcpy(snapshot.targets[0].id, "ABC123");
  strcpy(snapshot.targets[0].sourceIds[1], "ABC123");
  snapshot.targets[0].protocol = 1;
  snapshot.config.protocols = 0;
  flat::collectOgnFavorites(snapshot);
  flat::mergeDisplayTargets(snapshot);
  flat::filterDisplayTargets(snapshot);
  assert(snapshot.ognCount == 0 && snapshot.targetCount == 0);
  snapshot.now = midnight+43380;
  flat::collectOgnFavorites(snapshot);
  assert(snapshot.ognCount == 0);
  // No fresh position: no OGN page, the reception group image remains alone.
  assert(flat::widgetPage(snapshot.config.widgets, 0, 30000, snapshot.ognCount).kind ==
         flat::DisplayPageKind::ReceptionIntro);
  assert(flat::widgetPage(snapshot.config.widgets, 0, 0, snapshot.ognCount).pages == 1);

  snapshot.ognCount = 6;
  snapshot.targetCount = 1;
  snapshot.config.widgets.intervalSeconds = 10;
  snapshot.config.widgets.radarSlot = 1;
  snapshot.config.widgets.slots[0].station = 1;
  assert(flat::radarAuxIsOgn(snapshot) && flat::radarAuxPage(snapshot) == 0);
  snapshot.elapsedMs = 10000;
  assert(flat::radarAuxIsOgn(snapshot) && flat::radarAuxPage(snapshot) == 1);
  snapshot.elapsedMs = 20000;
  assert(!flat::radarAuxIsOgn(snapshot) && flat::radarAuxPage(snapshot) == 2);
  snapshot.elapsedMs = 30000;
  assert(flat::radarAuxIsOgn(snapshot) && flat::radarAuxPage(snapshot) == 0);
}
