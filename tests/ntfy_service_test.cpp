// Host test for the ntfy service: publishing with backpressure and the
// complete command flows, against a simulated server. The station sends to
// the configured topic as it is, with or without a token; only the server's
// answer decides whether a message is accepted.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <map>

#include "ntfy_service.h"

using namespace flat;

namespace {
const int64_t EPOCH = 1700031600;

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

HttpReply reply(int status, const char* body = "") {
  HttpReply value;
  value.transport = status > 0;
  value.status = status;
  value.body = body;
  return value;
}
const HttpReply NONE = reply(0);

// A scripted ntfy server. Records every request.
struct Server : NtfyIo {
  struct Request { std::string method, url, token, body; };
  std::vector<Request> requests;
  std::vector<HttpReply> postScript;  // answers of the next posts; afterwards 200
  uint64_t clock = 100000;
  uint64_t waited = 0;
  bool alive = true;
  int cancelAfterPosts = -1;

  HttpReply post(const std::string& url, const std::string& token, const std::string& json) override {
    requests.push_back({"POST", url, token, json});
    if (cancelAfterPosts >= 0 && posts() > cancelAfterPosts) alive = false;
    if (postScript.empty()) return reply(200, "{}");
    const HttpReply next = postScript.front();
    postScript.erase(postScript.begin());
    return next;
  }
  uint64_t nowMs() override { return clock; }
  int64_t epoch() override { return EPOCH + int64_t(clock/1000); }
  void wait(uint32_t ms) override { clock += ms; waited += ms; }
  bool active() override { return alive; }

