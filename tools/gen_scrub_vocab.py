# SPDX-License-Identifier: MIT
"""Makes the bug report's vocabulary and test corpus from the firmware's own texts.

Usage: python tools/gen_scrub_vocab.py
Writes docs/rapport/vocab.js and docs/rapport/corpus.js. Run it again when new
log lines are added (otherwise new words are scrubbed away – that is the safe side).

Principle (docs/rapport/scrub.js): in a scrubbed log only words the firmware writes itself survive
(all strings in src/ and lib/dualmesh/src/), plus numbers, times and hex addresses. Names, channels,
SSIDs, messages etc. come from the user and the radio, not from the source code, and become ‹…›.

corpus.js: every DLOG.printf/println format string filled with "canaries" (words that are not
in the source code) in all %s. The test (docs/rapport/scrub_test.js) requires that none of them
survives the scrubbing.
"""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_DIRS = ['src', os.path.join('lib', 'dualmesh', 'src')]
# Generated files with fonts, images and keyboard tables (no log text).
SKIP = ('src/ui/lv/fonts/', 'src/ui/logo/', 'src/ui/font8x16.h', 'src/ui/keyboards_builtin.h')
OUT_DIR = os.path.join(ROOT, 'docs', 'rapport')

# Words from ESP-IDF/FreeRTOS that can be in the log without being in our source (task names etc.).
EXTRA = '''loopTask IDLE IDLE0 IDLE1 Tmr Svc esp_timer ipc0 ipc1 main sys_evt tiT wifi
BTC_TASK BTU_TASK btController hciT mqtt_task arduino_events async_tcp radio
Guru Meditation Error Core panic panic'ed Backtrace abort Abort was called at PC on core
Debug exception reason Stack canary watchpoint triggered Interrupt wdt timeout CPU
Task watchdog got triggered The following tasks did not reset the in time Rebooting
ELF file SHA256 Brownout detector'''.split()

# Names that are examples in the source code but must never get through.
DENY = {'geekgarage', 'dualmesh_anna', 'geek', 'dmtest', 'family', 'familie'}
# Long literals are help and screen texts (with examples such as names); log words come from
# the DLOG formats and short status values ("queued", "ON", "PKI" ...).
MAX_LIT = 40

TOKEN = re.compile(r'[^\W]+', re.UNICODE)  # letters, digits and _ (the same as scrub.js)
FMT = re.compile(r'%[-+ #0]*(\*|\d+)?(\.(\*|\d+))?(hh|h|ll|l|z|j|t|L)?([diouxXeEfgGcspn%])')


def lex(text):
    """Gives (string literals, code without comments) for C/C++ text."""
    lits = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith('//', i):
            j = text.find('\n', i)
            i = n if j < 0 else j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            i = n if j < 0 else j + 2
        elif c == '"':
            j = i + 1
            buf = []
            while j < n and text[j] != '"':
                if text[j] == '\\' and j + 1 < n:
                    buf.append(text[j:j + 2])
                    j += 2
                else:
                    buf.append(text[j])
                    j += 1
            lits.append((i, ''.join(buf)))
            i = j + 1
        elif c == "'":
            j = i + 1
            while j < n and text[j] != "'":
                j += 2 if text[j] == '\\' else 1
            i = j + 1
        else:
            i += 1
    return lits


def unescape(s):
    return (s.replace('\\n', '\n').replace('\\t', '\t').replace('\\"', '"')
             .replace("\\'", "'").replace('\\\\', '\\'))


def log_formats(text):
    """The format strings in DLOG.printf/println(...) (adjacent literals are joined)."""
    out = []
    for m in re.finditer(r'\b(?:DLOG|log)\s*\.\s*(printf|println|print|dbgln|dbg)\s*\(', text):
        i = m.end()
        parts = []
        while True:
            while i < len(text) and text[i] in ' \t\r\n':
                i += 1
            if i < len(text) and text[i] == '"':
                j = i + 1
                while j < len(text) and text[j] != '"':
                    j += 2 if text[j] == '\\' else 1
                parts.append(text[i + 1:j])
                i = j + 1
            else:
                break
        if parts:
            out.append((m.group(1), unescape(''.join(parts))))  # DLOG or Print& log
    return out


