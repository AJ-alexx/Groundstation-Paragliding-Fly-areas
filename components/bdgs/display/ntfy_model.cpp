#include "ntfy_model.h"

#include <ctype.h>
#include <limits>
#include <stdio.h>
#include <string.h>

namespace flat {
namespace {
std::string trim(const std::string& text) {
  const size_t first = text.find_first_not_of(" \t\r\n");
  return first == std::string::npos ? "" :
      text.substr(first, text.find_last_not_of(" \t\r\n")-first+1);
}
std::string lower(std::string text) {
  for (char& c : text) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  return text;
}
// Command words: lower case including the capital umlaut, "ae" spelling
// accepted, any run of blanks is one blank.
std::string commandWords(const std::string& text) {
  std::string words;
  for (size_t i = 0; i < text.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (c == 0xC3 && i+1 < text.size() &&
        (static_cast<unsigned char>(text[i+1]) == 0x84 ||
         static_cast<unsigned char>(text[i+1]) == 0xA4)) {
      words += "ae";
      ++i;
    } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      if (!words.empty() && words[words.size()-1] != ' ') words += ' ';
    } else words += static_cast<char>(tolower(c));
  }
  return trim(words);
}
size_t charBytes(const std::string& text, size_t at) {
  size_t next = at+1;
  while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
  return next-at;
}

size_t charCost(const std::string& text, size_t at, size_t bytes) {
  const unsigned char c = static_cast<unsigned char>(text[at]);
  if (c == '\n' || c == '\r' || c == '\t' || c == '"' || c == '\\') return 2;
  if (c < 0x20 || c == '<' || c == '>' || c == '&') return 6;
  return bytes;
}

// Takes the longest beginning of `block` that costs at most `room`: whole
// lines when at least one fits, else whole characters. The line break at a
// cut is dropped (`brokeAtLine`); a cut inside a line drops nothing.
std::string takePiece(std::string& block, size_t room, bool* brokeAtLine = nullptr) {
  size_t cost = 0, at = 0, line = 0;
  while (at < block.size()) {
    const size_t bytes = charBytes(block, at);
    const size_t next = charCost(block, at, bytes);
    if (cost+next > room) break;
    if (block[at] == '\n') line = at;
    cost += next;
    at += bytes;
  }
  bool atLine = false;
  if (at < block.size()) {
    if (block[at] == '\n') atLine = true;
    else if (line) { at = line; atLine = true; }
    else if (!at) at = charBytes(block, 0);  // one character dearer than a message: never loop
  }
  const std::string piece = block.substr(0, at);
  block.erase(0, at + (atLine ? 1 : 0));
  if (brokeAtLine) *brokeAtLine = atLine;
  return piece;
}

std::string shortLine(const std::string& block, size_t room) {
  std::string line = block.substr(0, block.find('\n'));
  if (ntfyWireBytes(line) <= room) return line;
  std::string rest = line;
  return takePiece(rest, room-3) + "\xE2\x80\xA6";
}
}

ParsedNotice parseNotice(const std::string& input) {
  ParsedNotice result;
  const std::string text = trim(input);
  const std::string command = lower(text);
  if (command == "stopp") { result.command = NoticeCommand::Stop; return result; }
  if (command == "hilfe") { result.command = NoticeCommand::Help; return result; }
  const std::string words = commandWords(text);
  if (words == "fluggelaende heute") { result.command = NoticeCommand::SitesToday; return result; }
  if (words == "fluggelaende morgen") { result.command = NoticeCommand::SitesTomorrow; return result; }
  if (words == "informiere favoriten") { result.command = NoticeCommand::FavoritesInform; return result; }
  // Ends the favourite watch only; the shown message is "Stopp" alone.
  if (words == "favoriten stopp" || words == "favoriten stop") {
    result.command = NoticeCommand::FavoritesStop;
    return result;
  }
  result.error = "Ungueltiger Befehl. Sende Hilfe fuer Beispiele.";
  const size_t first = text.find('.'), second = text.find('.', first == std::string::npos ? 0 : first+1);
  if (first == std::string::npos || second == std::string::npos) return result;
  const std::string hours = trim(text.substr(0, first));
  const std::string mode = lower(trim(text.substr(first+1, second-first-1)));
  if (mode != "wechsel" && mode != "dauer") return result;
  uint64_t whole = 0, fraction = 0, divisor = 1;
  bool decimal = false, digit = false;
  for (const char c : hours) {
    if (c == ',' && !decimal && digit) { decimal = true; digit = false; continue; }
    if (c < '0' || c > '9') return result;
    digit = true;
    uint64_t& value = decimal ? fraction : whole;
    if (value > (std::numeric_limits<uint64_t>::max()-(c-'0'))/10) return result;
    value = value*10+c-'0';
    if (decimal) {
      if (divisor >= 1000000) return result;
      divisor *= 10;
    }
  }
  if (!digit || whole > std::numeric_limits<uint64_t>::max()/3600000) return result;
  const uint64_t extra = fraction*3600000/divisor;
  if (whole*3600000 > std::numeric_limits<uint64_t>::max()-extra) return result;
  result.durationMs = whole*3600000+extra;
  if (result.durationMs < 1000) return result;
  result.text = trim(text.substr(second+1));
  if (result.text.empty() || result.text.size() > NTFY_TEXT_BYTES) {
    result.error = "Text fehlt oder ist zu lang (maximal 1000 UTF-8-Bytes).";
    return result;
  }
  for (const unsigned char c : result.text) {
    if (c < 32 && c != '\n' && c != '\r' && c != '\t') {
      result.error = "Text enthaelt nicht darstellbare Steuerzeichen.";
      return result;
    }
  }
  if (noticeLines(result.text.c_str(), 120).size() > 32) {
    result.error = "Text enthaelt zu viele Zeilen. Bitte kuerzen.";
    return result;
  }
  result.command = NoticeCommand::Message;
  result.alternate = mode == "wechsel";
  result.error.clear();
  return result;
}

