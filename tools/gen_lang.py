# SPDX-License-Identifier: MIT
"""DualMesh - language files (lang/<id>.txt) for the user interface.

English is the source language: the English texts in the code are the keys. The script
  1. finds the UI texts (string literals in src/ui/ and the UI parts of src/ that draw text;
     log lines (DLOG/Serial) and technical strings are skipped),
  2. merges them into each lang/<id>.txt (existing translations are kept; new keys get an
     empty translation so they are easy to find; obsolete ones move to the end as comments),
  3. builds src/ui/lang_builtin.h with the built-in languages.

Usage: python tools/gen_lang.py           (all languages in lang/)
       python tools/gen_lang.py --check   (fails if a key is missing a translation)
Format: "English<TAB>translation" per line, \\n = newline, # = comment, see lib/dualmesh/src/i18n.h.
"""
import hashlib
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANG = os.path.join(ROOT, "lang")
OUT = os.path.join(ROOT, "src", "ui", "lang_builtin.h")
# Files with text shown on the screen.
SOURCES = ["src/ui", "src/main.cpp", "src/net/family_link.cpp", "src/net/wifi_mgr.cpp", "src/storage/profile_io.cpp",
           "src/storage/sd_crypt.cpp", "src/storage/nvs_tool.cpp", "src/storage/usb_disk.cpp",
           "src/map/caches.cpp", "src/net/okapi.cpp", "src/hal/gps.cpp", "src/net/dl.cpp",
           "src/storage/usb_disk.cpp", "src/net/channel_scan.cpp", "src/net/meshcore_node.cpp",
           "src/storage/sd_store.cpp", "src/net/mqtt_bridge.cpp", "src/net/mt_node.cpp"]
SKIP_FILES = ("font8x16.h", "keyboards_builtin.h", "lang_builtin.h", "dualmesh_logo")
LOG_CALL = re.compile(r"(DLOG\s*\.|Serial\s*\.|ESP_LOG|log_[ewidv]\s*\(|#\s*include|static_assert|"
                      r"\bset\s*\(\s*$|getInt\s*\(|get\s*\(\s*$|"
                      r"\bkey\s*==|\.key\s*,|DLOG)")
# Calls whose string arguments are data, not screen text (checked on the call that directly
# contains the literal, so `if (!strcmp(a, b)) return "Text";` still finds "Text").
DATA_CALLS = {"strcmp", "strncmp", "strstr", "strcasecmp", "strncasecmp", "fopen", "mkdir", "remove",
              "rename", "fprintf", "strchr", "sscanf"}


def literals(src):
    """(start, text) for each string literal; adjacent "a" "b" are joined."""
    out = []
    i, n = 0, len(src)
    while i < n:
        c = src[i]
        if src.startswith("//", i):
            i = src.find("\n", i)
            i = n if i < 0 else i
            continue
        if src.startswith("/*", i):
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        if c == "'":
            j = i + 1
            while j < n and src[j] != "'":
                j += 2 if src[j] == "\\" else 1
            i = j + 1
            continue
        if c == "R" and src.startswith('R"', i):  # raw string: skip
            m = re.match(r'R"([^(]*)\(', src[i:])
            if m:
                end = src.find(")" + m.group(1) + '"', i)
                i = n if end < 0 else end + len(m.group(1)) + 2
                continue
        if c == '"':
            start = i
            parts = []
            while True:
                j = i + 1
                buf = []
                while j < n and src[j] != '"':
                    if src[j] == "\\":
                        buf.append(src[j:j + 2])
                        j += 2
                    else:
                        buf.append(src[j])
                        j += 1
                parts.append("".join(buf))
                i = j + 1
                # Next non-blank character (skipping comments): a new string = continuation.
                k = i
                while k < n:
                    if src[k] in " \t\r\n":
                        k += 1
                    elif src.startswith("//", k):
                        k = src.find("\n", k)
                        k = n if k < 0 else k
                    else:
                        break
                if k < n and src[k] == '"':
                    i = k
                    continue
                break
            out.append((start, "".join(parts)))
            continue
        i += 1
    return out


