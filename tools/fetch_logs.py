# SPDX-License-Identifier: MIT
"""Fetches DualMesh's log files from the SD card over USB (the T-Deck's 'D' command).

Usage: python tools/fetch_logs.py [port] [folder]
       default: COM5 and logs/sd
The files are saved as <folder>/NNNN.log (the same name as on the card). A file that has
already been fetched is only overwritten if it has grown on the card.
Note: opening the port restarts the T-Deck; it then starts a new log file.
Requires pyserial (available in PlatformIO's Python: C:/Claude/tools/platformio/penv).
"""
import os
import re
import sys
import time

import serial

# Firmware 0.1.8+ writes DMLOG-FILE / DMLOG-END <n> files; older firmware DMLOG-FIL / DMLOG-SLUT <n> filer.
HEAD = re.compile(rb'\n=== DMLOG-FILE? (\d{4}\.log) (\d+) ===\n')
END = re.compile(rb'\n=== DMLOG-(?:END|SLUT) (\d+) (?:files|filer) ===\n')


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else 'COM5'
    out_dir = sys.argv[2] if len(sys.argv) > 2 else os.path.join('logs', 'sd')
    os.makedirs(out_dir, exist_ok=True)
    s = serial.serial_for_url(port, baudrate=115200, timeout=0.5)  # also rfc2217://host:port (tools/dev/tdeck_bridge.py)
    # Wait until the boot is done (SD mounted, loop running).
    print('waiting for the boot (25 s)...')
    t0 = time.time()
    while time.time() - t0 < 25:
        s.read(4096)
    s.write(b'D')
    buf = b''
    t0 = time.time()
    last = time.time()
    while True:
        chunk = s.read(65536)
        if chunk:
            buf += chunk
            last = time.time()
        if END.search(buf):
            break
        if time.time() - last > 20:
            sys.exit('ERROR: no answer from the T-Deck (20 s). Is firmware with the D command flashed?')
    s.close()

    start = HEAD.search(buf)
    if not start:
        print('No log files on the card.')
        return
    pos = start.start()
    total = 0
    while True:
        m = HEAD.match(buf, pos)
        if not m:
            break
        name, size = m.group(1).decode(), int(m.group(2))
        data = buf[m.end():m.end() + size]
        pos = m.end() + size
        if len(data) != size:
            print(f'{name}: incomplete ({len(data)} of {size} bytes) - skipped')
            continue
        path = os.path.join(out_dir, name)
        # The same file = the local one is the beginning of the new one (the file has only grown).
        # Otherwise it is another boot with the same number (e.g. after "Clear log"):
        # save it as NNNN-2.log etc., so the old one is not overwritten.
        stem, ext = os.path.splitext(name)
        k = 1
        while os.path.exists(path):
            with open(path, 'rb') as f:
                old = f.read()
            if data[:len(old)] == old or old[:len(data)] == data:
                break
            k += 1
            path = os.path.join(out_dir, f'{stem}-{k}{ext}')
        if os.path.exists(path) and os.path.getsize(path) >= size:
            print(f'{os.path.basename(path)}: already fetched')
            continue
        name = os.path.basename(path)
        with open(path, 'wb') as f:
            f.write(data)
        total += size
        print(f'{name}: {size} bytes saved')
    print(f'Done: {total} bytes of new data in {out_dir} ({time.time() - t0:.0f} s)')


if __name__ == '__main__':
    main()