bool noticeVisible(const Notice& notice, uint64_t nowMs) {
  if (!notice.durationMs || nowMs < notice.startedMs ||
      nowMs-notice.startedMs >= notice.durationMs) return false;
  return !notice.alternate || ((nowMs-notice.startedMs)/NTFY_ALTERNATE_MS)%2 == 0;
}

std::vector<std::string> noticeLines(const char* text, size_t columns) {
  std::vector<std::string> lines;
  if (!columns) return lines;
  std::string line, word;
  const auto flushWord = [&]() {
    if (word.empty()) return;
    if (!line.empty() && line.size()+1+word.size() > columns) {
      lines.push_back(line); line.clear();
    }
    while (word.size() > columns) {
      if (!line.empty()) { lines.push_back(line); line.clear(); }
      lines.push_back(word.substr(0, columns)); word.erase(0, columns);
    }
    if (!word.empty()) {
      if (!line.empty()) line += ' ';
      line += word;
    }
    word.clear();
  };
  for (const char* p = text; *p; ++p) {
    if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
      flushWord();
      if (*p == '\n') { lines.push_back(line); line.clear(); }
    } else word += *p;
  }
  flushWord();
  if (!line.empty()) lines.push_back(line);
  return lines;
}

bool validNtfyServer(const char* server) {
  const size_t size = strlen(server);
  if (size < 9 || size > 192 || strncmp(server, "https://", 8) ||
      server[size-1] == '/' || !isalnum(static_cast<unsigned char>(server[8]))) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(server+8); *p; ++p)
    if (!isalnum(*p) && !strchr(".-_:/" , *p)) return false;
  return !strstr(server+8, "//") && !strstr(server+8, "..");
}

bool validNtfyTopic(const char* topic) {
  const size_t size = strlen(topic);
  if (!size || size > 64) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(topic); *p; ++p)
    if (!isalnum(*p) && *p != '-' && *p != '_') return false;
  return true;
}

const char* ntfyHelp() {
  return "Befehle der Bodenstation (Gro\xC3\x9F-/Kleinschreibung egal):\n\n"
      "TEXT AUF DEM DISPLAY\n"
      "2.wechsel.Alles Gute Zum Geburtstag\n"
      "Zeigt den Text 2 Stunden lang, jeweils 15 Sekunden im Wechsel mit der normalen Ansicht.\n"
      "1,5.dauer.Dein Text\n"
      "Zeigt nur diesen Text f\xC3\xBCr 1,5 Stunden.\n"
      "Stopp\n"
      "Beendet die Nachricht auf dem Display und zeigt die normale Ansicht. "
      "Die Favoriten-Beobachtung l\xC3\xA4uft weiter.\n"
      "Dezimalstunden mit Komma schreiben. Neue Textbefehle ersetzen die vorherige Nachricht. "
      "Maximal 1000 UTF-8-Bytes Text. Ein Neustart beendet die Nachricht.\n\n"
      "FLUGGEL\xC3\x84NDE\n"
      "Fluggel\xC3\xA4nde heute\n"
      "Fluggel\xC3\xA4nde morgen\n"
      "Nennt die ausgew\xC3\xA4hlten Gel\xC3\xA4nde mit passenden Stunden (09 bis 20 Uhr) aus der "
      "Ortsprognose des jeweiligen Gel\xC3\xA4ndes: Wetter, Windrichtung, Wind in Startplatzh\xC3\xB6he "
      "und Bodenb\xC3\xB6" "e. Passend hei\xC3\x9Ft: Wind, B\xC3\xB6" "en und Startrichtung liegen in den "
      "eingestellten Grenzen, mit \"Regen ber\xC3\xBC" "cksichtigen\" zus\xC3\xA4tzlich ohne gemeldeten "
      "Regen oder Schnee. St\xC3\xBCndliche Modellwerte, keine Flugfreigabe.\n\n"
      "FAVORITEN\n"
      "Informiere Favoriten\n"
      "Nennt die jetzt per Funk oder OGN empfangenen Favoriten mit Zustand, H\xC3\xB6he, Position, "
      "Kartenlink, Quelle und Stand und schaltet die Beobachtung ein: danach kommt eine Nachricht, "
      "wenn ein Favorit auftaucht oder sein Zustand wechselt. Wer nach weniger als 30 Minuten "
      "mit gleichem Zustand wieder auftaucht, wird nicht erneut gemeldet. "
      "Achtung: Wer dieses ntfy-Thema lesen kann, sieht die Standorte; die Station pr\xC3\xBC" "ft "
      "nicht, wer das ist.\n"
      "Favoriten stopp\n"
      "Schaltet nur die laufende Favoriten-Beobachtung aus. Ein Neustart oder das Speichern "
      "der ntfy-Einstellungen aktiviert sie wieder, wenn \"Favoriten \xC3\xBC" "ber ntfy informieren\" "
      "in den Einstellungen eingeschaltet ist.\n\n"
      "Hilfe\n"
      "Diese Anleitung.";
}

