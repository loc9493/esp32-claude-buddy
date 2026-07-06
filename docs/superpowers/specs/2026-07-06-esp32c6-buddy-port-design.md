# ESP32-C6 buddy firmware port — design

## Goal

Port `claude-desktop-buddy` (currently Arduino/C++, targeting M5StickC Plus)
to a generic ESP32-C6 board driving a bare ST7789 SPI LCD, using a new C++
ST7789 driver ported from `st7789py.py`. Full feature parity with the
existing 7-state buddy system (BLE bridge, ASCII pet animations, GIF
character packs, NVS-backed stats), adapted to the actual peripherals on
this board.

## Target hardware

From `config.py` (this board, not the M5StickC Plus):

| Peripheral      | Pins                          | Notes                              |
| --------------- | ------------------------------ | ----------------------------------- |
| ST7789 LCD      | SCK=6 MOSI=7 CS=18 DC=9 RST=10 | 240×320, write-only (no MISO), no backlight GPIO — panel backlight is hardwired always-on |
| Rotary encoder  | CLK=1 DT=0 SW=2                | Replaces M5Stick's BtnA/BtnB        |
| NeoPixel        | pin 8, 1 LED                   | Replaces the plain GPIO "attention" LED |
| IR TX/RX        | pin 23                         | Present on board, **out of scope** for this port |

## What's kept unchanged

These are already chip/board-agnostic and port with no logic changes:

- `ble_bridge.cpp/h` — Nordic UART Service via arduino-esp32's `BLEDevice.h`, which supports ESP32-C6.
- `data.h` — JSON state parsing (ArduinoJson), demo/live/asleep mode logic.
- `stats.h` — NVS-backed stats via `Preferences`.
- `xfer.h` — LittleFS folder-push receiver for GIF character packs.
- `character.cpp`'s GIF decode logic (`AnimatedGIF` library).
- All 18 `buddies/*.cpp` species files — pure ASCII-art animation logic, no direct hardware calls (they go through `buddy_common.h` helpers only).
- `buddy.cpp`'s species registry / tick / invalidate logic.

## What's dropped (confirmed)

No equivalent hardware on this board:

- IMU-driven features: shake → `dizzy` state, face-down → `nap` (energy refill). `dizzy` state becomes unreachable via IMU (may still be reachable via a button combo later, not in this port).
- AXP192 battery %, VBUS sensing, hardware power-off. The INFO page's battery row is removed.
- RTC clock-face screensaver mode (no RTC chip).
- Beep/tone feedback (no speaker).
- Backlight PWM brightness control (no BL GPIO on this board) — the brightness menu item is removed; "screen off" blanks the canvas to black instead of dimming.

## New components

### `st7789.h` / `st7789.cpp`
Direct C++ port of `st7789py.py`'s `ST77xx`/`ST7789` classes: SPI init,
hard/soft reset, `_set_color_mode`, `_set_mem_access_mode` (MADCTL/rotation),
`set_window`, `blit_buffer`, `fill_rect`, `pixel`, `hline`/`vline`/`rect`/
`line`. Synchronous only — the async (`uasyncio`) variant in the Python
source has no Arduino equivalent in play and isn't needed here.

### `canvas.h` / `canvas.cpp`
Replaces `TFT_eSprite`. An in-RAM RGB565 framebuffer class implementing
exactly the subset of the TFT_eSPI API the buddy code uses (confirmed via
grep across `buddy.cpp`, `character.cpp`, `buddies/*.cpp`, minus the
dropped clock code):

`createSprite`, `fillSprite`, `fillRect`, `drawRect`, `fillRoundRect`,
`drawRoundRect`, `drawCircle`, `fillCircle`, `drawLine`, `drawFastHLine`,
`fillTriangle`, `setTextColor`, `setTextSize`, `setCursor`, `print`/
`printf`, `pushSprite` (blits to the `ST7789` driver), `width()`/`height()`.

Font: an embedded fixed 6×8 bitmap font (public-domain glcdfont), scaled by
`setTextSize`. No text-datum/alignment support needed — `setTextDatum`/
`drawString` are only used in the clock code being dropped.

Canvas stays sized to the buddy art's native 135px-wide layout, centered
within the real 240×320 framebuffer — no rework needed across the 18
species files' hardcoded coordinates.

### `board_config.h`
Single file with all pin assignments, per the table above.

### `encoder.h` / `encoder.cpp`
Replaces `M5.BtnA`/`M5.BtnB`. Quadrature decode on CLK/DT exposed as a "B
event" (scroll transcript / next page / deny), switch (SW) click exposed
as an "A event" (approve / next screen), switch long-press opens the menu
— matching the recommended mapping. Inside the menu, rotation replaces the
previous up/down button navigation.

### NeoPixel attention indicator
`Adafruit_NeoPixel` (or equivalent), pin 8, 1 LED. Replaces the plain GPIO
LED blink used during pending-approval (`attention` state) — same blink
timing/logic as today, driving a NeoPixel color instead of toggling a GPIO.

## `main.cpp` changes

Structurally unchanged (state machine, menu, BLE status handling, GIF/
species switching) but:

- All `M5.*` calls replaced with the new APIs above.
- IMU/shake/nap, RTC-clock, beep, and battery/VBUS code paths removed.
- `DISP_INFO` battery row removed.
- Brightness menu item removed (no backlight control).
- Button-press handling (`M5.BtnA`/`M5.BtnB` state checks) replaced with encoder A/B events.

## Data flow (unchanged from original)

BLE (Nordic UART) → `data.h` JSON parsing → `TamaState` → `main.cpp` state
machine → `buddyTick()` renders the active species into the `Canvas` →
`canvas.pushSprite()` blits the framebuffer to the `ST7789` driver over
SPI. Encoder events and menu navigation modify UI state directly. Stats
persist to NVS via `Preferences`, same as today.

## Testing plan

No existing automated test suite in `claude-desktop-buddy` — it's
hardware-driven firmware, so testing stays manual/on-device, consistent
with the original project:

1. **Driver bring-up sketch** — init the `ST7789` driver directly, fill
   the screen with colors / draw a test pattern. Proves SPI wiring and the
   ported driver work before anything else is layered on.
2. **Canvas sanity check** — a small sketch exercising each `Canvas`
   primitive (rects, circles, text at different scales) against the real
   panel, eyeballed for correctness.
3. **Full firmware smoke test** — flash the complete port, pair via BLE
   from the desktop app (or nRF Connect), confirm state transitions (idle
   → busy → attention) render correctly, encoder approves/denies/scrolls,
   GIF character mode streams and displays, menu navigation works without
   the removed brightness item.

## Out of scope

- IR TX/RX (pin 23) — present on the board, unused by this port.
- MicroPython (considered and rejected — sticking with Arduino/C++ to stay
  close to the existing `claude-desktop-buddy` codebase and its
  already-working BLE stack).