def c_unescape(s):
    s = re.sub(r"\\x([0-9a-fA-F]{2})", lambda m: chr(int(m.group(1), 16)), s)
    s = s.replace('\\"', '"').replace("\\'", "'").replace("\\t", "\t").replace("\\n", "\n").replace("\\\\", "\\")
    try:  # \xF0\x9F... are UTF-8 bytes
        s = s.encode("latin-1").decode("utf-8")
    except (UnicodeEncodeError, UnicodeDecodeError):
        pass
    return s


ALWAYS = {"E", "W"}  # one-letter compass directions (compass() in src/map/caches.cpp)


def is_ui_text(t):
    if t in ALWAYS:
        return True
    if len(t) < 2 or not re.search(r"[A-Za-zÆØÅæøå]", t):
        return False
    if re.fullmatch(r"[a-z0-9_./:#=+\-]+", t) and re.search(r"[0-9_./:#=]", t):  # keys, paths, ids
        return False
    if re.fullmatch(r"[%0-9a-zA-Z.\-+ ]*%[0-9.\-]*l?[sduxXfc][%0-9a-zA-Z.\-+ ]*", t) and not re.search(r"[a-zæøå]{3,}", t):
        return False  # pure formats like "%s %d"
    if t.startswith(("/sd/", "/dualmesh", "http", "mqtt", "[", "=== ", "# ", "; ")):
        return False  # ("# "/"; " are comment headers written into files)
    if re.match(r"(GET|POST) ", t) or "LV_SYMBOL" in t:
        return False
    return True


def statement_before(src, pos):
    k = max(src.rfind(";", 0, pos), src.rfind("{", 0, pos), src.rfind("}", 0, pos))
    return src[k + 1:pos]


def enclosing_call(src, pos):
    """Name of the function call whose argument list directly contains the literal at pos ("" = none)."""
    stmt = statement_before(src, pos)
    depth = 0
    for i in range(len(stmt) - 1, -1, -1):
        c = stmt[i]
        if c == ")":
            depth += 1
        elif c == "(":
            if depth == 0:
                m = re.search(r"([A-Za-z_][A-Za-z0-9_]*)\s*$", stmt[:i])
                return m.group(1) if m else ""
            depth -= 1
    return ""


def collect():
    keys, where = [], {}
    paths = []
    for s in SOURCES:
        p = os.path.join(ROOT, s)
        if os.path.isdir(p):
            for dp, _, fs in os.walk(p):
                paths += [os.path.join(dp, f) for f in sorted(fs) if f.endswith((".cpp", ".h"))]
        else:
            paths.append(p)
    for p in paths:
        if any(x in p for x in SKIP_FILES) or "\\fonts\\" in p or "/fonts/" in p:
            continue
        src = open(p, encoding="utf-8").read()
        for pos, raw in literals(src):
            if LOG_CALL.search(statement_before(src, pos)) or enclosing_call(src, pos) in DATA_CALLS:
                continue
            t = c_unescape(raw)
            if not is_ui_text(t):
                continue
            if t not in where:
                where[t] = os.path.relpath(p, ROOT).replace("\\", "/")
                keys.append(t)
    return keys, where


def esc(s):
    return s.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n")


def unesc(s):
    out, i = [], 0
    while i < len(s):
        if s[i] == "\\" and i + 1 < len(s):
            out.append({"n": "\n", "t": "\t", "\\": "\\"}.get(s[i + 1], s[i + 1]))
            i += 2
        else:
            out.append(s[i])
            i += 1
    return "".join(out)


