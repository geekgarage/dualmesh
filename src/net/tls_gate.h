// SPDX-License-Identifier: MIT
// DualMesh – one secure (TLS) connection at a time (29 Nov 2026). A TLS handshake costs about 16 KB of
// internal RAM while it runs (measured on the update check), and two at once – or one while the phone app
// is connecting over Bluetooth – can run the internal RAM out. Before a download (net/dl) or the
// Opencaching fetch (net/okapi) starts, it asks busy(); main.cpp sets the check, because only it knows all
// the parts (downloads, Opencaching, MQTT, Bluetooth). May be called from any task.
#pragma once

namespace dm {
namespace tlsgate {

// Returns why a new TLS connection should wait (short text), or nullptr = it may start now.
using CheckFn = const char* (*)();

inline CheckFn& checkFn() {
  static CheckFn fn = nullptr;
  return fn;
}
inline void setCheck(CheckFn fn) { checkFn() = fn; }
inline const char* busy() { return checkFn() ? checkFn()() : nullptr; }

}  // namespace tlsgate
}  // namespace dm
