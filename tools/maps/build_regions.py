# SPDX-License-Identifier: MIT
# Makes many map packs unattended: a large area is first drawn at zoom 12, split with
# plan_regions.py, and each part is drawn at zoom 0-15. If a pack is over the limit anyway, it is split
# in two (along the longest axis) and drawn again. Everything runs locally; status in <out>/build.log.
#
#   python tools/maps/build_regions.py --bbox=4,54.9,31.7,71.3 --prefix Nordics --out C:\Claude\tools\maps\nordics
#     --cache C:\Claude\tools\maps\src_nordics [--max-mb 1850]
# Each pack is called <prefix>-NN.pmtiles; summary.txt gets one line per pack (file, bytes, bbox).
import argparse
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PY = sys.executable


def log(out, *a):
    line = time.strftime("%H:%M:%S ") + " ".join(str(x) for x in a)
    print(line, flush=True)
    with open(os.path.join(out, "build.log"), "a", encoding="utf-8") as f:
        f.write(line + "\n")


# --max-ram-gb, forwarded to make_map.py (its worker count follows it); None = the container's limit.
MAX_RAM_GB = None


def make(bbox, zoom, name, path, cache, out):
    cmd = [PY, os.path.join(HERE, "make_map.py"), "--bbox=" + ",".join(f"{v:.4f}" for v in bbox),
           "--zoom", zoom, "--name", name, "--out", path, "--cache", cache]
    if MAX_RAM_GB:
        cmd += ["--max-ram-gb", str(MAX_RAM_GB)]
    t0 = time.time()
    r = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode != 0 or not os.path.exists(path):
        log(out, "ERROR", name, r.stderr[-500:])
        return 0
    size = os.path.getsize(path)
    log(out, f"{name}: {size / 1e6:.0f} MB in {time.time() - t0:.0f} s")
    return size


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bbox", required=True)
    ap.add_argument("--prefix", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--cache", required=True)
    ap.add_argument("--max-mb", type=float, default=1850)
    ap.add_argument("--factor", type=float, default=30.0)
    ap.add_argument("--max-tiles", type=float, default=8e6, help="at most this many tiles per pack (RAM)")
    ap.add_argument("--max-ram-gb", type=float, default=None,
                    help="memory cap for make_map.py's workers (e.g. 40 where zoom 12 hit the OOM killer)")
    a = ap.parse_args()
    global MAX_RAM_GB
    MAX_RAM_GB = a.max_ram_gb
    os.makedirs(a.out, exist_ok=True)
    bbox = [float(v) for v in a.bbox.split(",")]
    # A bbox must be west < east and south < north. One that crosses the antimeridian (e.g. the USA from Guam to
    # Maine) or is inverted by overseas territories (France) gave an empty plan and "0 packs", which the queue
    # took as done (Dec 2026): split such an area into separate jobs instead.
    if len(bbox) != 4 or not (-180 <= bbox[0] < bbox[2] <= 180 and -90 <= bbox[1] < bbox[3] <= 90):
        log(a.out, f"ERROR: invalid bbox {a.bbox} (west < east and south < north; split areas across the "
                   f"antimeridian) - stopping with an error")
        sys.exit(1)

    # 1. The whole area at zoom 12 and the split.
    z12 = os.path.join(a.out, a.prefix + "-z12.pmtiles")
    if not os.path.exists(z12):
        log(a.out, "zoom 12 of the whole area ...")
        if not make(bbox, "0-12", a.prefix + " z12", z12, a.cache, a.out):
            # E.g. no network: without zoom 12 nothing can be planned. Exit with an error, so the queue does not
            # think the country is made (that gave 198 empty countries during a DNS outage, Nov 2026).
            log(a.out, "ERROR: zoom 12 could not be made - stopping with an error")
            sys.exit(1)
    r = subprocess.run([PY, os.path.join(HERE, "plan_regions.py"), z12, "--max-mb", str(a.max_mb),
                        "--factor", str(a.factor), "--max-tiles", str(a.max_tiles)],
                       capture_output=True, text=True, encoding="utf-8")
    log(a.out, "plan:\n" + r.stdout)
    queue = []
    for line in r.stdout.splitlines():
        if line.startswith("--bbox="):
            queue.append([float(v) for v in line.split()[0][7:].split(",")])

    # 2. Each part at zoom 0-15; too large = split in two and try again. Each finished pack is written at once
    # to done.txt (one JSON line), so it can be used (e.g. uploaded) while the rest is drawn; on a
    # restart the parts in done.txt are skipped.
    done_path = os.path.join(a.out, "done.txt")
    finished = {}
    if os.path.exists(done_path):
        with open(done_path, encoding="utf-8") as f:
            for line in f:
                try:
                    j = json.loads(line)
                    finished[j["bbox"]] = j
                except (ValueError, KeyError):
                    pass
    n = 0
    done = []
    failed = 0  # parts that could not be made (the others are saved; a new run makes only the missing ones)
    while queue:
        b = queue.pop(0)
        n += 1
        name = f"{a.prefix}-{n:02d}"
        path = os.path.join(a.out, name + ".pmtiles")
        key = ",".join(f"{v:.4f}" for v in b)
        if key in finished:  # made before (the file may have been uploaded and deleted again)
            log(a.out, f"{name}: made before ({finished[key]['file']})")
            done.append((finished[key]["file"], finished[key]["size"], b))
            continue
        size = make(b, "0-15", name, path, a.cache, a.out)
        if size > a.max_mb * 1e6:
            os.remove(path)
            w, h = b[2] - b[0], b[3] - b[1]
            if w * 0.5 >= h:  # degrees of longitude are shorter toward the north; rough but enough
                m = (b[0] + b[2]) / 2
                queue[:0] = [[b[0], b[1], m, b[3]], [m, b[1], b[2], b[3]]]
            else:
                m = (b[1] + b[3]) / 2
                queue[:0] = [[b[0], b[1], b[2], m], [b[0], m, b[2], b[3]]]
            log(a.out, f"{name} was too large - splitting in two")
            n -= 1
            continue
        if size:
            done.append((name + ".pmtiles", size, b))
            with open(done_path, "a", encoding="utf-8") as f:
                f.write(json.dumps({"file": name + ".pmtiles", "size": size, "bbox": key, "zoom": "0-15",
                                    "name": name}, ensure_ascii=False) + "\n")
        else:
            failed += 1
    with open(os.path.join(a.out, "summary.txt"), "a", encoding="utf-8") as f:  # several runs in the same folder
        for fn, size, b in done:
            f.write(f"{fn} {size} {b[0]:.4f},{b[1]:.4f},{b[2]:.4f},{b[3]:.4f}\n")
    if failed:
        log(a.out, f"ERROR: {failed} parts could not be made ({len(done)} packs ready) - stopping with an error")
        sys.exit(1)
    if not done:  # nothing made is never a success (the queue would mark the country as done)
        log(a.out, "ERROR: 0 packs made - stopping with an error")
        sys.exit(1)
    log(a.out, f"DONE: {len(done)} packs, {sum(s for _, s, _ in done) / 1e9:.1f} GB")


if __name__ == "__main__":
    main()
