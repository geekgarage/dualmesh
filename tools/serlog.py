# SPDX-License-Identifier: MIT
"""Logs the T-Deck's serial output to a file with timestamps.

Usage: python tools/serlog.py <logfile> <seconds> [port] [start-keys] [end-keys]
       start-keys are sent ~20 s after the start (after calibration), end-keys 5 s
       before the end (default = start-keys for long logs), e.g. "a" and "m".
       Note: opening the port can restart the T-Deck.
Requires pyserial (available in PlatformIO's Python: C:/Claude/tools/platformio/penv).
"""
import datetime
import sys
import time

import serial


def main():
    out, secs = sys.argv[1], float(sys.argv[2])
    port = sys.argv[3] if len(sys.argv) > 3 else 'COM5'
    keys = sys.argv[4].encode() if len(sys.argv) > 4 else b''
    end_keys = sys.argv[5].encode() if len(sys.argv) > 5 else keys
    f = open(out, 'w', encoding='utf-8')
    t0 = time.time()
    while True:
        try:
            s = serial.serial_for_url(port, baudrate=115200, timeout=0.3)  # also rfc2217://host:port
            break
        except Exception:
            if time.time() - t0 > 10:
                raise
            time.sleep(0.3)
    buf, sent, sent_end = b'', not keys, not end_keys
    while time.time() - t0 < secs:
        buf += s.read(4096)
        if not sent and time.time() - t0 > 20:
            s.write(keys)
            sent = True
        if not sent_end and secs > 40 and time.time() - t0 > secs - 5:
            s.write(end_keys)  # right before the end, e.g. to see the status after a long test
            sent_end = True
        while b'\n' in buf:
            line, buf = buf.split(b'\n', 1)
            f.write(datetime.datetime.now().strftime('%H:%M:%S.%f')[:-3] + ' > ' +
                    line.decode('utf-8', 'replace').rstrip('\r') + '\n')
            f.flush()


if __name__ == '__main__':
    main()
