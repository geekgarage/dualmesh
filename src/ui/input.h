// SPDX-License-Identifier: MIT
// DualMesh – the T-Deck keyboard (ESP32-C3 on I²C 0x55) and trackball (GPIO pulses).
//
// Facts from LilyGo's T-Deck examples: the keyboard answers with one character per
// I²C read (0 = no key) on SDA 18 / SCL 8. The trackball gives a pulse
// (edge) per step: GPIO 2 = right, 3 = up, 1 = left, 15 = down; the click is
// GPIO 0 (BOOT). The pulses are counted in interrupts, so nothing is lost between polls.
#pragma once
#include <cstdint>

namespace dm {

// Raw mode (default): the keyboard sends the whole matrix (5 columns x 7
// rows), so we also see Shift, Alt, Sym and Mic (e.g. for the keyboard backlight), and
// translate keys to characters ourselves with the same tables as LilyGo's keyboard firmware.
// keyboard_raw_mode=0 in settings.ini uses the keyboard's own character mode.
class Keyboard {
 public:
  bool begin(int sda = 18, int scl = 8, uint8_t addr = 0x55, bool raw = true);
  bool present() const { return present_; }
  bool rawMode() const { return raw_; }
  // Next character, or 0. Call about every 10 ms.
  char poll();
  // true if a key (also a modifier) was pressed or released since last time.
  bool takeActivity() {
    const bool a = activity_;
    activity_ = false;
    return a;
  }
  void setBacklight(uint8_t level);  // 0..255
  // If Backspace is held down (raw mode), this code comes after kRepeatDelayMs and then
  // every kRepeatMs. It is separate from 0x08, so a held key only deletes text and never
  // confirms "delete contact/channel" or goes back.
  static constexpr char kBackspaceRepeat = 0x1F;
  // Alt + letter (raw mode only) comes as kAltFlag | the lowercase letter.
  static constexpr uint8_t kAltFlag = 0x80;
  static constexpr uint32_t kRepeatDelayMs = 450, kRepeatMs = 60;

 private:
  char mapKey(int col, int row) const;
  uint8_t addr_ = 0x55;
  bool present_ = false, raw_ = true, activity_ = false;
  uint32_t bs_next_ms_ = 0;  // next repeat of Backspace
  uint8_t prev_[5] = {};
  char pending_[8] = {};
  uint8_t n_pending_ = 0;
};

struct TrackballEvent {
  int dx = 0, dy = 0;  // steps since last time (right/down positive)
  bool click = false;  // a click (after the click delay)
};

class Trackball {
 public:
  void begin();
  // Collects steps and clicks since the last call. click_delay_ms: a new click
  // counts only when the button has been released (the user's setting, 150 ms).
  TrackballEvent read(uint32_t click_delay_ms = 150);
  // The click is held down right now (raw mode, for "hold for 5 s" = SOS).
  bool held() const;
};

// Capacitive touch (GT911 on the same I²C bus, address 0x5D or 0x14).
// LilyGo: coordinates 320x240 after "swap XY" and mirrored Y relative to the panel.
class Touch {
 public:
  struct Orientation {
    bool swap_xy = true, invert_x = false, invert_y = true;
  };
  bool begin(const Orientation& o);
  bool present() const { return addr_ != 0; }
  // true once per touch (on press), with screen coordinates 0..319 / 0..239.
  bool tap(int& x, int& y);
  // The touch's course (for drag/scroll): Down at first contact, Move while the finger is on
  // (x/y = current point), Up when it is released (x/y = last point), None = nothing new.
  enum class Phase : uint8_t { None, Down, Move, Up };
  Phase poll(int& x, int& y);

 private:
  bool readReg(uint16_t reg, uint8_t* buf, int n);
  bool writeReg(uint16_t reg, uint8_t v);
  uint8_t addr_ = 0;
  Orientation o_{};
  bool was_down_ = false;
  int last_x_ = 0, last_y_ = 0;
};

}  // namespace dm
