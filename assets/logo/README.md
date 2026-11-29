# DualMesh logo

A LoRa whip antenna (the stem) with two mesh networks in the arc:
green = Meshtastic (top), blue = MeshCore (bottom). They meet in the shared node at the tip, in the middle of the antenna.
On monochrome screens the green network is filled and the blue one hollow.

## Folders
- `svg/` – master files. `dark` for a dark background, `light` for a light one, `mono` for 1-bit OLED,
  `small-*` simplified for small sizes, `wordmark-*` with "DualMesh" (text converted to curves, Inter Bold).
- `vector/` – clean vector files for print, Illustrator, Inkscape, Figma, laser/vinyl: SVG and PDF where all strokes are converted to fills, without masks, fonts or images. One path per color (meshtastic-net, meshcore-net, antenna-and-text).
- `png/` – finished PNGs (transparent background) + pixel-drawn icons 16/24/32 px.
- `firmware/dualmesh_logo_tdeck.h` – T-Deck (320x240): splash, icon 64 and 24 px in RGB565 + alpha.
- `firmware/dualmesh_logo_oled.h` – Heltec V3.x (128x64): splash, icon 32 and 16 px in XBM.
- `preview/` – how it looks on the real screens.
- `tools/` – Python scripts that generate it all (`python logo.py && python export.py && python vector.py`, requires rsvg-convert, Pillow, fonttools, skia-python).

## Usage
T-Deck:
```cpp
#include "dualmesh_logo_tdeck.h"
lcd.pushImage(0, 0, DUALMESH_SPLASH_W, DUALMESH_SPLASH_H, dualmesh_splash); // LovyanGFX
// TFT_eSPI: tft.setSwapBytes(true); tft.pushImage(...)
// LVGL 9: #define DUALMESH_LOGO_LVGL before the include -> lv_image_set_src(img, &dualmesh_splash_img);
```
Heltec:
```cpp
#include "dualmesh_logo_oled.h"
u8g2.drawXBMP(0, 0, DUALMESH_OLED_SPLASH_W, DUALMESH_OLED_SPLASH_H, dualmesh_oled_splash);
```
The headers use `static const`, so include them in only one .cpp file.

Colors: green #4ADE80, blue #38BDF8, neutral #E5E7EB (dark background) / #16A34A, #0284C7, #1F2937 (light background).