size_t ntfyWireBytes(const std::string& text) {
  size_t cost = 0;
  for (size_t at = 0; at < text.size();) {
    const size_t bytes = charBytes(text, at);
    cost += charCost(text, at, bytes);
    at += bytes;
  }
  return cost;
}

std::vector<std::string> ntfyParts(const std::vector<std::string>& blocks, size_t limit) {
  std::vector<std::string> parts;
  if (limit < 64) return parts;
  const size_t room = limit-32;  // the "Teil n/m" line
  size_t used = 0;               // cost of parts.back()
  for (size_t i = 0; i < blocks.size(); ++i) {
    std::string block = blocks[i];
    while (!block.empty()) {
      const size_t cost = ntfyWireBytes(block);
      if (!parts.empty() && used+4+cost <= room) {
        parts.back() += "\n\n"+block;
        used += 4+cost;
        break;
      }
      if (cost <= room) { parts.push_back(block); used = cost; break; }
      // A single block longer than one message continues in the next one.
      parts.push_back(takePiece(block, room));
      used = room;  // nothing is added to a cut block
    }
  }
  if (parts.size() > 1) {
    for (size_t i = 0; i < parts.size(); ++i) {
      char head[32];
      snprintf(head, sizeof(head), "Teil %u/%u\n", static_cast<unsigned>(i+1),
               static_cast<unsigned>(parts.size()));
      parts[i] = head+parts[i];
    }
  }
  return parts;
}

std::vector<std::string> ntfyMessages(const std::vector<std::string>& blocks, size_t limit) {
  std::vector<std::string> messages;
  if (limit < 256) return messages;
  const size_t room = limit-40;  // the "Mitteilung n/m" line, whatever the numbers
  const size_t label = 150;      // the line that says which block a piece belongs to
  for (const std::string& given : blocks) {
    // Line breaks around a block are no content; the server trims them anyway.
    const size_t first = given.find_first_not_of('\n');
    if (first == std::string::npos) continue;
    const std::string whole = given.substr(first, given.find_last_not_of('\n')-first+1);
    if (ntfyWireBytes(whole) <= room) { messages.push_back(whole); continue; }
    std::vector<std::string> pieces;
    std::string block = whole;
    while (!block.empty()) pieces.push_back(takePiece(block, room-label));
    const std::string name = shortLine(whole, label-48);
    for (size_t k = 0; k < pieces.size(); ++k) {
      char head[48];
      snprintf(head, sizeof(head), "Teil %u/%u", static_cast<unsigned>(k+1),
               static_cast<unsigned>(pieces.size()));
      messages.push_back(k ? std::string(head) + " von: " + name + "\n" + pieces[k]
                           : std::string(head) + " dieses Abschnitts\n" + pieces[k]);
    }
  }
  if (messages.size() > 1) {
    for (size_t i = 0; i < messages.size(); ++i) {
      char head[48];
      snprintf(head, sizeof(head), "Mitteilung %u/%u\n", static_cast<unsigned>(i+1),
               static_cast<unsigned>(messages.size()));
      messages[i] = head+messages[i];
    }
  }
  return messages;
}

std::vector<std::string> ntfyTextParts(const std::string& text, size_t limit) {
  std::vector<std::string> blocks;
  for (size_t from = 0; from <= text.size();) {
    size_t to = text.find("\n\n", from);
    if (to == std::string::npos) to = text.size();
    if (to > from) blocks.push_back(text.substr(from, to-from));
    from = to+2;
  }
  return ntfyParts(blocks, limit);
}

}