  int posts() const {
    int count = 0;
    for (const Request& request : requests) count += request.method == "POST";
    return count;
  }
  std::string posted() const {
    std::string all;
    for (const Request& request : requests) if (request.method == "POST") all += request.body + "\n";
    return all;
  }
};

const NtfyTarget TARGET = {"https://ntfy.example", "mein-thema", "tk_secret"};

struct Station : NtfyData {
  std::vector<std::string> today, tomorrow;
  bool available = true;
  FavoriteSightings seen;
  std::string lastStatus;
  bool sitesBlocks(int day, std::vector<std::string>& blocks) override {
    blocks = day ? tomorrow : today;
    return available;
  }
  void sightings(FavoriteSightings& output) override { output = seen; }
  void status(const char* text) override { lastStatus = text; }
  void show(uint64_t nowMs, bool visible, uint8_t state = FAVORITE_STATE_FLYING) {
    seen = FavoriteSightings();
    seen.capturedMs = nowMs;
    seen.capturedAt = EPOCH;
    FavoriteSighting& slot = seen.slots[0];
    slot.configured = true;
    slot.identity = 1;
    snprintf(slot.name, sizeof(slot.name), "Anna");
    slot.visible = visible;
    slot.state = state;
    slot.lat = 47.12345;
    slot.lon = 11.54321;
  }
};

std::vector<NtfyCommand> command(NoticeCommand kind, int64_t sent = EPOCH + 100) {
  NtfyCommand value;
  value.command = kind;
  value.sent = sent;
  return {value};
}

void testPublish() {
  // Body: valid JSON with escaped text, UTF-8 unchanged, tagged as own answer.
  const std::string body = ntfyPublishBody("thema", "Bodenstation: Fluggel\xC3\xA4nde heute",
                                           "Zeile \"1\"\nB\xC3\xB6" "en \\ \t \x01 \xE2\x9B\x85");
  assert(body == "{\"topic\":\"thema\",\"title\":\"Bodenstation: Fluggel\xC3\xA4nde heute\","
                 "\"message\":\"Zeile \\\"1\\\"\\nB\xC3\xB6" "en \\\\ \\t \\u0001 \xE2\x9B\x85\","
                 "\"tags\":[\"breezegs-reply\"]}");

  Server server;
  int http = 0;
  assert(ntfyPublish(server, TARGET, "T", "Hallo", &http) == NtfySend::Sent && http == 200);
  assert(server.posts() == 1 && server.requests[0].url == "https://ntfy.example/" &&
         server.requests[0].token == "tk_secret" && server.waited == 0);

  // Rate limit: waits and repeats until the server accepts.
  Server limited;
  limited.postScript = {reply(429), reply(429), reply(429)};
  assert(ntfyPublish(limited, TARGET, "T", "Hallo") == NtfySend::Sent);
  assert(limited.posts() == 4 && limited.waited == 3*NTFY_RATE_LIMIT_WAIT_MS);
  // ... but not forever.
  Server stuck;
  stuck.postScript.assign(50, reply(429));
  assert(ntfyPublish(stuck, TARGET, "T", "Hallo", &http) == NtfySend::Failed && http == 429);
  assert(stuck.posts() == NTFY_RATE_LIMIT_RETRIES+1);
  // Network and server errors: three repeats with growing pauses.
  Server flaky;
  flaky.postScript = {NONE, reply(503), reply(500)};
  assert(ntfyPublish(flaky, TARGET, "T", "Hallo") == NtfySend::Sent);
  assert(flaky.posts() == 4 && flaky.waited == 3000+10000+30000);
  Server down;
  down.postScript.assign(50, NONE);
  assert(ntfyPublish(down, TARGET, "T", "Hallo", &http) == NtfySend::Failed && http == 0);
  assert(down.posts() == 4);
  // A refusal is final at once.
  for (int status : {301, 400, 401, 403, 404, 413}) {
    Server refusing;
    refusing.postScript.assign(5, reply(status));
    assert(ntfyPublish(refusing, TARGET, "T", "Hallo") == NtfySend::Failed);
    assert(refusing.posts() == 1 && refusing.waited == 0);
  }
  // Settings changed while waiting: stop.
  Server changed;
  changed.postScript.assign(5, reply(429));
  changed.cancelAfterPosts = 1;
  assert(ntfyPublish(changed, TARGET, "T", "Hallo") == NtfySend::Cancelled && changed.posts() == 2);
}

std::string message(const Server::Request& request) {
  // Undo the JSON string escapes that matter here.
  const size_t from = request.body.find("\"message\":\"") + 11;
  const size_t to = request.body.rfind("\",\"tags\"");
  std::string text;
  for (size_t i = from; i < to; ++i) {
    if (request.body[i] == '\\' && request.body[i+1] == 'n') { text += '\n'; ++i; }
    else if (request.body[i] == '\\') { text += request.body[++i]; }
    else text += request.body[i];
  }
  return text;
}

// A long answer arrives complete, in order, numbered - however long it is.
void testCompleteLongAnswer() {
  std::vector<std::string> blocks;
  blocks.push_back("Kopf");
  for (int site = 0; site < 144; ++site) {
    char name[32];
    snprintf(name, sizeof(name), "Gel\xC3\xA4nde %03d", site);
    std::string block = name;
    for (int hour = 9; hour < 20; ++hour) {
      char line[96];
      snprintf(line, sizeof(line), "\n%02d\xE2\x80\x93%02d Uhr \xE2\x9B\x85 Wolkig \xC2\xB7 SSW Wind 15 \xC2\xB7 B\xC3\xB6" "en 23 km/h #%03d",
               hour, hour+1, site);
      block += line;
    }
    blocks.push_back(block);
  }
  blocks.push_back("Hinweise:\nEnde");
  Server server;
  server.postScript = {reply(200), reply(429), reply(200), NONE};  // some trouble on the way
  assert(ntfySendBlocks(server, TARGET, "Bodenstation: Fluggel\xC3\xA4nde heute", blocks) == NtfySend::Sent);
  std::string all;
  int part = 0, total = 0;
  std::string previous;
  for (const Server::Request& request : server.requests) {
    assert(request.method == "POST" && request.body.size() < 4096);
    const std::string text = message(request);
    assert(text.size() <= NTFY_MESSAGE_BYTES);
    if (text == previous) continue;  // a repeated attempt
    previous = text;
    int number = 0, of = 0;
    assert(sscanf(text.c_str(), "Teil %d/%d\n", &number, &of) == 2);
    assert(number == ++part);
    if (!total) total = of;
    assert(of == total);
    all += text.substr(text.find('\n')+1) + "\n\n";
  }
  assert(part == total && total > 20);
  // Every line of every site, each exactly once and in order.
  size_t at = 0;
  for (int site = 0; site < 144; ++site) {
    for (int hour = 9; hour < 20; ++hour) {
      char line[96];
      snprintf(line, sizeof(line), "%02d\xE2\x80\x93%02d Uhr \xE2\x9B\x85 Wolkig \xC2\xB7 SSW Wind 15 \xC2\xB7 B\xC3\xB6" "en 23 km/h #%03d",
               hour, hour+1, site);
      const size_t found = all.find(line, at);
      assert(found != std::string::npos);
      assert(all.find(line, found+1) == std::string::npos);
      at = found;
    }
  }
  assert(all.find("Kopf") == 0 && has(all, "Hinweise:\nEnde") && !has(all, "Nicht gesendet"));
  // Parts are paced.
  assert(server.waited >= uint64_t(total-1)*NTFY_PART_PAUSE_MS);

  // The server stops accepting in the middle: no gap, a closing notice, failure reported.
  Server failing;
  failing.postScript = {reply(200), reply(200), reply(403)};
  assert(ntfySendBlocks(failing, TARGET, "T", blocks) == NtfySend::Failed);
  assert(failing.posts() == 4);
  assert(has(message(failing.requests[3]), "Antwort abgebrochen: Nachricht 3 von"));
  assert(has(message(failing.requests[3]), "(HTTP 403)") && has(message(failing.requests[3]), "ab 3 fehlen"));
  // A short answer has no numbering.
  Server small;
  assert(ntfySendBlocks(small, TARGET, "T", {"Eins", "Zwei"}) == NtfySend::Sent);
  assert(small.posts() == 1 && message(small.requests[0]) == "Eins\n\nZwei");
}

bool leaksPosition(const Server& server) {
  const std::string all = server.posted();
  return has(all, "47.12345") || has(all, "11.54321") || has(all, "openstreetmap") || has(all, "Anna");
}

void testFlows() {
  // Launch-site report: one POST per answer, nothing else is asked.
  {
    Server server;
    Station station;
    station.today = {"Fluggel\xC3\xA4nde heute, 15.11.2023", "Alpha\n09\xE2\x80\x93" "10 Uhr"};
    station.tomorrow = {"Fluggel\xC3\xA4nde morgen, 16.11.2023"};
    NtfyResponder responder;
    std::vector<NtfyCommand> commands = command(NoticeCommand::SitesToday);
    commands.push_back(commands[0]);  // sent twice: answered once
    commands.push_back(command(NoticeCommand::SitesTomorrow)[0]);
    responder.run(server, station, TARGET, commands);
    // Today: heading and site are two messages, never one. Tomorrow: one.
    assert(server.requests.size() == 3);
    assert(has(server.requests[0].body, "\"title\":\"Bodenstation: Fluggel\xC3\xA4nde heute\""));
    assert(message(server.requests[0]) == "Mitteilung 1/2\nFluggel\xC3\xA4nde heute, 15.11.2023");
    assert(message(server.requests[1]) == "Mitteilung 2/2\nAlpha\n09\xE2\x80\x93" "10 Uhr");
    assert(has(server.requests[1].body, "\"title\":\"Bodenstation: Fluggel\xC3\xA4nde heute\""));
    assert(message(server.requests[2]) == "Fluggel\xC3\xA4nde morgen, 16.11.2023");
    assert(server.waited == NTFY_PART_PAUSE_MS);
    assert(has(server.requests[0].body, "\"tags\":[\"breezegs-reply\"]"));
    // Twenty sites and two notes: 23 messages in order, each site alone,
    // paced; nothing else is asked of the server.
    {
      Server many;
      Station sites;
      sites.today.push_back("Kopf");
      for (int i = 0; i < 20; ++i) {
        char text[96];
        snprintf(text, sizeof(text), "Gel\xC3\xA4nde %02d\n09\xE2\x80\x93" "10 Uhr \xE2\x9B\x85", i);
        sites.today.push_back(text);
      }
      sites.today.push_back("Hinweis: A");
      sites.today.push_back("Hinweis: B");
      NtfyResponder fresh;
      fresh.run(many, sites, TARGET, command(NoticeCommand::SitesToday));
      assert(many.posts() == 23 && many.waited == 22*NTFY_PART_PAUSE_MS);
      for (int i = 0; i < 23; ++i) {
        char head[32];
        snprintf(head, sizeof(head), "Mitteilung %d/23\n", i+1);
        assert(message(many.requests[i]) == head + sites.today[i]);
      }
      assert(sites.lastStatus.empty());
      // The server's message limit in the middle: waited for, then continued;
      // the answer is complete and nothing is reported as failed.
      Server limited;
      limited.postScript = {reply(200), reply(200), reply(429), reply(429), reply(200), NONE, reply(503)};
      fresh.run(limited, sites, TARGET, command(NoticeCommand::SitesToday));
      std::string previous;
      int distinct = 0;
      for (const Server::Request& request : limited.requests) {
        if (request.body == previous) continue;
        previous = request.body;
        char head[32];
        snprintf(head, sizeof(head), "Mitteilung %d/23\n", distinct+1);
        assert(message(request) == head + sites.today[distinct]);
        ++distinct;
      }
      assert(distinct == 23 && limited.posts() == 27 && sites.lastStatus.empty());
      assert(limited.waited == 22*NTFY_PART_PAUSE_MS + 2*NTFY_RATE_LIMIT_WAIT_MS + 3000 + 10000);
      // The limit does not lift: the answer stops without a gap, the status
      // names HTTP 429 and nothing after the failed message is sent as if
      // it were complete.
      Server blocked;
      blocked.postScript.assign(5, reply(200));
      blocked.postScript.insert(blocked.postScript.end(), 40, reply(429));
      fresh.run(blocked, sites, TARGET, command(NoticeCommand::SitesToday));
      assert(sites.lastStatus ==
             "Fluggelaende-Antwort unvollstaendig: Nachrichtenlimit des ntfy-Servers (HTTP 429)");
      assert(has(blocked.posted(), "Mitteilung 5/23") && !has(blocked.posted(), "Mitteilung 7/23"));
      // Refused in the middle, the server still answers: a closing notice.
      Server refusing;
      refusing.postScript = {reply(200), reply(200), reply(413)};
      fresh.run(refusing, sites, TARGET, command(NoticeCommand::SitesToday));
      assert(refusing.posts() == 4 && sites.lastStatus == "Fluggelaende-Antwort unvollstaendig gesendet (HTTP 413)");
      assert(message(refusing.requests[3]) == "Antwort abgebrochen: Nachricht 3 von 23 konnte nicht gesendet "
             "werden (HTTP 413). Die Nachrichten ab 3 fehlen. Bitte den Befehl erneut senden.");
      // No answer at all.
      Server down;
      down.postScript.assign(1, reply(200));
      down.postScript.insert(down.postScript.end(), 40, NONE);
      fresh.run(down, sites, TARGET, command(NoticeCommand::SitesToday));
      assert(sites.lastStatus == "Fluggelaende-Antwort unvollstaendig: ntfy-Server nicht erreichbar");
    }
    // Not available: said so.
    Server busy;
    station.available = false;
    responder.run(busy, station, TARGET, command(NoticeCommand::SitesToday));
    assert(busy.posts() == 1 && has(message(busy.requests[0]), "gerade nicht verf\xC3\xBCgbar"));
    // Nothing to do: no request at all.
    Server idle;
    responder.run(idle, station, TARGET, {});
    assert(idle.requests.empty());
    // A command that arrives too late is not executed.
    Server late;
    responder.run(late, station, TARGET, command(NoticeCommand::SitesToday, EPOCH - 1000));
    assert(late.posts() == 1 && has(message(late.requests[0]), "\xC3\xA4lter als 15 Minuten"));
    Server lateFavorites;
    responder.run(lateFavorites, station, TARGET, command(NoticeCommand::FavoritesInform, EPOCH - 1000));
    assert(lateFavorites.posts() == 1 && !responder.watching() && !leaksPosition(lateFavorites));
  }

  // "Informiere Favoriten" with a token: state, then events, then stop.
  {
    Server server;
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    // Off until the command comes: favourites in view are not reported.
    assert(!responder.watching());
    responder.run(server, station, TARGET, {});
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.requests.empty() && !responder.watching());
    station.show(server.clock, true);
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    assert(server.requests.size() == 1 && responder.watching());
    assert(server.requests[0].token == "tk_secret");
    std::string text = message(server.requests[0]);
    assert(has(text, "ist 1 von 1") && has(text, "Anna: fliegend") && has(text, "Position 47.12345, 11.54321"));
    assert(has(text, "https://www.openstreetmap.org/?mlat=47.12345&mlon=11.54321"));
    assert(has(text, "Wer dieses ntfy-Thema lesen kann, sieht diese Standorte"));
    assert(has(server.requests[0].body, "\"title\":\"Bodenstation: Favoriten\""));
    // The link is text: the station itself asked the ntfy server only.
    for (const Server::Request& request : server.requests)
      assert(request.url.find("https://ntfy.example/") == 0);
    // Polls without news: no request at all.
    for (int i = 0; i < 20; ++i) {
      server.clock += 5000;
      station.show(server.clock, true);
      responder.run(server, station, TARGET, {});
    }
    assert(server.requests.size() == 1);
    // State change: one message, immediately.
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 2);
    text = message(server.requests.back());
    assert(has(text, "Zustand ge\xC3\xA4ndert (vorher: fliegend)") && has(text, "Anna: zu Fu\xC3\x9F"));
    // Gone for 29 minutes, back with the same state: silence.
    const uint64_t lastSeen = server.clock;
    server.clock += 29*60000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.requests.size() == 2);
    // Gone for 30 minutes: announced again.
    server.clock += 30*60000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 3 && has(message(server.requests.back()), "Favorit sichtbar\nAnna: zu Fu\xC3\x9F"));
    (void)lastSeen;
    // The message is lost on the way: produced again with the next poll.
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_FLYING);
    server.postScript.assign(4, NONE);
    responder.run(server, station, TARGET, {});
    assert(station.lastStatus == "Favoriten-Nachricht nicht gesendet, wird wiederholt");
    const int before = server.posts();
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_FLYING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == before+1 && has(message(server.requests.back()), "Anna: fliegend"));
    // "Favoriten stopp": confirmation, then silence whatever happens.
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesStop, server.epoch()));
    assert(has(message(server.requests.back()), "Favoriten-Beobachtung ausgeschaltet") && !responder.watching());
    const size_t quiet = server.requests.size();
    server.clock += 40*60000;
    station.show(server.clock, true, FAVORITE_STATE_GROUND);
    responder.run(server, station, TARGET, {});
    assert(server.requests.size() == quiet);
  }

  // The persisted setting enables favourite notifications without a command.
  {
    Server server;
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    responder.configure(true);
    responder.run(server, station, TARGET, {});
    assert(responder.watching() && server.posts() == 1);
    assert(has(message(server.requests[0]), "Anna: fliegend"));
    responder.configure(false);
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(!responder.watching() && server.posts() == 1);
  }

  // A public topic without a token (released by the user): the same answers
  // and watch messages, sent without an Authorization header. The station
  // asks the server nothing about who may read.
  {
    Server server;
    NtfyTarget open = TARGET;
    open.token.clear();
    Station station;
    station.today = {"Fluggel\xC3\xA4nde heute, 15.11.2023", "Alpha\n09\xE2\x80\x93" "10 Uhr"};
    station.show(server.clock, true);
    NtfyResponder responder;
    std::vector<NtfyCommand> commands = command(NoticeCommand::SitesToday);
    commands.push_back(command(NoticeCommand::FavoritesInform)[0]);
    responder.run(server, station, open, commands);
    assert(server.requests.size() == 3 && responder.watching());
    assert(has(message(server.requests[1]), "Alpha\n09"));
    assert(has(message(server.requests[2]), "Position 47.12345, 11.54321"));
    assert(has(message(server.requests[2]), "Wer dieses ntfy-Thema lesen kann, sieht diese Standorte"));
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, open, {});
    assert(server.requests.size() == 4 && has(message(server.requests[3]), "Zustand ge\xC3\xA4ndert"));
    for (const Server::Request& request : server.requests)
      assert(request.method == "POST" && request.token.empty() && request.url == "https://ntfy.example/");
    responder.run(server, station, open, command(NoticeCommand::FavoritesStop, server.epoch()));
    assert(!responder.watching() && server.requests.size() == 5);
    server.clock += 40*60000;
    station.show(server.clock, true, FAVORITE_STATE_GROUND);
    responder.run(server, station, open, {});
    assert(server.requests.size() == 5);
  }

  // The server refuses to accept the answer (no write permission): one
  // attempt, shown in the status, the watch does not start and nothing is
  // tried again without a new command.
  for (int status : {401, 403}) {
    Server server;
    server.postScript.assign(20, reply(status));
    NtfyTarget open = TARGET;
    open.token.clear();
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    responder.run(server, station, open, command(NoticeCommand::FavoritesInform));
    assert(server.posts() == 1 && !responder.watching());
    char expected[96];
    snprintf(expected, sizeof(expected), "Favoriten: ntfy-Server lehnt das Senden ab (HTTP %d)", status);
    assert(station.lastStatus == expected);
    for (int i = 0; i < 5; ++i) {
      server.clock += 5000;
      station.show(server.clock, true, FAVORITE_STATE_WALKING);
      responder.run(server, station, open, {});
    }
    assert(server.posts() == 1 && !responder.watching());
  }
  // Every other final refusal counts the same way.
  {
    Server server;
    server.postScript.assign(20, reply(404));
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    server.clock += 5000;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 1 && !responder.watching());
    assert(station.lastStatus == "Favoriten: ntfy-Server lehnt das Senden ab (HTTP 404)");
  }
  // The rate limit and server errors are no refusal: waited for, and the
  // answer is tried again with the next poll.
  for (int status : {429, 503}) {
    Server server;
    server.postScript.assign(50, reply(status));
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    const int first = server.posts();
    assert(first == (status == 429 ? NTFY_RATE_LIMIT_RETRIES+1 : 4) && server.waited > 0);
    assert(!responder.watching());
    assert(station.lastStatus == "Favoriten-Nachricht nicht gesendet, wird wiederholt");
    server.postScript.clear();
    server.clock += 5000;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == first+1 && responder.watching());
  }
  // The status of a later part is the one reported.
  {
    Server server;
    server.postScript = {reply(200), reply(403)};
    const std::vector<std::string> big(3, std::string(NTFY_MESSAGE_BYTES - 200, 'x'));
    int http = 0;
    assert(ntfySendBlocks(server, TARGET, "T", big, true, &http) == NtfySend::Failed);
    assert(http == 403 && server.posts() == 2);
  }
  // Refused while the watch runs: that message is lost and said so; the watch
  // stays on and the next occasion is tried once.
  {
    Server server;
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    server.postScript = {reply(403)};
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 2 && responder.watching());
    assert(station.lastStatus == "Favoriten: ntfy-Server lehnt das Senden ab (HTTP 403)");
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_WALKING);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 2);
    server.clock += 5000;
    station.show(server.clock, true, FAVORITE_STATE_GROUND);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == 3 && has(message(server.requests.back()), "vorher: zu Fu\xC3\x9F"));
  }
  // The server is not reachable for the answer: repeated with later polls,
  // but a command older than a quarter of an hour is dropped, not answered
  // by surprise, and the watch stays off.
  {
    Server server;
    server.postScript.assign(8, NONE);
    Station station;
    station.show(server.clock, true);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    assert(!responder.watching() && station.lastStatus == "Favoriten-Nachricht nicht gesendet, wird wiederholt");
    server.clock += 5000;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(!responder.watching());
    const int tried = server.posts();
    server.postScript.clear();
    server.clock += FAVORITE_INFORM_MAX_AGE_MS + 1000;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(server.posts() == tried && !responder.watching());
  }
  // Saving the ntfy settings ends the watch.
  {
    Server server;
    Station station;
    station.show(server.clock, false);
    NtfyResponder responder;
    responder.run(server, station, TARGET, command(NoticeCommand::FavoritesInform));
    responder.reset();
    server.clock += 5000;
    station.show(server.clock, true);
    responder.run(server, station, TARGET, {});
    assert(!responder.watching() && server.posts() == 1);
  }
}
}  // namespace

int main() {
  testPublish();
  testCompleteLongAnswer();
  testFlows();
  printf("ntfy service ok\n");
}
