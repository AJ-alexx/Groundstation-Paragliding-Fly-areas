import json
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"
TOPIC = "thema_0123456789_0123456789_0123456789_0123456789_0123456789_012"
TITLE = "Bodenstation: Fluggelände heute"

# Limits of the ntfy server, read from its source (github.com/binwiederhier/ntfy,
# main at 0e0540b, 2026-12-18). They are a model of that code, not a run of it.
NTFY_MESSAGE_LIMIT = 4096   # server/config.go DefaultMessageSizeLimit; longer becomes an attachment
NTFY_JSON_BODY_LIMIT = 8192  # server/server.go: JSON publish body, 2 x message limit
FCM_MESSAGE_LIMIT = 4000    # firebase/message.go messageLimit, see TruncateMessage
FCM_TRUNCATED_JSON = ',"truncated":"1"'
APNS_BODY_LIMIT = 100       # server/server_firebase.go fcmApnsBodyMessageLimit


def strict(pairs):
    keys = [key for key, _ in pairs]
    assert len(keys) == len(set(keys)), keys
    return dict(pairs)


def go_json(value):
    """Go's encoding/json for strings and string maps: keys sorted, UTF-8 kept,
    <, > and & as \\u00XX."""
    if isinstance(value, dict):
        return b"{" + b",".join(go_json(key) + b":" + go_json(value[key])
                                for key in sorted(value)) + b"}"
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        return json.dumps(value).encode()
    text = json.dumps(value, ensure_ascii=False)
    for plain in "<>&\u2028\u2029":
        text = text.replace(plain, "\\u%04x" % ord(plain))
    return text.encode("utf-8")


def fcm_message(message, title=TITLE, topic=TOPIC):
    """The Firebase message of a topic push as server_firebase.go
    toFirebaseMessage builds it: the data for Android and a copy of all of it
    for iOS. `message` is bytes, so that a cut inside a character can be shown.
    Fields whose length the server chooses are filled generously."""
    data = {
        "id": "x" * 12, "time": "1700031600", "event": "message", "topic": topic,
        "sequence_id": "x" * 12, "priority": "3", "tags": "breezegs-reply", "click": "",
        "icon": "", "title": title, "message": None, "content_type": "", "encoding": "",
    }
    text = message.decode("utf-8")
    body = message if len(message) < APNS_BODY_LIMIT else message[:APNS_BODY_LIMIT - 3] + b"..."
    aps = {"alert": {"title": title, "body": body.decode("utf-8", errors="replace")},
           "mutable-content": 1, "interruption-level": "time-sensitive",
           "relevance-score": 0.75, "sound": "default"}
    payload = dict(data, message=text, aps=aps)
    return {"topic": topic, "data": dict(data, message=text),
            "apns": {"headers": {"apns-collapse-id": "0" * 64, "apns-push-type": "alert",
                                 "apns-priority": "10"}, "payload": payload}}


def fcm_delivered(message):
    """What firebase/message.go TruncateMessage leaves of the text."""
    size = len(go_json(fcm_message(message)))
    if size <= FCM_MESSAGE_LIMIT:
        return message, size
    over = size - FCM_MESSAGE_LIMIT + len(FCM_TRUNCATED_JSON)
    return (message[:len(message) - over] if len(message) > over else message), size


