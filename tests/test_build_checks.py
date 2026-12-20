import importlib.util
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("check_stack", ROOT / "scripts/check_stack.py")
check_stack = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(check_stack)


class StackEntryTest(unittest.TestCase):
    def test_namespace_task_is_not_confused_with_its_network_lambda(self):
        graph = check_stack.Graph()
        graph.size = {"task-symbol": 496, "lambda-symbol": 32}
        graph.name = {
            "task-symbol": "void {anonymous}::runForecast(void*)",
            "lambda-symbol": (
                "static constexpr void bd_net_run<{anonymous}::runForecast(void*)::<lambda()> >"
                "({anonymous}::runForecast(void*)::<lambda()>&&, uint32_t)"
                "::<lambda(void*)>::_FUN(void*)"
            ),
        }
        self.assertEqual(graph.find("runForecast"), "task-symbol")

    def test_ambiguous_namespace_tasks_are_not_guessed(self):
        graph = check_stack.Graph()
        graph.size = {"first": 32, "second": 64}
        graph.name = {"first": "void first::run(void*)", "second": "void second::run(void*)"}
        self.assertIsNone(graph.find("run"))

    def test_heltec_heap_measurement_is_not_used_for_psram_xiao(self):
        with tempfile.TemporaryDirectory() as directory:
            config = Path(directory) / "sdkconfig"
            config.write_text('CONFIG_IDF_TARGET="esp32s3"\nCONFIG_SPIRAM=y\n')
            result = subprocess.run(
                [sys.executable, str(ROOT / "scripts/check_memory.py"), directory,
                 "--sdkconfig", str(config)], capture_output=True, text=True,
            )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("heap safety is NOT verified", result.stdout)
        self.assertNotIn("check_memory: ok", result.stdout)


class XiaoConfigTest(unittest.TestCase):
    def configure(self, psram, external_tls, cpu_power_down):
        source = (ROOT / "CMakeLists.txt").read_text()
        checks = source.split("project(breezedude_gs)\n", 1)[1].split("# ---", 1)[0]
        with tempfile.TemporaryDirectory() as directory:
            script = Path(directory) / "check.cmake"
            script.write_text(
                f"set(CONFIG_SPIRAM {psram})\n"
                f"set(CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC {external_tls})\n"
                f"set(CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP {cpu_power_down})\n"
                + checks
            )
            return subprocess.run(
                ["cmake", "-P", str(script)], capture_output=True, text=True,
            )

    def test_psram_tls_with_normal_light_sleep_is_accepted(self):
        result = self.configure("ON", "ON", "OFF")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_old_internal_tls_or_missing_psram_fails_with_recovery_instructions(self):
        for psram, external_tls in [("ON", "OFF"), ("OFF", "ON")]:
            with self.subTest(psram=psram, external_tls=external_tls):
                result = self.configure(psram, external_tls, "OFF")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y", result.stderr)
                self.assertIn("-DSDKCONFIG=sdkconfig.xiao-psram", result.stderr)

    def test_cpu_power_down_is_rejected_without_disabling_normal_light_sleep(self):
        result = self.configure("ON", "ON", "ON")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP", result.stderr)
        self.assertIn("Normal automatic light sleep remains enabled", result.stderr)
