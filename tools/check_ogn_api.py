#!/usr/bin/env python3
"""Verify the production read-only APRS login without recording pilot data."""

import socket
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


def main():
    with tempfile.TemporaryDirectory() as directory:
        executable = Path(directory) / "ogn_login"
        subprocess.run([
            "g++", "-std=c++11", "-I", str(DISPLAY),
            str(ROOT / "tests/ogn_model_test.cpp"),
            *[str(DISPLAY / name) for name in [
                "ogn_model.cpp", "display_model.cpp", "forecast_model.cpp", "widget_model.cpp",
                "sites_model.cpp", "sites_db.cpp"]],
            "-o", str(executable),
        ], check=True)
        login = subprocess.check_output([str(executable), "--login"])
    with socket.create_connection(("aprs.glidernet.org", 14580), timeout=15) as client:
        client.settimeout(15)
        client.sendall(login)
        received = bytearray()
        while len(received) < 8192:
            chunk = client.recv(1024)
            if not chunk:
                raise RuntimeError("OGN closed the connection before login confirmation")
            received.extend(chunk)
            if b"# logresp N0CALL unverified" in received:
                print("OGN production read-only filtered login confirmed; no pilot data recorded")
                return
        raise RuntimeError("OGN did not confirm the read-only filtered login")


if __name__ == "__main__":
    main()