class NtfyWireTest(unittest.TestCase):
    """The request bodies of "Fluggelände heute", read like the ntfy server
    reads them (strict UTF-8, strict JSON, its size limits) and passed
    through a model of its push path, where long texts are cut by bytes.

    From sitesReport() to the request body everything is the firmware's
    code. Not covered: the ESP HTTP client that sends these bytes, a real
    ntfy server and the ntfy apps."""

    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "wire"
            sources = ["ntfy_service.cpp", "favorite_watch.cpp", "ntfy_model.cpp",
                       "display_model.cpp", "forecast_model.cpp", "widget_model.cpp",
                       "ogn_model.cpp", "sites_model.cpp", "sites_report.cpp"]
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(DISPLAY),
                str(ROOT / "tests/ntfy_wire_dump.cpp"), *[str(DISPLAY / s) for s in sources],
                "-o", str(executable)], check=True)
            output = subprocess.run([str(executable)], check=True, capture_output=True,
                                    timeout=120).stdout.decode("ascii")
        cls.scenarios = []
        for line in output.splitlines():
            if line == "S":
                cls.scenarios.append({"B": [], "P": [], "E": [], "O": []})
                continue
            kind, _, payload = line.partition(" ")
            cls.scenarios[-1][kind].append(bytes.fromhex(payload))

    def received(self, scenario):
        """The message texts as a subscriber gets them, in order."""
        self.assertEqual(scenario["E"], [])
        texts = []
        for body in scenario["P"]:
            self.assertLessEqual(len(body), NTFY_JSON_BODY_LIMIT)
            document = json.loads(body.decode("utf-8", errors="strict"), object_pairs_hook=strict)
            self.assertEqual(set(document), {"topic", "title", "message", "tags"})
            self.assertEqual(document["topic"], TOPIC)
            self.assertEqual(document["title"], TITLE)
            self.assertEqual(document["tags"], ["breezegs-reply"])
            message = document["message"]
            raw = message.encode("utf-8")
            self.assertLessEqual(len(raw), NTFY_MESSAGE_LIMIT)
            self.assertNotIn("\ufffd", message)
            # ntfy trims the message; nothing of ours may depend on outer blanks.
            self.assertEqual(message, message.strip())
            # The push path delivers every byte.
            delivered, size = fcm_delivered(raw)
            self.assertEqual(delivered, raw)
            self.assertLessEqual(size, FCM_MESSAGE_LIMIT - 300)  # room for what the model may miss
            texts.append(message)
        return texts

    def test_the_earlier_packing_is_cut_inside_the_answer(self):
        # Fault of the image fb4d5fe: several sites share messages of up to
        # 3600 bytes. The server accepts them (no HTTP error shows anything),
        # but its push message holds the text twice and may be 4000 bytes: the
        # text is cut by bytes and the sites and notes after the cut are gone.
        cut_messages = cut_sites = 0
        for scenario in self.scenarios:
            for old in scenario["O"]:
                self.assertLessEqual(len(old), NTFY_MESSAGE_LIMIT)
                delivered, size = fcm_delivered(old)
                if len(delivered) == len(old):
                    continue
                self.assertGreater(size, FCM_MESSAGE_LIMIT)
                self.assertTrue(old.startswith(delivered))
                cut_messages += 1
                cut_sites += old.count(b"passende Stunden") - delivered.count(b"passende Stunden")
        self.assertGreaterEqual(cut_messages, 2)
        self.assertGreater(cut_sites, 0)
        # Two sites in one message: it ends inside a line, the rest is gone.
        # (Where exactly depends on the lengths of id, topic and title.)
        old = self.scenarios[4]["O"]
        self.assertEqual(len(old), 1)
        delivered, _ = fcm_delivered(old[0])
        self.assertIn(b"Br\xc3\xa4uhang", old[0])
        self.assertNotIn(b"Br\xc3\xa4uhang", delivered)
        self.assertLess(delivered.count(b" km/h"), old[0].count(b" km/h"))
        self.assertFalse(delivered.endswith(b"\n") or old[0][len(delivered):].startswith(b"\n"))
        # The cut counts bytes, not characters: many cut positions in the
        # site lines leave a broken UTF-8 character behind.
        sites = old[0][old[0].index(b"Alpha ("):]
        broken = 0
        for length in range(1, len(sites)):
            try:
                sites[:length].decode("utf-8")
            except UnicodeDecodeError:
                broken += 1
        self.assertGreater(broken, len(sites) // 10)

    def test_every_site_is_its_own_complete_message(self):
        for index, sites in ((0, 0), (1, 1), (2, 6), (3, 20), (4, 2)):
            scenario = self.scenarios[index]
            blocks = [block.decode("utf-8") for block in scenario["B"]]
            texts = self.received(scenario)
            self.assertEqual(len(blocks), 1 + sites)
            self.assertEqual(len(texts), len(blocks))
            for number, (text, block) in enumerate(zip(texts, blocks), 1):
                if len(blocks) == 1:
                    self.assertEqual(text, block)
                    continue
                head, _, rest = text.partition("\n")
                self.assertEqual(head, "Mitteilung %d/%d" % (number, len(blocks)))
                self.assertEqual(rest, block)
            self.assertIn("%d von 20 ausgewählten" % sites, texts[0])
            for text in texts[1:]:
                self.assertEqual(text.count(" km, Start "), 1)
                self.assertEqual(text.count("passende Stunden"), 1)
                for hour in range(9, 20):
                    self.assertIn("%02d–%02d Uhr" % (hour, hour + 1), text)
                self.assertTrue(text.endswith("Modellprognose, keine Flugfreigabe."))
            # The towing site's kind is switched off: nowhere.
            self.assertNotIn("Schleppgelände", "".join(texts))
            self.assertNotIn("ausgeblendet", "".join(texts))
            self.assertNotIn("Hinweis", "".join(texts))
        texts = self.received(self.scenarios[3])
        everything = "".join(texts)
        # Escaped characters of a site name arrive as they are stored.
        self.assertIn('Bräuhang "Süd" \\ Gipfel (', everything)
        self.assertIn('Großer Ölberg – Südwest-Startplatz <oben> & "Wiese" hinter der Hütte (', everything)
        self.assertIn("Fantasieberg (", everything)
        for symbol in ("☀️", "🌤️", "⛅", "☁️", "🌫️", "🌧️", "🌨️", "🌦️", "⛈️", "❓"):
            self.assertIn(symbol, everything)

    def test_the_size_limit_holds_for_the_dearest_text(self):
        # ntfyWireBytes counts what the server's JSON costs; a message full of
        # the dearest characters still passes the push path whole.
        source = (DISPLAY / "ntfy_model.h").read_text()
        self.assertIn("constexpr size_t NTFY_MESSAGE_BYTES = 1100;", source)
        for text in ("<" * 183, "&" * 100 + "x" * 500, "\n" * 550, '"' * 550, "\u2013" * 366,
                     "\U0001F326\uFE0F" * 157, "x" * 1100):
            raw = text.encode("utf-8")
            self.assertLessEqual(sum(6 if c in "<>&" else 2 if c in '\n"' else len(c.encode())
                                     for c in text), 1100)
            delivered, size = fcm_delivered(raw)
            self.assertEqual(delivered, raw, text[:3])
            self.assertLessEqual(size, FCM_MESSAGE_LIMIT)

if __name__ == "__main__":
    unittest.main()
