# SPDX-License-Identifier: MIT
"""Shares the T-Deck's USB serial port over the network (RFC 2217), so a development machine elsewhere
(e.g. a Linux container) can use the monitor, fetch logs and run self-tests as if the T-Deck were
plugged in there.

Runs on the PC the T-Deck is plugged into. Uses esptool's RFC 2217 server, which also passes on the
reset sequences esptool needs. The T-Deck's port disappears when it restarts, runs the launcher or
turns into a USB drive; this script waits for it and starts the server again.

    python tools/dev/tdeck_bridge.py [--port 2217] [--com COM3]

The other side uses the URL instead of a port name (?ign_set_control is required by esptool's server):
    pio device monitor -e tdeck_plus --port "rfc2217://<pc>:2217?ign_set_control"
    python tools/fetch_logs.py "rfc2217://<pc>:2217?ign_set_control" logs/sd
Opening the port restarts the T-Deck, as on USB.
NOT for flashing (tried 30 Nov 2026): over RFC 2217 esptool cannot see that the T-Deck uses the chip's
built-in USB, so its classic reset does not start the bootloader. With the USB reset as a
custom_reset_sequence the chip does reset, but its USB port reconnects and the server loses it. Flash on
the PC itself (or install from SD with the launcher).
The server has no security (anyone who can reach the port can use the T-Deck): allow the TCP port in
the PC's firewall only for the development machine's address. One connection at a time.
Needs esptool (>= 4) and pyserial, e.g. the mtvenv from tools/dev/setup_pc.ps1.
"""
import argparse
import subprocess
import sys
import time

from serial.tools import list_ports

ESPRESSIF_VID = 0x303A  # ESP32-S3 native USB (the T-Deck); the Heltec is not on this PC


def find_port(wanted):
    ports = list(list_ports.comports())
    if wanted:
        return wanted if any(p.device == wanted for p in ports) else None
    for p in ports:
        if p.vid == ESPRESSIF_VID:
            return p.device
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--port", type=int, default=2217, help="TCP port (default 2217)")
    ap.add_argument("--com", help="serial port (default: the first Espressif USB device)")
    a = ap.parse_args()
    waiting = False
    while True:
        dev = find_port(a.com)
        if not dev:
            if not waiting:
                print(time.strftime("%H:%M:%S"), "waiting for the T-Deck's serial port...", flush=True)
                waiting = True
            time.sleep(1)
            continue
        waiting = False
        print(time.strftime("%H:%M:%S"), f"sharing {dev} on TCP port {a.port}", flush=True)
        r = subprocess.run([sys.executable, "-m", "esp_rfc2217_server", "-p", str(a.port), dev])
        print(time.strftime("%H:%M:%S"), f"server ended ({r.returncode}); starting again", flush=True)
        time.sleep(2)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