def read_lang(path):
    head, tr = [], {}
    for line in open(path, encoding="utf-8-sig").read().splitlines():
        if line.startswith("#"):
            # The header is the comments before the first translation, but not the section lines
            # ("# --- <file>"): write_lang writes those itself (one more was added on every run before).
            if (line.startswith(("#name:", "# DualMesh")) or not tr) and not line.startswith("# --- "):
                head.append(line)
            continue
        if "\t" in line:
            k, v = line.split("\t", 1)
            tr[unesc(k)] = unesc(v)
        elif line.strip():
            tr[unesc(line)] = ""
    return head, tr


def write_lang(path, head, tr, keys, where):
    lines = [h for h in head if not h.startswith(("# obsolete", "# forældet"))]
    last = None
    for k in keys:
        if where[k] != last:
            lines.append(f"# --- {where[k]}")
            last = where[k]
        lines.append(f"{esc(k)}\t{esc(tr.get(k, ''))}")
    old = [k for k in tr if k not in where and tr[k]]
    if old:
        lines.append("# obsolete (no longer in the code):")
        lines += [f"#{esc(k)}\t{esc(tr[k])}" for k in old]
    open(path, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")


def main():
    keys, where = collect()
    os.makedirs(LANG, exist_ok=True)
    langs = sorted(f[:-4] for f in os.listdir(LANG) if f.endswith(".txt") and f != "index.txt")
    missing = 0
    blobs = []
    for lid in langs:
        path = os.path.join(LANG, f"{lid}.txt")
        head, tr = read_lang(path)
        write_lang(path, head, tr, keys, where)
        miss = [k for k in keys if not tr.get(k)]
        missing += len(miss)
        print(f"{lid}: {len(keys) - len(miss)}/{len(keys)} translated")
        out = []
        for l in open(path, encoding="utf-8").read().splitlines():
            if l.startswith("#name:"):
                out.append(l)
            elif l and not l.startswith("#") and "\t" in l:
                k, v = l.split("\t", 1)
                if v:
                    out.append(l)
                elif re.search(r"%[-+ #0]*[0-9.*]*[hlLzjt]*[diouxXeEfgGcsp]", k):
                    # Untranslated pattern: as itself, so fields that are keys themselves are translated
                    # ("Zoom %d ...%s" + "  (following)").
                    out.append(f"{k}\t{k}")
        text = "".join(l + "\n" for l in out)
        blobs.append((lid, text))
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("// SPDX-License-Identifier: MIT\n// GENERATED by tools/gen_lang.py from lang/*.txt - do not edit here.\n")
        f.write("#pragma once\n\nnamespace dm {\nnamespace lang {\n")
        f.write("struct Builtin {\n  const char* id;\n  const char* text;\n};\n")
        for lid, text in blobs:
            f.write(f'static const char kText_{lid}[] = R"DMLANG({text})DMLANG";\n')
        f.write("static const Builtin kBuiltin[] = {\n")
        for lid, _ in blobs:
            f.write(f'    {{"{lid}", kText_{lid}}},\n')
        f.write("};\n")
        f.write(f"constexpr int kBuiltinCount = {len(blobs)};\n}}  // namespace lang\n}}  // namespace dm\n")
    # Catalog for "Get languages" on the T-Deck: <id> <version> <name>, version = the first 8 hex of
    # the SHA-1 of the file (changes when the translation changes).
    idx = ["# DualMesh languages for Settings > System > Get languages. Each line: <id> <version> <name>. "
           "The file is <id>.txt in the same folder (made by tools/gen_lang.py)."]
    for lid in langs:
        raw = open(os.path.join(LANG, f"{lid}.txt"), "rb").read()
        name = lid
        for l in raw.decode("utf-8-sig").splitlines():
            if l.startswith("#name:"):
                name = l[6:].strip() or lid
                break
        idx.append(f"{lid} {hashlib.sha1(raw).hexdigest()[:8]} {name}")
    with open(os.path.join(LANG, "index.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(idx) + "\n")
    print(f"{len(keys)} UI texts; {OUT}")
    if "--check" in sys.argv and missing:
        sys.exit(f"{missing} missing a translation")


if __name__ == "__main__":
    main()
