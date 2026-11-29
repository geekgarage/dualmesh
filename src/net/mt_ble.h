// SPDX-License-Identifier: MIT
// DualMesh – the Bluetooth service for the Meshtastic app (docs/meshtastic_protokol.md section 12):
// ToRadio (write), FromRadio (read) and FromNum (read/notify). Only the transport: the protocol is in
// net/mt_phone.*. Same pairing as the MeshCore app (fixed PIN, encrypted and bonded connection).
// Only one of the two apps can be used at a time (Settings > Bluetooth > "App").
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

class MtBle {
 public:
  static constexpr size_t kMaxFrame = 512;
  // pop: next FromRadio for the app (0 = nothing). Called from the Bluetooth task.
  using PopFn = size_t (*)(uint8_t* buf, size_t cap);
  bool begin(const char* name, uint32_t pin, PopFn pop);
  bool connected() const;
  // One ToRadio from the app (copied), or 0. Called from loop().
  size_t poll(uint8_t* dest);
  // There is something new in FromRadio: notify FromNum.
  void notify();
  void loop();  // restart advertising after a disconnect

 private:
  bool started_ = false;
};

}  // namespace dm
