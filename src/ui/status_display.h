// SPDX-License-Identifier: MIT
// The ST7789 screen on the T-Deck (320x240, landscape): init, pixels from LVGL, on/off and
// backlight. All drawing is done with LVGL (phase 4; the old 8x16 text display is removed).
// The screen shares the SPI bus with the radio, so pixels are sent in small chunks.
#pragma once
#include <cstdint>
#include "driver/spi_master.h"

namespace dm {

namespace color {
constexpr uint16_t Black = 0x0000, White = 0xFFFF, Gray = 0x8410, Green = 0x07E0,
                   Red = 0xF800, Yellow = 0xFFE0, Cyan = 0x07FF;
// Cyan (light blue) is used ONLY for the tab bar and the bar that shows the selection (the user's requirement
// 15 Nov 2026). Do not use color::Cyan for text. Selection bar: color::Select.
constexpr uint16_t Select = Cyan;
constexpr uint16_t Dim = 0x4208;  // dimmed (locked setting)
// Extra colors (RGB565), among others for the groups in the settings menu.
constexpr uint16_t Orange = 0xFD20, Magenta = 0xF81F, LightBlue = 0x5D9F, Lime = 0xAFE5,
                   Salmon = 0xFB2C, Violet = 0xA45F, Gold = 0xFEA0, Pink = 0xFC18, Peach = 0xFDB8;
}

class StatusDisplay {
 public:
  struct Pins {
    int cs = 12, dc = 11, backlight = 42;
    spi_host_device_t host = SPI2_HOST;
    int spi_hz = 40 * 1000 * 1000;
    uint8_t madctl = 0x60;  // landscape; 0xA0 if the picture is upside down
    bool invert = true;     // IPS panel: colours need inversion
  };

  bool begin(const Pins& p);
  bool begin() { return begin(Pins{}); }
  void clear(uint16_t bg = color::Black);  // the whole screen in one color (at boot)
  // Raw pixels (RGB565, big endian) for a rectangle - for LVGL. Copied via a small
  // internal buffer and sent in chunks of 512 B, so the radio never waits long for the bus
  // (the data may be in PSRAM).
  void pushRect(int x0, int y0, int x1, int y1, const uint8_t* data, size_t n);
  // Like pushRect, but pixels as uint16_t RGB565 in the CPU's order (e.g. the boot logo);
  // byteordenen vendes undervejs.
  void pushRect565(int x0, int y0, int x1, int y1, const uint16_t* px, size_t count);
  // Screen and backlight on/off (DISPON/DISPOFF + GPIO42). The panel's RAM is kept.
  void setPower(bool on);
  bool powered() const { return on_; }
  // Brightness 1..16 (the user's setting) and dimming (before the screen turns off).
  void setBrightness(uint8_t level);
  void setDimmed(bool dim);
  static constexpr uint8_t kMaxLevel = 16, kDimLevel = 2;

 private:
  void cmd(uint8_t c, const uint8_t* data = nullptr, size_t n = 0);
  void send(const uint8_t* d, size_t n, bool is_data);
  void window(int x0, int y0, int x1, int y1);

  Pins p_{};
  spi_device_handle_t dev_ = nullptr;
  bool ok_ = false;
  bool on_ = true;
  bool dimmed_ = false;
  uint8_t user_level_ = kMaxLevel;
  uint8_t hw_level_ = kMaxLevel;  // the backlight's current step (0 = off)
  void applyLevel(uint8_t level);
};

}  // namespace dm
