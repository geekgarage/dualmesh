// SPDX-License-Identifier: MIT
// DualMesh – BLE transport for the MeshCore app (Nordic UART service, as MeshCore's
// companion firmware). Built after MeshCore's SerialBLEInterface (MIT,
// Copyright (c) 2025 Scott Powell / rippleradios.com), with Arduino-ESP32's BLE.
//
//   Service 6E400001-..., RX (app skriver) 6E400002-..., TX (notify) 6E400003-...
//   Pairing with a fixed PIN (default 123456), encrypted connection required.
//   One frame per BLE write/notify (at most kMaxFrame bytes).
// Received frames are queued from the BLE task and fetched in the loop() task.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dm {

// The BLE name is in the scan response: at most 31 bytes, of which the transmit power takes 3 and the name field's
// header 2. A name of 31 characters ("MeshCore-" + a long node name) made Bluedroid
// (BTM_BleWriteScanRsp) write past its stack: "Stack smashing" and a bootloop.
constexpr size_t kBleNameMax = 26;

// Copies name shortened to kBleNameMax bytes without splitting a UTF-8 character; dst must have room
// for at least kBleNameMax + 1.
inline void bleName(char* dst, size_t cap, const char* name) {
  size_t n = 0;
  const size_t max = cap - 1 < kBleNameMax ? cap - 1 : kBleNameMax;
  while (name[n] && n < max) ++n;
  if (name[n]) {
    while (n > 0 && (static_cast<unsigned char>(name[n]) & 0xC0) == 0x80) --n;  // in the middle of a character
  }
  for (size_t i = 0; i < n; ++i) dst[i] = name[i];
  dst[n] = 0;
}

class BleSerial {
 public:
  static constexpr size_t kMaxFrame = 176;  // MeshCores MAX_FRAME_SIZE
  // name = the name the app sees (e.g. "MeshCore-DualMesh_DK"). pin = 6 digits.
  bool begin(const char* name, uint32_t pin);
  void end();  // turns BLE fully off (does not free the stack; requires a restart for RAM)
  bool started() const { return started_; }
  bool connected() const;
  // Put a frame in the send queue (sent with at least 60 ms in between). false = queue full.
  bool writeFrame(const uint8_t* data, size_t len);
  bool writeBusy() const;
  // Call often: sends the next frame and returns a received frame (0 = none).
  size_t poll(uint8_t* dest);
  uint32_t pin() const { return pin_; }
  const char* name() const { return name_; }

 private:
  bool started_ = false;
  uint32_t pin_ = 123456;
  char name_[48] = "";
};

}  // namespace dm
