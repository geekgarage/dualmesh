// SPDX-License-Identifier: MIT
// DualMesh – scrubbing of log files before they are shared (the bug report page, docs/rapport/).
//
// Principle: in a scrubbed line ONLY words the firmware writes itself survive (vocab.js, made by
// tools/gen_scrub_vocab.py from the source code), plus numbers, times and addresses. Everything that
// comes from the user or the radio – names, channels, SSIDs, messages, keys – is not in the source code
// and becomes ‹…›. First, things that would otherwise slip through as "numbers" are removed: positions,
// IP/MAC addresses, long numbers and keys. Message texts are removed completely (also ordinary words).
// Node ids and packet ids are replaced by fixed aliases (!‹node1›), so you can still see who
// answers whom without the real ids being in the report.
//
// Everything happens locally in the browser; nothing is sent anywhere.
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.DMScrub = factory();
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';

  var RED = '‹…›';
  // Send status at the end of a line (English since 0.1.8, Danish before).
  var STATUS = '(?:queued|ERROR|sending is OFF|sent|FAILED|sat i koe|FEJL|afsendelse er FRA|sendt|FEJLEDE)';
  // Lines with message text. Groups: (before)(name)(middle)(text)(after). The text is removed completely
  // (also words that are in the vocabulary); the name too, unless it is a public default channel.
  // Each rule accepts the English log line and the Danish one from firmware before 0.1.8.
  var MESSAGE_RULES = [
    /^(\[MC\] #)(.*?)( \(hop=\d+\): )(.*)()$/,
    /^(\[MC\] (?:signed DM from|DM from|signeret DM fra|DM fra) ")(.*?)(": )(.*)()$/,
    /^(\[MT\] DM (?:from|fra) )(.*?)( \((?:PKI|channel key|kanalnoegle)\): )(.*)()$/,
    new RegExp('^(\\[MT\\] DM (?:to|til) )(.*?)( \\((?:PKI|channel key[^)]*|kanalnoegle[^)]*)\\): )(.*)( \\(' + STATUS + '\\))$'),
    new RegExp('^(\\[MT\\] (?:text to|tekst til) )(.*?)(: )(.*)( \\(' + STATUS + '\\))$'),
    /^(\[MT\] (?:channel|kanal) )(.*?)(: )(.*)()$/,
    new RegExp('^(\\[UI\\] (?:DM|channel message|command|kanalbesked|kommando) (?:to|til) )(.*?)(: )(.*)( \\(' + STATUS + '\\))$'),
    /^(\[MT\] traceroute (?:from|to|fra|til) )(.*?)(: )(.*)()$/,
    // The answer to "Ask for NodeInfo" from the gear menu: long and short name.
    /^(\[MT\] NodeInfo: )(.*?)( \()(.*?)(\)(?:, PKI key|, PKI-nøgle)?)$/
  ];
  // Public default channels (MeshCore #Public and Meshtastic's preset names) may stay.
  var PUBLIC_CHANNELS = ['public', 'longfast', 'longslow', 'longmoderate', 'longturbo', 'mediumfast',
                         'mediumslow', 'shortfast', 'shortslow', 'shortturbo', 'verylongslow',
                         'narrowfast', 'narrowslow', 'litefast', 'liteslow'];

  function makeScrubber(vocabList) {
    var vocab = new Set();
    (vocabList || []).forEach(function (w) { vocab.add(String(w).toLowerCase()); });
    var aliases = { node: new Map(), conv: new Map(), id: new Map() };
    var stats = {};

    function count(k) { stats[k] = (stats[k] || 0) + 1; }
    function alias(kind, key, prefix) {
      var m = aliases[kind];
      key = key.toLowerCase();
      if (!m.has(key)) m.set(key, prefix + (m.size + 1));
      return m.get(key);
    }

    function scrubLine(line) {
      // Placeholders (characters in Unicode's private use area) protect already scrubbed parts from
      // the next steps; they are neither letters nor digits, so the word check skips them.
      var held = [];
      function hold(s) {
        held.push(s);
        return '' + String.fromCharCode(0xE100 + held.length - 1) + '';
      }
      function mark(kind, label) { count(kind); return hold('‹' + label + '›'); }

      line = String(line).replace(/‹/g, '<').replace(/›/g, '>');
      var m = /^(\d{2}:\d{2}:\d{2}\.\d{3} )?([\s\S]*)$/.exec(line);
      var stamp = m[1] || '';
      var s = m[2];

      // 1. Message texts (and the name of the channel/person).
      for (var i = 0; i < MESSAGE_RULES.length; i++) {
        var r = MESSAGE_RULES[i].exec(s);
        if (r) {
          var name = r[2];
          if (PUBLIC_CHANNELS.indexOf(name.toLowerCase()) < 0 && !/^![0-9a-fA-F]{8}$/.test(name))
            name = mark('names', '…');
          s = r[1] + name + r[3] + mark('messages', 'text, ' + Array.from(r[4]).length + ' chars') + r[5];
          break;
        }
      }
      // Older logs: "[MT] <channel>: <text>" (before "kanal" was added to the line).
      var old = /^(\[MT\] )([^\s:]{1,12})(: )(.+)$/.exec(s);
      if (old && !vocab.has(old[2].toLowerCase())) {
        s = old[1] + mark('names', 'channel') + old[3] +
            mark('messages', 'text, ' + Array.from(old[4]).length + ' chars');
      }

      // 2. Secrets after a keyword (older logs wrote e.g. the Bluetooth PIN).
      s = s.replace(/\b(PIN)(\s*[:=]?\s*)\d{4,8}\b/g,
                    function (_, k, sep) { return k + sep + mark('secrets', 'secret'); });
      s = s.replace(/\b(password|passwd|pass|pwd|psk|key|secret)(\s*[:=]\s*)([^\s,()]+)/gi,
                    function (_, k, sep) { return k + sep + mark('secrets', 'secret'); });
      // 3. Positions: "lat": 55.1, lat=55.1 and number pairs with many decimals (55.67891,12.56789).
      s = s.replace(/\b(lat|lon|lng|latitude|longitude|alt|altitude)("?\s*[:=]\s*)-?\d+(?:\.\d+)?/gi,
                    function (_, k, sep) { return k + sep + mark('positions', 'position'); });
      s = s.replace(/-?\d{1,3}\.\d{3,}\s*,\s*-?\d{1,3}\.\d{3,}/g, function () { return mark('positions', 'position'); });
      s = s.replace(/-?\b\d{1,3}\.\d{5,}\b/g, function () { return mark('positions', 'position'); });
      // 4. Addresses.
      s = s.replace(/\b([a-z][a-z0-9+.-]*):\/\/[^\s"'<>]+/gi,
                    function (_, scheme) { return scheme + '://' + mark('addresses', 'host'); });
      s = s.replace(/[\w.+-]+@[\w-]+\.[\w.-]+/g, function () { return mark('addresses', 'e-mail'); });
      s = s.replace(/\b(?:[0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}\b/g, function () { return mark('addresses', 'mac'); });
      s = s.replace(/\b(?:\d{1,3}\.){3}\d{1,3}\b/g, function () { return mark('addresses', 'ip'); });
      // 5. Quoted values (names, SSIDs, texts): "..." and '...'.
      // Plain numbers (e.g. setting values '15') may stay.
      s = s.replace(/"([^"]*)"/g, function (all, v) {
        return !v || /^[\d\s.,:+-]+$/.test(v) ? all : '"' + mark('names', '…') + '"';
      });
      s = s.replace(/(^|[\s(=:])'([^'\n]{1,60})'(?=$|[\s),.:;])/g, function (all, pre, v) {
        return /^[\d\s.,:+-]+$/.test(v) ? all : pre + "'" + mark('names', '…') + "'";
      });
      // MQTT topics: the segment after /chan/ or /dm/ is a channel or person name.
      s = s.replace(/(\/(?:chan|dm)\/)([^\s\/:]+)/g, function (all, pre, seg) {
        if (/^![0-9a-fA-F]{8}$/.test(seg) || PUBLIC_CHANNELS.indexOf(seg.toLowerCase()) >= 0) return all;
        return pre + mark('names', '…');
      });
      // The ELF hash from a crash (must be matchable with firmware.elf) and the git revision.
      s = s.replace(/\b(ELF-SHA256|elf|ELF)([ :]+)([0-9a-f]{8,64})\b/g, function (all) { return hold(all); });
      // 6. Keys and ids.
      s = s.replace(/(?:^|(?<=[^A-Za-z0-9+/]))(?=[A-Za-z0-9+/]*[0-9])(?=[A-Za-z0-9+/]*[A-Z])(?=[A-Za-z0-9+/]*[a-z])[A-Za-z0-9+/]{16,}={0,2}/g,
                    function (k) {
                      // Paths and MQTT topics (several /) are not keys; they are scrubbed by the word check.
                      return (k.match(/\//g) || []).length >= 2 ? k : mark('keys', 'key');
                    });
      s = s.replace(/!([0-9a-fA-F]{8})\b/g, function (all, id) {
        if (id.toLowerCase() === 'ffffffff') return all;  // broadcast
        count('node-id');
        return '!' + hold('‹' + alias('node', id, 'node') + '›');
      });
      s = s.replace(/\b(mc[cd]|mt[cd])_([0-9a-fA-F]+)\b/g, function (_, p, id) {
        count('conv-id');
        return hold(p + '_‹' + alias('conv', id, 'conv') + '›');
      });
      s = s.replace(/\b0x([0-9a-fA-F]{9,})\b/g, function () { return mark('keys', 'hex'); });
      s = s.replace(/\b(?=[0-9a-fA-F]*[a-fA-F])[0-9a-fA-F]{10,}\b/g, function () { return mark('keys', 'hex'); });
      s = s.replace(/\b(?=[0-9a-f]*[a-f])(?=[0-9a-f]*[0-9])[0-9a-f]{8}\b/g, function (id) {
        count('packet-id');
        return hold('‹' + alias('id', id, 'id') + '›');
      });
      // 7. Long numbers (phone numbers and the like); frequencies and times with a unit may stay.
      // Counters (irq=12345678, tag 1234567) are harmless and stay.
      s = s.replace(/(=|\btag |^|[^=\w])(\d{7,})\b(?!\s*(?:Hz|kHz|MHz|ms|us|µs|B|byte|bytes|KB|MB)\b)/g,
                    function (all, pre) {
                      return pre === '=' || pre === 'tag ' ? all : pre + mark('numbers', 'number');
                    });

      // 8. Word check: only the firmware's own words survive.
      var out = '';
      var last = 0;
      var pendingRed = false;
      var tok = /[\p{L}\p{N}_]+|\p{Extended_Pictographic}/gu;
      var t;
      while ((t = tok.exec(s)) !== null) {
        var w = t[0];
        var gap = s.slice(last, t.index);
        last = t.index + w.length;
        if (keep(w)) {
          out += gap + w;
          pendingRed = false;
        } else if (pendingRed && /^[\s\-_.]*$/.test(gap)) {
          // several unknown words in a row become one ‹…›
        } else {
          count('words');
          out += gap + RED;
          pendingRed = true;
        }
      }
      out += s.slice(last);
      out = out.replace(/([-])/g, function (_, c) {
        return held[c.charCodeAt(0) - 0xE100];
      });
      return stamp + out;
    }

    function keep(w) {
      if (/^\d+$/.test(w)) return true;
      if (/^0x[0-9a-fA-F]{1,8}$/.test(w)) return true;  // addresses and registers
      if (w.toLowerCase() === 'ffffffff') return true;   // broadcast (!ffffffff)
      if (/^(?=[0-9a-f]*\d)[0-9a-f]{7}$/.test(w)) return true;  // git revision (DM_GIT_REV)
      if (vocab.has(w.toLowerCase())) return true;      // e.g. GT911, SX1262
      var core = w.replace(/^[\d_]+|[\d_]+$/g, '');     // SF8, 62kHz, p98, EU_868 ...
      if (!core) return true;
      if (/^[A-Za-z]$/.test(core)) return true;
      return vocab.has(core.toLowerCase());
    }

    function scrub(text) {
      var lines = String(text).replace(/\r\n?/g, '\n').split('\n');
      return lines.map(scrubLine).join('\n');
    }

    return { scrub: scrub, scrubLine: scrubLine, stats: stats };
  }

  return { makeScrubber: makeScrubber, RED: RED };
});
