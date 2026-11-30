# SPDX-License-Identifier: MIT
"""Shares the T-Deck's USB serial port over the network (RFC 2217), so a development machine elsewhere
(e.g. a Linux container) can use the monitor, fetch logs and run self-tests as if the T-Deck were
plugged in there.

Runs on the PC the T-Deck is plugged into, e.g. as a task at logon (pythonw, no window; then it logs to
tdeck_bridge.log in the temp folder). One client at a time; the serial port is opened when a client
connects and closed when it leaves, so the PC can use the T-Deck in between (stop the bridge first for
long local work). The port disappears when the T-Deck restarts, runs the launcher or becomes a USB drive:
the bridge opens it again as soon as it is back.

    python tools/dev/tdeck_bridge.py [--port 2217] [--com COM3] [--log file]

The other side uses a URL instead of a port name:
    pio device monitor -e tdeck_plus --port "rfc2217://<pc>:2217?ign_set_control"
    python tools/fetch_logs.py "rfc2217://<pc>:2217?ign_set_control" logs/sd
(?ign_set_control is not needed by this server, but harmless and needed by esptool's.)
A client connecting did NOT restart the T-Deck (tried 30 Nov 2026: three connections in a row, each got
the I report), unlike opening the port locally; send what you need (I, d, ...) rather than wait for the boot.
NOT for flashing (tried 30 Nov 2026): over RFC 2217 esptool cannot see that the T-Deck uses the chip's
built-in USB, so its classic reset does not start the bootloader; with the USB reset as a
custom_reset_sequence the chip resets, but its USB port reconnects in the middle. Flash on the PC itself
(or install from SD with the launcher).
The server has no security (anyone who can reach the port can use the T-Deck): allow the TCP port in the
PC's firewall only for the development machine's address. Needs only pyserial (its RFC 2217 PortManager).

(Before: esptool's esp_rfc2217_server. On Windows it stopped accepting connections after the first client
disconnected (WinError 10053), and without a console it died at its first message.)
"""
import argparse
import os
import socket
import sys
import tempfile
import threading
import time

import serial
import serial.rfc2217
from serial.tools import list_ports

ESPRESSIF_VID = 0x303A  # ESP32-S3 native USB (the T-Deck); the Heltec is not on this PC


def log(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


def find_port(wanted):
    ports = list(list_ports.comports())
    if wanted:
        return wanted if any(p.device == wanted for p in ports) else None
    for p in ports:
        if p.vid == ESPRESSIF_VID:
            return p.device
    return None


class Link:
    """One client: socket <-> serial port, through pyserial's RFC 2217 PortManager."""

    def __init__(self, sock, wanted):
        self.sock = sock
        self.wanted = wanted
        self.alive = True
        self.lock = threading.Lock()  # socket writes come from both threads
        self.ser = None
        self.mgr = None

    def write(self, data):  # used by PortManager for its answers
        with self.lock:
            self.sock.sendall(data)

    def open_serial(self, wait_s):
        """Opens the T-Deck's port (waits up to wait_s for it to appear); None if it does not."""
        end = time.time() + wait_s
        while self.alive and time.time() < end:
            dev = find_port(self.wanted)
            if dev:
                try:
                    s = serial.Serial(dev, 115200, timeout=0.2)
                    log(f"opened {dev}")
                    return s
                except serial.SerialException:
                    pass
            time.sleep(0.5)
        return None

    def to_client(self):
        while self.alive:
            try:
                data = self.ser.read(self.ser.in_waiting or 1)
                if data:
                    self.write(b"".join(self.mgr.escape(data)))
                self.mgr.check_modem_lines()
            except (serial.SerialException, OSError, TypeError, AttributeError):
                if not self.alive:
                    break
                # The port went away (T-Deck restart, launcher, USB drive mode): open it again.
                log("serial port lost, waiting for it to come back")
                try:
                    self.ser.close()
                except Exception:
                    pass
                s = self.open_serial(120)
                if s is None:
                    log("the T-Deck did not come back within 2 min; closing the client")
                    self.alive = False
                    break
                self.ser = s
                self.mgr.serial = s

    def run(self):
        self.ser = self.open_serial(10)
        if self.ser is None:
            log("no T-Deck port: closing the client")
            return
        self.mgr = serial.rfc2217.PortManager(self.ser, self)
        t = threading.Thread(target=self.to_client, daemon=True)
        t.start()
        try:
            while self.alive:
                data = self.sock.recv(4096)
                if not data:
                    break
                out = b"".join(self.mgr.filter(data))
                if out:
                    try:
                        self.ser.write(out)
                    except (serial.SerialException, OSError):
                        pass  # the port is being reopened; drop the input
        except OSError:
            pass
        finally:
            self.alive = False
            t.join(2)
            try:
                self.ser.close()
            except Exception:
                pass


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--port", type=int, default=2217, help="TCP port (default 2217)")
    ap.add_argument("--com", help="serial port (default: the first Espressif USB device)")
    ap.add_argument("--log", help="log file (default: tdeck_bridge.log in the temp folder when there is no console)")
    a = ap.parse_args()
    if a.log or sys.stdout is None:  # pythonw has no stdout
        out = open(a.log or os.path.join(tempfile.gettempdir(), "tdeck_bridge.log"), "a", buffering=1, encoding="utf-8")
        sys.stdout = sys.stderr = out
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("", a.port))
    srv.listen(1)
    log(f"listening on TCP port {a.port}")
    while True:
        sock, addr = srv.accept()
        sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        log(f"client {addr[0]}:{addr[1]} connected")
        try:
            Link(sock, a.com).run()
        except Exception as e:  # never let one client stop the bridge
            log(f"client error: {e!r}")
        finally:
            try:
                sock.close()
            except OSError:
                pass
            log("client disconnected")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
