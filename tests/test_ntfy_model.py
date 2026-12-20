import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class NtfyModelTest(unittest.TestCase):
    def test_commands_lifetime_and_display_switching(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "ntfy"
            subprocess.run([
                "g++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
                "-I", str(ROOT / "components/bdgs/display"),
                str(ROOT / "tests/ntfy_model_test.cpp"),
                str(ROOT / "components/bdgs/display/ntfy_model.cpp"),
                "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)


    def build(self, directory, name, sources, standard="c++11"):
        display = ROOT / "components/bdgs/display"
        executable = Path(directory) / name
        subprocess.run([
            "g++", "-std=" + standard, "-Wall", "-Wextra", "-Werror", "-I", str(display),
            str(ROOT / "tests" / (name + ".cpp")), *[str(display / source) for source in sources],
            "-o", str(executable),
        ], check=True)
        subprocess.run([str(executable)], check=True, timeout=120)

    def test_launch_site_report_and_message_parts(self):
        with tempfile.TemporaryDirectory() as directory:
            self.build(directory, "sites_report_test", [
                "sites_report.cpp", "sites_model.cpp", "forecast_model.cpp", "ntfy_model.cpp",
            ], "c++17")

    def test_favorite_identity_and_watch(self):
        with tempfile.TemporaryDirectory() as directory:
            self.build(directory, "favorite_watch_test", [
                "favorite_watch.cpp", "ntfy_model.cpp", "display_model.cpp",
                "forecast_model.cpp", "widget_model.cpp", "ogn_model.cpp", "sites_model.cpp",
                "sites_db.cpp",
            ])

    def test_service_publishing_and_command_flows(self):
        with tempfile.TemporaryDirectory() as directory:
            self.build(directory, "ntfy_service_test", [
                "ntfy_service.cpp", "favorite_watch.cpp", "ntfy_model.cpp", "display_model.cpp",
                "forecast_model.cpp", "widget_model.cpp", "ogn_model.cpp", "sites_model.cpp",
                "sites_db.cpp",
            ])

    def test_transport_keeps_loop_guard_and_leaves_decisions_to_the_service(self):
        source = (ROOT / "components/bdgs/net/bd_ntfy.cpp").read_text()
        # Own answers carry the tag and tagged messages are skipped before parsing.
        self.assertIn("constexpr const char* REPLY_TAG = flat::NTFY_REPLY_TAG;", source)
        self.assertIn('response["tags"].to<JsonArray>().add(REPLY_TAG);', source)
        guard = source.index("if (strcmp(tag | \"\", REPLY_TAG) == 0) return;")
        self.assertLess(guard, source.index("flat::parseNotice("))
        # The new commands never touch the shown notice.
        event = source[source.index("void event("):source.index("bool poll(")]
        self.assertLess(event.index("commands.push_back"), event.index("++notice.revision;"))
        # Report and favourite answers leave only through the tested service;
        # the transport neither formats positions nor asks who may read the topic.
        self.assertEqual(source.count("responder.run("), 1)
        for forbidden in ("favoriteStatusBlocks", "favoriteText", "openstreetmap",
                          "topicProtection(", "FavoriteNotifier", "/auth"):
            self.assertNotIn(forbidden, source)
        # The request helper sends exactly the token it is given (empty = none),
        # never follows redirects and verifies the server certificate.
        request = source[source.index("flat::HttpReply request("):source.index("bool validId(")]
        self.assertIn("strlcpy(access.token, token.c_str(), sizeof(access.token));", request)
        self.assertIn("clientFor(access, url)", request)
        self.assertNotIn("clientFor(settings", request)
        client = source[source.index("esp_http_client_handle_t clientFor("):source.index("bool publish(")]
        self.assertIn("options.disable_auto_redirect = true;", client)
        self.assertIn("options.crt_bundle_attach = esp_crt_bundle_attach;", client)
        self.assertIn("if (client && settings.token[0])", client)
