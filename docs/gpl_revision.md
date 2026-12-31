# GPL review of DualMesh's Meshtastic code

Requirement (17 Nov 2026): when the Meshtastic part is finished, our code is compared with
Meshtastic's, so we make sure the GPL-3.0 license is not broken. This review was made 17 Nov
2026 after phase 3, steps 1-4. It must be repeated when the Meshtastic code changes significantly
(e.g. before a release).

## Compared

- **The Meshtastic firmware**, `master` 968692d (17 Nov 2026): `src/mesh`, `src/modules`,
  `src/xeddsa`, `src/crypto`. That is 464 files and 458,630 tokens, including the generated protobuf code.
- **meshtastic/protobufs**, `master` 8649b79 (16 Nov 2026): all `.proto` files.
- **Our files:** `mt_node.*`, `mt_tx.*`, `mt_pki.*`, `channel_scan.*`, `presets_meshtastic.*`,
  `main.cpp`, `ui/app_ui.cpp` and `mqtt_bridge.cpp`.

## Method

The script `tools/gpl_compare.py` (our own) compares in three ways:

1. **Raw match:** 12 identical tokens in a row (comments and preprocessor removed).
2. **Structure match:** 40 tokens in a row, where names, numbers and strings are normalized. That catches
   copied code with renamed names.
3. **Text:** 6 words in a row in our comments and strings against Meshtastic's comments and against
   the `.proto` files.

```bash
python -I tools/gpl_compare.py <firmware>/src <protobufs> .
```

## Result

| | Findings |
| --- | --- |
| Comments/strings against the firmware | **0** |
| Text against the `.proto` files | **0** |
| Raw match (12 tokens) | 40, all trivial (see below) |
| Structure match (40 tokens) | 12, all trivial or factual (see below) |

Our Meshtastic files do not use Meshtastic's `.proto` files or generated code (`*.pb.h`).
The protobuf encoder and decoder are handwritten.

Review of each finding:

- **Standard idioms (raw match):** `for (int i = 0; i < n; ++i) {`, `memset(&x, 0, sizeof(x))`,
  `ftell/fseek`, `(unsigned long)(millis() / 1000)`, `mac[3], mac[4], mac[5]` and include lists
  (`freertos/queue.h` and others). That is ordinary C/C++, not protected expression.
- **Meshtastic's default key** `d4 f1 bb 3a …` (`channel_scan.cpp`). It is a public
  protocol constant that must be known to read LongFast; it is also in Meshtastic's
  documentation. A fact, necessary for compatibility.
- **Region and preset enums** (`presets_meshtastic.h`): names and numbers (`EU_868 = 3`,
  `LONG_FAST = 0`, …) match the protocol's enum values. They are facts necessary for
  compatibility, and the names are the ones users know from the app. Written by hand, not copied
  from the generated code.
- **Conversion of an X25519 key to Ed25519** (`mt_pki.cpp`, `verify`): the seven calls
  `fe_frombytes, fe_1, fe_sub, fe_add, fe_invert, fe_mul, fe_tobytes` resemble Meshtastic's
  `curve_to_ed_pub`. Both implement the formula y = (u − 1)/(u + 1) from the XEdDSA specification
  with the same ref10 functions (we use them from orlp/ed25519 via MeshCore), and it can
  practically only be written one way ("merger"). Names, comments and the surrounding code are
  different.
- **Other structure matches:** a table of 32 bytes (`kLminus1`, the group order L − 1, a mathematical
  constant), field-by-field assignments `f.x = d.x; …` and include blocks. That is generic.

Other points:

- **The cryptography is our own.** AES-CCM is written from RFC 3610 (Meshtastic uses another
  implementation). XEdDSA is written from Signal's XEdDSA specification. CRC-32 is
  the standard algorithm.
- **The relaying** (step 4) follows the numbers and rules in
  `docs/meshtastic_protokol.md` (CWmin/CWmax, SNR interval, the slot formula). The code has our own
  structure: one queue in `MtNode`, no router class hierarchy.

## Repeated 22 Nov 2026

After the gear menu's requests (`MtNode::requestInfo`), the Meshtastic app over BLE
(`mt_ble.*`, `mt_phone.*`) and the LVGL chat. Compared with the firmware `master` f584291 (465
files, 459,070 tokens) and protobufs `master` 40e5fec. New files in the script: `mt_ble.*`,
`mt_phone.*`, `ui/app_ui_lv.cpp`.

| | Findings |
| --- | --- |
| Comments/strings against the firmware | **0** |
| Text against the `.proto` files | **0** |
| Raw match (12 tokens) | 42, all standard idioms as before (`for (int i = 0; i < n; ++i)`, `memset`, include lists) |
| Structure match (40 tokens) | 13: the 11 known from 17 Nov plus two new, both generic |

The two new structure matches:

- `mt_phone.cpp` `encodeMetadata`: a series of `m.u(field, value);` calls. Normalized it is just
  "write a number in field N" repeated, as any protobuf encoder looks. The field numbers are protocol facts
  (DeviceMetadata), and the encoder `Pw` is our own.
- `app_ui_lv.cpp` `kOrder`: a table of Unicode ranges for the emoji picker's order.
  Normalized it matches any table of hex pairs. The ranges are Unicode blocks.

The conclusion below applies unchanged.

## Repeated 22 Nov 2026 (evening): waypoints

After Meshtastic waypoints (port 8: `MtNode::handleWaypoint`, `MtNode::sendWaypoint`, written from
section 13 of `docs/meshtastic_protokol.md`), maps, tracks and geocaching. The same references
(firmware f584291, protobufs 40e5fec).

| | Findings |
| --- | --- |
| Comments/strings against the firmware | **0** |
| Text against the `.proto` files | **0** |
| Raw match (12 tokens) | 49 (42 before): the 7 new are all `for (int i = 0; i < n; ++i)` loops in new code |
| Structure match (40 tokens) | 13, the same as before |

The waypoint functions have no matches. The conclusion below applies unchanged.

## Repeated 29 Nov 2026: comments translated to English

All comments and strings in the code were translated from Danish to English, from our own Danish
texts. Because English comments are now compared with English comments, the comparison was run
again (firmware f584291, protobufs 40e5fec):

| | Findings |
| --- | --- |
| Comments/strings against the firmware | **0** (1 before a rewording, see below) |
| Text against the `.proto` files | **0** |
| Raw match (12 tokens) | 49, the same as before |
| Structure match (40 tokens) | 13, the same as before |

The one comment match was a translated sentence in `mt_node.cpp` that by chance had six words in a
row in common with a sentence in Meshtastic's `Router.h` ("PKI DM between two other nodes"). It
describes a protocol fact, but it was reworded anyway, and the rerun then gave 0.

## Conclusion

No copied code, comment or protobuf text has been found. The similarities are protocol facts,
mathematically bound formulas and ordinary idioms. Based on this review, DualMesh's code does
not, in our assessment, break Meshtastic's GPL-3.0 license.

**Caveats:**

- We are not lawyers, and this is not legal advice.
- The "clean room" was carried out here by the same party that read the code: the analysis and
  the implementation were separated via `docs/meshtastic_protokol.md`, but not by two different
  people.
- If the project is to be used commercially, or the license is disputed, a lawyer should look at it.
- The name "Meshtastic" is only used to describe compatibility (see `DEVELOPMENT.md`).
