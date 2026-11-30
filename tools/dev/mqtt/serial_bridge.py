# SPDX-License-Identifier: MIT
# Keeps the T-Deck's serial port open (opening it restarts the T-Deck), logs everything to serial.log
# and sends the lines written in cmd.txt (the file is emptied after sending; one line per
# command, a one-character line is sent without a newline).
import os, sys, time, serial
here = os.path.dirname(os.path.abspath(__file__))
log = open(os.path.join(here, "serial.log"), "ab")
cmd = os.path.join(here, "cmd.txt")
# A port name or a URL such as rfc2217://host:port (tools/dev/tdeck_bridge.py).
s = serial.serial_for_url(sys.argv[1] if len(sys.argv) > 1 else "COM5", baudrate=115200, timeout=0.2)
while True:
    d = s.read(4096)
    if d:
        log.write(d); log.flush()
    if os.path.exists(cmd) and os.path.getsize(cmd) > 0:
        with open(cmd, "r", encoding="utf-8") as f:
            lines = [l.rstrip("\r\n") for l in f if l.strip("\r\n")]
        open(cmd, "w").close()
        for l in lines:
            s.write(l.encode("utf-8") if len(l) == 1 else l.encode("utf-8") + b"\r\n")
            s.flush()
            time.sleep(0.8)
