// SPDX-License-Identifier: MIT
// Test of the scrubbing (scrub.js). Run in node:  node docs/rapport/scrub_test.js
// or open docs/rapport/test.html in a browser (without PC tools).
//
// 1. Corpus (corpus.js, made by tools/gen_scrub_vocab.py): ALL log formats from the firmware with
//    canaries in every %s. No canary may survive.
// 2. Handwritten lines with real kinds of data (names, messages, positions, IP, keys ...).
// 3. Lines that must NOT change (statistics, plan, crash), so the report is still usable.
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.DMScrubTest = factory();
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';

  // [line, words that must NOT be in the result, words that MUST be in the result]
  var CASES = [
    ['[MC] #Public (hop=2): hi Jens, call 12345678 tomorrow', ['Jens', '12345678', 'hi', 'tomorrow'], ['[MC] #Public (hop=2): ‹text, 31 chars›']],
    ['[MC] #test (hop=1): hello', ['#test', 'hello'], ['[MC] #‹…› (hop=1): ‹text, 5 chars›']],
    ['[MT] text to LongFast: hello (queued)', ['hello'], ['[MT] text to LongFast: ‹text, 5 chars› (queued)']],
    ['[MC] DM from "Bjarne": are you coming to the meeting test', ['Bjarne', 'coming', 'meeting', 'test'], ['[MC] DM from "‹…›": ‹text']],
    ['[MC] signed DM from "Bjarne": see you', ['Bjarne', 'see you'], ['[MC] signed DM from "‹…›": ‹text']],
    ['[MT] DM from Ole Hansen (PKI): see you at 5 by the station', ['Ole', 'Hansen', 'station'], ['(PKI): ‹text']],
    ['[MT] DM to !9a8b7c6d (PKI): Meet me by the church (queued)', ['9a8b7c6d', 'church', 'Meet'], ['!‹node', '(queued)']],
    ['[MT] text to DMtest: hello from Lise (ERROR)', ['DMtest', 'Lise', 'hello'], ['(ERROR)']],
    ['[MT] channel Family: Mom: dinner at 18', ['Family', 'Mom', 'dinner'], ['[MT] channel ‹…›: ‹text']],
    ['[MT] channel Secret: Mom: hi', ['Secret', 'Mom', 'hi'], []],
    ['[MT] Family: Mom: dinner at 18', ['Family', 'Mom', 'dinner'], []],
    ['[UI] DM to Karen Jensen: see you (queued)', ['Karen', 'Jensen', 'see'], ['(queued)']],
    ['[UI] channel message to Hunters: tomorrow at 6 (queued)', ['Hunters', 'tomorrow'], ['(queued)']],
    ['[WIFI] connected to "Home net 5G", IP 192.168.1.20, -54 dBm', ['Home net', '192.168', '5G'], ['‹ip›', '-54 dBm']],
    ['[WIFI] connecting to "Summer house"', ['Summer'], ['[WIFI] connecting to "‹…›"']],
    ['[GPS] fix 9/12 sat, HDOP 1.2, pos 55.67891,12.56789, altitude 12 m, speed 0.0 km/h', ['55.67891', '12.56789', '55.6'], ['‹position›', 'HDOP 1.2']],
    ['[MT] position from !9a8b7c6d: 55.12345,12.12345', ['55.12', '9a8b7c6d'], ['‹position›']],
    // The answer from the gear menu: the name can consist of ordinary words (that the firmware uses itself).
    ['[MT] NodeInfo: Secret Node (HN42), PKI key', ['Secret', 'Node (', 'HN42'], ['[MT] NodeInfo: ‹…› (']],
    ['[MT] Position: 55.67891, 12.56789, 14 m', ['55.67', '12.56'], ['‹position›']],
    ['{"lat":55.6761,"lon":12.5683,"alt":14}', ['55.67', '12.56'], []],
    ['[MQTT] connecting to mqtts://user:secretpw@broker.example.com:8883 as dualmesh-f8e3a1 (root dualmesh/f8e3a1, TLS own CA)', ['user', 'secretpw', 'example', 'f8e3a1'], ['mqtts://‹host›']],
    ['[MQTT] tx dualmesh/f8e3a1/tx/meshcore/chan/Hidden: queued', ['f8e3a1', 'Hidden'], ['queued']],
    ['[BLE] ready as "MeshCore-DualMesh_Anna" (PIN 123456)', ['DualMesh_Anna', '123456'], ['‹secret›']],
    ['[BLE] ready as "MeshCore-Name" (PIN hidden)', ['Name'], ['(PIN hidden)']],
    ['[MC] channel added: Hunting team (16 byte key) psk=AQIDBAUGBwgJCgsMDQ4PEA==', ['Hunting', 'AQIDBAUG'], ['16 byte key']],
    ['key 3q2+7wABAgMEBQYHCAkKCwwNDg8QERITFBUWFxgZGhs=', ['3q2+7wAB'], ['‹key›']],
    ['[MC] advert NEW: "Peters Repeater" (repeater) hop=1 pubkey a1b2c3d4e5f60718', ['Peters', 'a1b2c3d4e5f6'], ['‹hex›']],
    ['[MSG] mcd_a1b2c3d4e5f6: 12 messages read from SD (3 ms), showing 12', ['a1b2c3d4e5f6'], ['mcd_‹conv1›']],
    ['[MT] routing from !9a8b7c6d: ACK (0) for packet 1a2b3c4d', ['9a8b7c6d', '1a2b3c4d'], ['‹id', 'ACK (0)']],
    ['contact me at jens@example.dk or 20 30 40 50', ['jens@', 'example'], ['‹e-mail›']],
    ['[MT] nodeinfo !0a0b0c0d: Lars 🐻 (LRS)', ['Lars', '🐻', 'LRS'], []],
    ['MAC aa:bb:cc:dd:ee:ff set', ['aa:bb'], ['‹mac›']],
    ['[MC] #Public: "Hello everybody" queued', ['Hello', 'everybody'], []],
    ['[MENU] meshcore_name: \'Old Name\' -> \'New Name\'', ['Old Name', 'New Name'], []],
    ['[CLOCK] time set from GPS: 2026-11-17 19:30:00 UTC (jump +3 s)', [], ['2026-11-17 19:30:00 UTC']],
    ['[MQTT] tx dualmesh/f8e3a1/tx/mt/dm/!9a8b7c6d: queued', ['f8e3a1', '9a8b7c6d'], ['/tx/mt/dm/!‹node1›']],
    ['[RX MT]   12.5s from=!9a8b7c6d to=!ffffffff id=1a2b3c4d hop=3/3 channel=0x08 len=40 rssi=-110 snr=-9.0', ['9a8b7c6d', '1a2b3c4d'], ['from=!‹node1› to=!ffffffff id=‹id1› hop=3/3']],
    ['call 22334455667 now', ['22334455667'], ['‹number›']],
    ['wifi pass=Summer2026! and key: abc123', ['Summer2026', 'abc123'], ['pass=‹secret›', ': ‹secret›']],
    // Danish lines from firmware before 0.1.8: the message rules still remove the text.
    ['[MC] DM fra "Bjarne": kommer du til mødet', ['Bjarne', 'kommer', 'mødet'], ['": ‹text']],
    ['[MT] tekst til DMtest: hej fra Lise (FEJL)', ['DMtest', 'Lise', 'hej'], ['‹text']],
    ['[MT] kanal Familie: Mor: aftensmad kl 18', ['Familie', 'Mor', 'aftensmad'], ['‹text']],
    ['[UI] kanalbesked til Jagt: i morgen kl 6 (sat i koe)', ['Jagt', 'morgen'], ['‹text']]
  ];

  // Lines that must be unchanged after the scrubbing.
  var UNCHANGED = [
    '00:10:00.123 [STAT] 600s retunes=12 watchdog=0 early-abort=on irq=3456 state=stable tx=2 (lbt-busy 0, duty-wait 0, airtime 1166 ms)',
    '00:10:00.124 [STAT]   MeshCore   cad=5000 hits=40 preamb=12 ok=10 errors=1 noise=29 (0.6%) weak=0 timeout=1 peak=22 maxgap=39.5ms cad-time=12% rx-time=3%',
    '[PLAN] MeshCore   SF8 BW62.5 preamble 66.6 ms, CAD 2 sym 8.3 ms, allowed gap 36.7 ms, planned gap 40.0 ms -> NOT GUARANTEED',
    '[RADIO] Meshtastic: EU_868 LongFast  869.5250 MHz BW 250.0 kHz SF11 CR4/5 preamble 16',
    '[CRASH] the previous run crashed (PANIC): LoadProhibited in loopTask, PC 0x4200abcd, address 0x00000000',
    '[CRASH] Backtrace: 0x4200abcd:0x00000000 0x42001111:0x00000000',
    '[CRASH] ELF-SHA256 1a2b3c4d5e6f7a8b (same build)',
    '[LOG] DualMesh 0.1.8 (c48036d+)',
    '[POWER] 4.12 V, battery',
    '[MEM] internal RAM free 62 KB (largest block 31 KB), PSRAM free 7012 KB',
    '[LOG] logging to SD: /sd/dualmesh/logs/0012.log (boot: CRASH (panic))',
    '00:00:04.344 [LOG] logging to SD: /sd/dualmesh/logs/0000.log (boot: code 12)',
    '[STAT] 600s retunes=12345678 watchdog=0 early-abort=on irq=98765432 state=stable',
    '[TX] transmission done (tag 1234567), total 3, total airtime 2100 ms',
    '[UI] keyboard layouts: da(built-in) latin(built-in); touch found (GT911)',
    '[PROFILE] self-test: export OK, read OK, wrong password rejected OK',
    "[MENU] trackball_sensitivity: '5' -> '7'"
  ];

  function run(DMScrub, vocab, corpus) {
    var fails = [];
    var passed = 0;
    var sc = DMScrub.makeScrubber(vocab);
    // 1. Corpus with canaries.
    (corpus || []).forEach(function (c) {
      var out = sc.scrubLine(c.line);
      if (/Zqxv|Bjørkvæld/.test(out)) fails.push('CORPUS ' + c.src + ': ' + c.line + '\n   -> ' + out);
      else passed++;
    });
    // 2. Handwritten lines.
    CASES.forEach(function (c) {
      var out = DMScrub.makeScrubber(vocab).scrubLine(c[0]);
      var bad = c[1].filter(function (w) { return out.indexOf(w) >= 0; });
      var miss = c[2].filter(function (w) { return out.indexOf(w) < 0; });
      if (bad.length || miss.length)
        fails.push('LINE: ' + c[0] + '\n   -> ' + out +
                   (bad.length ? '\n   got through: ' + bad.join(', ') : '') +
                   (miss.length ? '\n   missing: ' + miss.join(', ') : ''));
      else passed++;
    });
    // 3. Unchanged lines.
    UNCHANGED.forEach(function (l) {
      var out = DMScrub.makeScrubber(vocab).scrubLine(l);
      if (out !== l) fails.push('CHANGED: ' + l + '\n   -> ' + out);
      else passed++;
    });
    // 4. The same node gets the same alias in the whole report.
    var s2 = DMScrub.makeScrubber(vocab);
    var a = s2.scrub('[MT] DM to !9a8b7c6d: x (queued)\n[MT] routing from !9a8b7c6d: ACK\n[MT] routing from !11223344: ACK');
    if (a.split('!‹node1›').length !== 3 || a.indexOf('!‹node2›') < 0) fails.push('ALIAS: ' + a);
    else passed++;
    return { passed: passed, fails: fails };
  }

  if (typeof require !== 'undefined' && typeof module !== 'undefined' && require.main === module) {
    var path = require('path');
    var dir = __dirname;
    var res = run(require(path.join(dir, 'scrub.js')), require(path.join(dir, 'vocab.js')),
                  require(path.join(dir, 'corpus.js')));
    res.fails.forEach(function (f) { console.log('FAIL ' + f); });
    console.log(res.passed + ' passed, ' + res.fails.length + ' failed');
    process.exit(res.fails.length ? 1 : 0);
  }
  return { run: run, CASES: CASES, UNCHANGED: UNCHANGED };
});