def tokens(s):
    s = FMT.sub(' ', s)
    return TOKEN.findall(s)


def fill(fmt, k):
    """Fills in a format string: %s -> canaries, numbers -> numbers."""
    n = [0]

    def rep(m):
        conv = m.group(5)
        n[0] += 1
        if conv == '%':
            return '%'
        if conv == 's':
            # Two words, one with æøå and one with digits: must not survive the scrubbing.
            return f'Zqxv{k}x{n[0]} Bjørkvæld{k}'
        if conv == 'c':
            return '\n'
        if conv in 'xX':
            return 'deadbeef'
        if conv in 'eEfgG':
            return '3.25'
        if conv == 'p':
            return '0x3fc8a000'
        return '42'
    return FMT.sub(rep, fmt)


def main():
    vocab = set(EXTRA)
    formats = []
    for d in SRC_DIRS:
        for dirpath, _, files in os.walk(os.path.join(ROOT, d)):
            for f in sorted(files):
                if not f.endswith(('.cpp', '.h', '.c')):
                    continue
                path = os.path.join(dirpath, f)
                rel = os.path.relpath(path, ROOT).replace(os.sep, '/')
                if rel.startswith(SKIP):
                    continue
                text = open(path, encoding='utf-8', errors='replace').read()
                for _, lit in lex(text):
                    lit = unescape(lit)
                    if len(lit) <= MAX_LIT:
                        vocab.update(tokens(lit))
                for kind, fmt in log_formats(text):
                    formats.append((rel, kind, fmt))
                    vocab.update(tokens(fmt))
    # Case does not matter; plain numbers do not need to be in the vocabulary.
    words = sorted({w.lower() for w in vocab if not w.isdigit()} - DENY)
    os.makedirs(OUT_DIR, exist_ok=True)
    head = ('// GENERATED by tools/gen_scrub_vocab.py - do not edit by hand.\n'
            '// SPDX-License-Identifier: MIT\n')
    with open(os.path.join(OUT_DIR, 'vocab.js'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(head)
        f.write('// Words the firmware writes itself (from src/ and lib/dualmesh/src/). Only these\n'
                '// survive the scrubbing of a log.\n')
        f.write('(function (root) {\n  var w = ')
        f.write(json.dumps(' '.join(words), ensure_ascii=False))
        f.write(".split(' ');\n"
                "  if (typeof module !== 'undefined' && module.exports) module.exports = w;\n"
                '  else root.DM_VOCAB = w;\n'
                "})(typeof self !== 'undefined' ? self : this);\n")
    lines = []
    for k, (rel, kind, fmt) in enumerate(formats):
        text = fill(fmt, k)
        for ln in text.split('\n'):
            if 'Zqxv' in ln or 'Bjørkvæld' in ln:
                lines.append({'src': rel, 'line': '00:01:02.345 ' + ln})
    with open(os.path.join(OUT_DIR, 'corpus.js'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(head)
        f.write('// All DLOG format strings with canaries in %s (see scrub_test.js).\n')
        f.write('(function (root) {\n  var c = ')
        f.write(json.dumps(lines, ensure_ascii=False, indent=0))
        f.write(";\n  if (typeof module !== 'undefined' && module.exports) module.exports = c;\n"
                '  else root.DM_CORPUS = c;\n'
                "})(typeof self !== 'undefined' ? self : this);\n")
    print(f'{len(words)} words in the vocabulary, {len(formats)} log formats, '
          f'{len(lines)} test lines with canaries')
    return 0


if __name__ == '__main__':
    sys.exit(main())
