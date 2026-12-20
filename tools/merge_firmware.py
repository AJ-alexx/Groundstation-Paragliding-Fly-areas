"""Merge and verify the actual ESP-IDF flash manifest, never guessed app offsets."""
import hashlib
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"


def main():
    manifest = json.loads((BUILD / "flasher_args.json").read_text())
    config = json.loads((BUILD / "config/sdkconfig.json").read_text())
    assert config["IDF_TARGET"] == "esp32s3"
    assert config["ESPTOOLPY_FLASHSIZE"] == "8MB"
    assert config["ESP_CONSOLE_USB_SERIAL_JTAG"]
    assert not config.get("ESP_TLS_INSECURE", False)
    assert not config.get("ESP_TLS_SKIP_SERVER_CERT_VERIFY", False)
    assert not config.get("BDGS_MIGRATE_ARDUINO_LAYOUT", False)
    assert config["BDGS_PIN_LORA_CS"] == 41
    assert config["BDGS_PIN_ADC_BATTERY"] == -1
    files = sorted((int(offset, 0), BUILD / name)
                   for offset, name in manifest["flash_files"].items())
    assert files[0][0] == 0, "ESP32-S3 bootloader must start at 0"
    assert any(offset == 0x20000 and name.name == "breezedude_gs.bin"
               for offset, name in files), "Application is missing"
    assert any(offset == 0x520000 and name.name == "www.bin"
               for offset, name in files), "Web filesystem is missing"
    assert any(name.name == "ota_data_initial.bin" for _, name in files)
    output = BUILD / "xiao-flat-all-in-one.bin"
    command = [sys.executable, "-m", "esptool", "--chip", "esp32s3",
               "merge_bin", "--output", str(output)]
    for key, value in manifest["flash_settings"].items():
        command.extend(["--" + key, str(value)])
    for offset, name in files:
        command.extend([hex(offset), str(name)])
    subprocess.run(command, cwd=BUILD, check=True)
    flash_size = 8 * 1024 * 1024
    assert output.stat().st_size <= flash_size
    with output.open("ab") as stream:
        stream.write(b"\xff" * (flash_size - output.stat().st_size))
    data = output.read_bytes()
    previous_end = 0
    for offset, name in files:
        source = name.read_bytes()
        assert offset >= previous_end and offset + len(source) <= flash_size
        # esptool may patch the bootloader's flash-mode/frequency header.
        if offset:
            assert data[offset:offset + len(source)] == source, name
        previous_end = offset + len(source)
    digest = hashlib.sha256(data).hexdigest()
    (BUILD / "SHA256SUMS").write_text(f"{digest}  {output.name}\n")
    print(f"Verified {len(data)}-byte ESP32-S3 USB image; flash at 0x0.")


if __name__ == "__main__":
    main()
