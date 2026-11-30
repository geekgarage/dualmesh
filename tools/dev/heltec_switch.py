# SPDX-License-Identifier: MIT
"""Switches the test peer (an ESP32-S3 board such as the Heltec Wireless Tracker) between stock
Meshtastic and stock MeshCore firmware without pressing any buttons.

Each firmware is kept as a full flash snapshot (bootloader, partitions, app and the file system with its
identity, keys, channels and contacts), so the peer comes back exactly as it was. A switch first saves
the running firmware's snapshot (so changes made since the last switch are kept), then writes the other
one and checks that the node answers. The board's native USB (USB-Serial/JTAG) lets esptool enter the
ROM bootloader by itself.

    python tools/dev/heltec_switch.py mt|mc       switch (saves the running one first)
    python tools/dev/heltec_switch.py save mt|mc  save the running firmware as that snapshot
    python tools/dev/heltec_switch.py status      which snapshot is running, and whether it answers

Add -q to print only the result line (errors always go to stderr).

Options: --port (default: the only /dev/serial/by-id/*Espressif* device), --dir (default
$HELTEC_SNAPSHOTS or ~/tools/heltec/snapshots), --no-save. The snapshots hold the peer's private keys:
keep them out of the repository. Needs esptool, meshtastic and meshcore-cli (the mtvenv).
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys
import time

NAMES = {'mt': 'meshtastic', 'mc': 'meshcore'}
FLASH_SIZE = 0x800000  # 8 MB (Wireless Tracker: ESP32-S3FN8)
QUIET = False


def log(*args):
    if not QUIET:
        print(*args, flush=True)


def tool(name):
    """Finds a tool next to this Python (a venv) or on PATH."""
    here = os.path.join(os.path.dirname(sys.executable), name)
    return here if os.path.exists(here) else (shutil.which(name) or name)


def default_port():
    ports = sorted(glob.glob('/dev/serial/by-id/*Espressif*'))
    if len(ports) != 1:
        sys.exit(f'found {len(ports)} Espressif serial devices; give --port')
    return ports[0]


def run(cmd, timeout):
    log('$', ' '.join(cmd))
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=timeout)
    return r.returncode, r.stdout


def esptool(port, *rest, timeout=300):
    code, out = run([tool('esptool'), '--chip', 'esp32s3', '--port', port, *rest], timeout)
    last = [ln for ln in out.splitlines() if ln.strip() and '━' not in ln][-3:]
    log('\n'.join('  ' + ln for ln in last))
    if code != 0:
        sys.exit(f'esptool failed ({code})')


def answers(fw, port, tries=6):
    """True when the node answers its own protocol on the port (it may still be booting)."""
    for _ in range(tries):
        if fw == 'mt':
            code, out = run([tool('meshtastic'), '--port', port, '--info'], 90)
            ok = code == 0 and 'Connected to radio' in out
            info = next((ln.strip() for ln in out.splitlines() if 'firmwareVersion' in ln), '')[:90]
        else:
            # meshcore-cli reads ':' in the port as option separators, and by-id names hold the MAC
            code, out = run([tool('meshcore-cli'), '-s', os.path.realpath(port), 'infos'], 60)
            ok = 'Connected to' in out
            info = next((ln.split('INFO:meshcore:')[-1] for ln in out.splitlines() if 'Connected to' in ln), '')
        if ok:
            log(f'  {NAMES[fw]} answers: {info}')
            return True
        time.sleep(5)
    return False


def current_file(d):
    return os.path.join(d, 'current')


def read_current(d):
    try:
        with open(current_file(d)) as f:
            v = f.read().strip()
        return v if v in NAMES else None
    except OSError:
        return None


def write_current(d, fw):
    with open(current_file(d), 'w') as f:
        f.write(fw + '\n')


def save(fw, port, d):
    path = os.path.join(d, NAMES[fw] + '.bin')
    tmp = path + '.tmp'
    esptool(port, 'read-flash', '0', hex(FLASH_SIZE), tmp)
    if os.path.getsize(tmp) != FLASH_SIZE:
        sys.exit('snapshot has the wrong size; the old one is kept')
    os.chmod(tmp, 0o600)
    if os.path.exists(path):
        os.replace(path, path + '.bak')
    os.replace(tmp, path)
    log(f'saved {path}')


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('cmd', choices=['mt', 'mc', 'save', 'status'])
    p.add_argument('fw', nargs='?', choices=list(NAMES))
    p.add_argument('--port')
    p.add_argument('--dir', default=os.environ.get('HELTEC_SNAPSHOTS',
                                                   os.path.expanduser('~/tools/heltec/snapshots')))
    p.add_argument('--no-save', action='store_true', help='do not save the running firmware first')
    p.add_argument('-q', '--quiet', action='store_true', help='print only the result')
    a = p.parse_args()
    global QUIET
    QUIET = a.quiet
    port = a.port or default_port()
    os.makedirs(a.dir, mode=0o700, exist_ok=True)
    cur = read_current(a.dir)

    if a.cmd == 'status':
        print(f'running: {NAMES.get(cur, "unknown")}')
        if cur:
            print('answers' if answers(cur, port, tries=1) else 'does NOT answer')
        return
    if a.cmd == 'save':
        if not a.fw:
            sys.exit('save needs mt or mc')
        save(a.fw, port, a.dir)
        write_current(a.dir, a.fw)
        return

    want = a.cmd
    snap = os.path.join(a.dir, NAMES[want] + '.bin')
    if not os.path.exists(snap):
        sys.exit(f'no snapshot {snap}: flash {NAMES[want]} once, set it up, then "save {want}"')
    if cur == want:
        print(f'{NAMES[want]} is already running (per {current_file(a.dir)})')
        return
    if a.no_save:
        log('not saving the running firmware (--no-save)')
    elif cur is None:
        sys.exit(f'unknown which firmware runs: run "save mt|mc" first, or give --no-save')
    else:
        save(cur, port, a.dir)
    t0 = time.time()
    esptool(port, 'write-flash', '0', snap)
    write_current(a.dir, want)
    if not answers(want, port):
        sys.exit(f'{NAMES[want]} was written but does not answer; check the board')
    print(f'switched to {NAMES[want]} in {time.time() - t0:.0f} s')


if __name__ == '__main__':
    main()
