#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace flat {

constexpr size_t NTFY_TEXT_BYTES = 1000;
constexpr uint64_t NTFY_ALTERNATE_MS = 15000;
// Size of one answer message, counted as ntfyWireBytes(). ntfy accepts 4096
// bytes per message, but its push path is much narrower: a topic message is
// handed to Firebase as JSON that holds the text twice (Android data and the
// iOS copy) and must fit 4000 bytes in all; a longer text is cut there by
// bytes, also inside a UTF-8 character (ntfy firebase/message.go,
// TruncateMessage). Twice 1100, the first 100 bytes a third time (iOS alert
// text), title, topic and the fixed fields stay below that even for a text
// of the dearest characters; tests/test_ntfy_wire.py recomputes it.
constexpr size_t NTFY_MESSAGE_BYTES = 1100;
enum class NoticeCommand {
  Message, Stop, Help, Invalid,
  SitesToday, SitesTomorrow,       // "Fluggelände heute" / "Fluggelände morgen"
  FavoritesInform, FavoritesStop,  // "Informiere Favoriten" / "Favoriten stopp"
};

struct ParsedNotice {
  NoticeCommand command = NoticeCommand::Invalid;
  uint64_t durationMs = 0;
  bool alternate = false;
  std::string text;
  std::string error;
};

struct Notice {
  char text[NTFY_TEXT_BYTES+1] = {};
  uint64_t startedMs = 0, durationMs = 0;
  uint32_t revision = 0;
  bool alternate = false, visible = false;
};

ParsedNotice parseNotice(const std::string& input);
bool noticeVisible(const Notice& notice, uint64_t nowMs);
std::vector<std::string> noticeLines(const char* text, size_t columns);
bool validNtfyServer(const char* server);
bool validNtfyTopic(const char* topic);
const char* ntfyHelp();
// Bytes a text takes in the JSON that the ntfy server builds for its push
// services (Go encoding/json): line breaks and quotes two, "<", ">", "&" and
// control characters six, everything else its UTF-8 bytes.
size_t ntfyWireBytes(const std::string& text);
// Packs text blocks into as few messages as possible, each at most `limit`
// ntfyWireBytes, without cutting a block or a UTF-8 character; several
// messages are numbered "Teil n/m". Every byte of every block is in the
// result: there is no upper number of parts. A block longer than one message
// continues at a line break.
std::vector<std::string> ntfyParts(const std::vector<std::string>& blocks,
                                   size_t limit = NTFY_MESSAGE_BYTES);
// One message per block, never two blocks in one; several messages are
// numbered "Mitteilung n/m". A block longer than one message is continued at
// a line break (inside a line only when one line alone is too long) and each
// of its pieces says "Teil k/m" and, from the second on, repeats the block's
// first line. Nothing of a block is left out; only line breaks at its very
// start and end are dropped, as the server trims every message.
std::vector<std::string> ntfyMessages(const std::vector<std::string>& blocks,
                                      size_t limit = NTFY_MESSAGE_BYTES);
// A plain text answer (help, confirmations) as ntfyParts of its paragraphs.
std::vector<std::string> ntfyTextParts(const std::string& text,
                                       size_t limit = NTFY_MESSAGE_BYTES);

}
