// SPDX-License-Identifier: MIT
#include "hal/speaker.h"

#include <Arduino.h>
#include <driver/i2s.h>

#include <cmath>

#include "storage/sd_log.h"

namespace dm {
namespace speaker {

namespace {
constexpr i2s_port_t kPort = I2S_NUM_0;
constexpr int kRate = 16000;
constexpr int kWs = 5, kBck = 7, kDout = 6;
bool g_ok = false;
volatile bool g_alarm = false;
volatile uint8_t g_vol = 7;
volatile uint16_t g_beep_hz = 0, g_beep_ms = 0;
TaskHandle_t g_task = nullptr;

// Writes ms of a sine tone (hz = 0: silence) at the current volume.
void tone(uint16_t hz, uint16_t ms) {
  static int16_t buf[256];
  const float amp = 30000.0f * (g_vol / 10.0f) * (g_vol / 10.0f);  // roughly even steps to the ear
  static float phase = 0;
  int left = kRate * ms / 1000;
  while (left > 0) {
    const int n = left > 256 ? 256 : left;
    for (int i = 0; i < n; ++i) {
      buf[i] = hz ? int16_t(amp * sinf(phase)) : 0;
      phase += 2.0f * 3.14159265f * hz / kRate;
      if (phase > 6.2831853f) phase -= 6.2831853f;
    }
    size_t w = 0;
    i2s_write(kPort, buf, n * sizeof(int16_t), &w, portMAX_DELAY);
    left -= n;
  }
}

void task(void*) {
  for (;;) {
    if (g_beep_ms) {
      const uint16_t hz = g_beep_hz, ms = g_beep_ms;
      g_beep_ms = 0;
      tone(hz, ms);
      tone(0, 50);
      i2s_zero_dma_buffer(kPort);
    } else if (g_alarm && g_vol) {
      // Two rising tones and a pause: easy to tell from other sounds.
      tone(880, 180);
      tone(0, 60);
      tone(1320, 260);
      tone(0, 500);
    } else {
      i2s_zero_dma_buffer(kPort);
      vTaskDelay(pdMS_TO_TICKS(100));
    }
  }
}
}  // namespace

bool begin() {
  if (g_ok) return true;
  i2s_config_t cfg = {};
  cfg.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = kRate;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = 0;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 256;
  cfg.tx_desc_auto_clear = true;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = kBck;
  pins.ws_io_num = kWs;
  pins.data_out_num = kDout;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_driver_install(kPort, &cfg, 0, nullptr) != ESP_OK || i2s_set_pin(kPort, &pins) != ESP_OK) {
    DLOG.println("[SOUND] the speaker could not be started (I2S)");
    return false;
  }
  i2s_zero_dma_buffer(kPort);
  xTaskCreatePinnedToCore(task, "speaker", 3072, nullptr, 1, &g_task, 0);  // low priority
  g_ok = true;
  DLOG.println("[SOUND] speaker ready");
  return true;
}

void setVolume(uint8_t v) { g_vol = v > 10 ? 10 : v; }
void alarm(bool on) {
  if (on && !g_ok) begin();
  g_alarm = on;
}
bool alarming() { return g_alarm; }
void beep(uint16_t hz, uint16_t ms) {
  if (!g_ok && !begin()) return;
  g_beep_hz = hz;
  g_beep_ms = ms;
}

}  // namespace speaker
}  // namespace dm
