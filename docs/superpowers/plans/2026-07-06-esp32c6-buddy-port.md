# ESP32-C6 Buddy Firmware Port Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Port `claude-desktop-buddy` (Arduino/C++, M5StickC Plus) to a new
Arduino sketch targeting a generic ESP32-C6 board driving a bare ST7789
SPI LCD, with a custom C++ ST7789 driver ported from `st7789py.py`, full
feature parity with the 7-state buddy system, and hardware substitutions for
the rotary encoder / NeoPixel / no-backlight board described in `config.py`.

**Architecture:** New Arduino sketch at `esp32c6-buddy/` (sibling of
`claude-desktop-buddy/`). A custom-ported `ST7789` SPI driver talks to the
physical 240×320 panel; a global `Adafruit_GFX` `GFXcanvas16` (`spr`,
135×240 — same logical size as the original M5Stick sprite, so none of the
ported drawing math changes) is the off-screen framebuffer, centered onto
the real panel by a single offset in the blit call. Most of
`claude-desktop-buddy`'s logic (BLE bridge, JSON protocol, stats/NVS, GIF
character playback, all 18 ASCII species) ports with minimal or no changes;
M5StickC-specific pieces (IMU, AXP192 PMIC, RTC, beeper, two push-buttons)
are replaced by a rotary-encoder input module and a NeoPixel attention
indicator, or dropped outright where there's no equivalent hardware.

**Tech Stack:** arduino-cli with the `esp32:esp32` board core (Espressif's
official board index), FQBN `esp32:esp32:esp32c6`, Arduino framework,
Adafruit GFX Library (framebuffer + shape/text primitives only — no display
driver code from it), Adafruit NeoPixel, ArduinoJson, AnimatedGIF,
arduino-esp32's `BLEDevice.h` (Nordic UART Service).

## Toolchain note

PlatformIO's `espressif32` platform (checked at versions 6.7.0 and 7.0.1)
rejects `board = esp32-c6-devkitm-1` for `framework = arduino` in this
environment ("This board doesn't support arduino framework!") — the
official PlatformIO Espressif platform has fallen behind on new-chip
support. **arduino-cli with the `esp32:esp32` core (installed via
Espressif's official board manager URL,
`https://espressif.github.io/arduino-esp32/package_esp32_index.json`)
compiles `esp32:esp32:esp32c6` with the Arduino framework cleanly** — this
is the toolchain every task in this plan uses. One consequence: **Arduino
sketch builds do not recurse into subfolders** the way PlatformIO's `src/`
did, so `esp32c6-buddy/` is a flat directory of `.ino`/`.h`/`.cpp` files
(the `.ino` file must share its name with the containing folder — hence
`esp32c6-buddy/esp32c6-buddy.ino`), and there is no `buddies/` subfolder
(Task 9's species files land flat in `esp32c6-buddy/` too, and none of
their names collide with other module files).

Setup performed once for this repo (already done; a fresh machine would
need to repeat it):

```bash
brew install arduino-cli
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32
arduino-cli lib install "Adafruit GFX Library" "Adafruit NeoPixel" "AnimatedGIF" "ArduinoJson"
```

Every task's build-verification step is:
`arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy` (run from
`/Users/loc9493/proj/esp32-buddy`). Uploading/flashing and on-device
observation require a physically attached board — subagents in this
session do not have one attached; skip `arduino-cli upload -p <PORT>
--fqbn esp32:esp32:esp32c6 esp32c6-buddy` and any monitor step, note it as
skipped in the report, and rely on the compile succeeding as the
verification for that step. On-device behavior gets a real check once the
board is attached (Task 12's smoke test, run by a human with hardware).

## Global Constraints

- Board: generic ESP32-C6 dev board, `esp32:esp32` core, FQBN `esp32:esp32:esp32c6`, Arduino framework, built via arduino-cli (see Toolchain note above).
- Panel: ST7789 SPI LCD, physical resolution 240×320 (`config.py`), pins CS=18 DC=9 RST=10 SCK=6 MOSI=7 (SDA_PIN in config.py), no MISO, no backlight GPIO.
- Input: rotary encoder CLK=1 DT=0 SW=2 (`config.py`). Mapping: rotate (either direction) = "B" event (scroll/deny/confirm), click = "A" event (approve/next-screen), hold-click 600ms = menu.
- Attention indicator: 1 NeoPixel on pin 8 (`config.py`), replaces the plain GPIO LED.
- IR pins (23) present on board — out of scope, left unwired.
- Dropped entirely (no hardware, confirmed in spec): IMU (shake/dizzy, face-down/nap/energy), AXP192 battery %/VBUS/power-off, backlight PWM/brightness menu item, RTC clock-face screensaver, beep/tone feedback.
- Logical UI canvas stays 135×240 (unchanged from the original) — do not rescale any drawing coordinates; only the final blit-to-panel call gets an offset.
- No automated test suite — this is hardware-driven firmware (confirmed in spec, matches `claude-desktop-buddy`'s existing practice). Every task's test step is a manual on-device verification: flash, observe, confirm expected behavior.
- Mechanical renames required everywhere the original called `TFT_eSprite`/`TFT_eSPI` methods that `Adafruit_GFX`'s `GFXcanvas16` doesn't have: `fillSprite(c)` → `fillScreen(c)`, `createSprite(w,h)` call → delete (global object is already sized), `pushSprite(x,y)` → `displayPush()`, `setTextDatum`/`drawString` → `getTextBounds()` + `setCursor()` + `print()`.

---

## Task 1: Project scaffold — COMPLETE (done directly during plan execution, not by a dispatched implementer)

This task's original PlatformIO-based design hit the toolchain problem
described in the Toolchain note above and was redone in place. It is left
here for reference; do not re-dispatch it. State as committed:

**Files:**
- Create: `esp32c6-buddy/board_config.h`
- Create: `esp32c6-buddy/esp32c6-buddy.ino` (placeholder boot sketch, replaced fully in Task 12)

**Interfaces:**
- Produces: `board_config.h` macros consumed by every later task — `PIN_LCD_SCK`, `PIN_LCD_MOSI`, `PIN_LCD_CS`, `PIN_LCD_DC`, `PIN_LCD_RST`, `PIN_ENC_CLK`, `PIN_ENC_DT`, `PIN_ENC_SW`, `PIN_NEOPIXEL`, `NUM_LEDS`, `LCD_WIDTH`, `LCD_HEIGHT`, `UI_WIDTH`, `UI_HEIGHT`, `UI_X_OFFSET`, `UI_Y_OFFSET`.

- [x] **Step 1: Create the sketch directory**

```bash
mkdir -p /Users/loc9493/proj/esp32-buddy/esp32c6-buddy
```

- [x] **Step 2: Write `board_config.h`**

```cpp
#pragma once

// ST7789 SPI panel — pins from config.py (this board, not M5StickC Plus).
#define PIN_LCD_SCK   6
#define PIN_LCD_MOSI  7    // config.py: SDA_PIN
#define PIN_LCD_CS    18
#define PIN_LCD_DC    9
#define PIN_LCD_RST   10
// No backlight GPIO on this board — panel backlight is hardwired on.

// Physical panel resolution.
#define LCD_WIDTH   240
#define LCD_HEIGHT  320

// Logical UI canvas — unchanged from claude-desktop-buddy's 135x240 sprite.
// Centered onto the physical panel at blit time; no drawing-coordinate
// math anywhere else needs to know about the larger physical panel.
#define UI_WIDTH    135
#define UI_HEIGHT   240
#define UI_X_OFFSET ((LCD_WIDTH  - UI_WIDTH)  / 2)
#define UI_Y_OFFSET ((LCD_HEIGHT - UI_HEIGHT) / 2)

// Rotary encoder — config.py.
#define PIN_ENC_CLK  1
#define PIN_ENC_DT   0
#define PIN_ENC_SW   2

// Attention indicator — config.py.
#define PIN_NEOPIXEL 8
#define NUM_LEDS     1
```

- [x] **Step 3: Write a placeholder `esp32c6-buddy.ino` to prove the build works**

```cpp
#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("esp32c6-buddy: boot placeholder — replaced in Task 12");
}

void loop() {
  delay(1000);
}
```

- [x] **Step 4: Compile to confirm the toolchain works**

Run: `cd /Users/loc9493/proj/esp32-buddy && arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: compile succeeds (no attached board in this session — upload/monitor is a manual step for whoever has the physical board).

- [x] **Step 5: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/board_config.h esp32c6-buddy/esp32c6-buddy.ino
git commit -m "esp32c6-buddy: project scaffold and board config (arduino-cli)"
```

---

## Task 2: ST7789 SPI driver (ported from st7789py.py)

**Files:**
- Create: `esp32c6-buddy/st7789.h`
- Create: `esp32c6-buddy/st7789.cpp`
- Modify: `esp32c6-buddy/esp32c6-buddy.ino` (temporary bring-up test, replaced fully in Task 12)

**Interfaces:**
- Consumes: `board_config.h` pin macros (Task 1).
- Produces: `class ST7789` with `ST7789(SPIClass&, int8_t cs, int8_t dc, int8_t rst, int16_t width, int16_t height, int16_t xstart, int16_t ystart)`, `void init()`, `void fillRect(int16_t,int16_t,int16_t,int16_t,uint16_t)`, `void pixel(int16_t,int16_t,uint16_t)`, `void blitBuffer(const uint16_t* buffer, int16_t x, int16_t y, int16_t w, int16_t h)`, `int16_t width()`, `int16_t height()`. Consumed directly by Task 3 (`display.cpp`).

- [ ] **Step 1: Write `st7789.h`**

```cpp
#pragma once
#include <Arduino.h>
#include <SPI.h>

// Direct C++ port of st7789py.py (MicroPython ST7789 driver) for
// Arduino/ESP32. Synchronous only — the uasyncio variant in the Python
// source has no Arduino equivalent in play here.
class ST7789 {
public:
  ST7789(SPIClass& spi, int8_t cs, int8_t dc, int8_t rst,
         int16_t width, int16_t height, int16_t xstart = 0, int16_t ystart = 0);

  void init();
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
  void pixel(int16_t x, int16_t y, uint16_t color);
  // Blits a pre-encoded RGB565 buffer (big-endian per pixel, matching the
  // panel's native byte order) into the window starting at (x, y).
  void blitBuffer(const uint16_t* buffer, int16_t x, int16_t y, int16_t w, int16_t h);

  int16_t width()  const { return _width; }
  int16_t height() const { return _height; }

private:
  SPIClass& _spi;
  int8_t  _cs, _dc, _rst;
  int16_t _width, _height, _xstart, _ystart;

  void csLow()  { digitalWrite(_cs, LOW); }
  void csHigh() { digitalWrite(_cs, HIGH); }
  void dcLow()  { digitalWrite(_dc, LOW); }
  void dcHigh() { digitalWrite(_dc, HIGH); }

  void writeCommand(uint8_t cmd);
  void writeData(const uint8_t* data, size_t len);
  void hardReset();
  void softReset();
  void setColorMode(uint8_t mode);
  // rotation: 0..3, standard 0/90/180/270. BGR bit is always set — most
  // generic ST7789 breakouts are BGR-ordered panels. If first bring-up
  // shows red/blue swapped, flip the BGR bit here (see Task 2 Step 4 note).
  void setMemAccessMode(uint8_t rotation);
  void setWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
};
```

- [ ] **Step 2: Write `st7789.cpp`**

```cpp
#include "st7789.h"

// Command bytes — from st7789py.py.
static const uint8_t ST77XX_SWRESET = 0x01;
static const uint8_t ST77XX_SLPOUT  = 0x11;
static const uint8_t ST77XX_INVON   = 0x21;
static const uint8_t ST77XX_DISPON  = 0x29;
static const uint8_t ST77XX_CASET   = 0x2A;
static const uint8_t ST77XX_RASET   = 0x2B;
static const uint8_t ST77XX_RAMWR   = 0x2C;
static const uint8_t ST77XX_NORON   = 0x13;
static const uint8_t ST77XX_COLMOD  = 0x3A;
static const uint8_t ST7789_MADCTL  = 0x36;

static const uint8_t MADCTL_MY  = 0x80;
static const uint8_t MADCTL_MX  = 0x40;
static const uint8_t MADCTL_MV  = 0x20;
static const uint8_t MADCTL_BGR = 0x08;

static const uint8_t ColorMode_16bit_65K = 0x55;  // ColorMode_65K | ColorMode_16bit

ST7789::ST7789(SPIClass& spi, int8_t cs, int8_t dc, int8_t rst,
               int16_t width, int16_t height, int16_t xstart, int16_t ystart)
  : _spi(spi), _cs(cs), _dc(dc), _rst(rst),
    _width(width), _height(height), _xstart(xstart), _ystart(ystart) {}

void ST7789::writeCommand(uint8_t cmd) {
  csLow();
  dcLow();
  _spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
  _spi.transfer(cmd);
  _spi.endTransaction();
  csHigh();
}

void ST7789::writeData(const uint8_t* data, size_t len) {
  csLow();
  dcHigh();
  _spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
  _spi.transferBytes(data, nullptr, len);
  _spi.endTransaction();
  csHigh();
}

void ST7789::hardReset() {
  csLow();
  digitalWrite(_rst, HIGH); delay(50);
  digitalWrite(_rst, LOW);  delay(50);
  digitalWrite(_rst, HIGH); delay(150);
  csHigh();
}

void ST7789::softReset() {
  writeCommand(ST77XX_SWRESET);
  delay(150);
}

void ST7789::setColorMode(uint8_t mode) {
  writeCommand(ST77XX_COLMOD);
  uint8_t m = mode & 0x77;
  writeData(&m, 1);
}

void ST7789::setMemAccessMode(uint8_t rotation) {
  uint8_t value;
  switch (rotation & 3) {
    case 0:  value = 0; break;
    case 1:  value = MADCTL_MX | MADCTL_MV; break;
    case 2:  value = MADCTL_MX | MADCTL_MY; break;
    default: value = MADCTL_MY | MADCTL_MV; break;
  }
  value |= MADCTL_BGR;
  writeCommand(ST7789_MADCTL);
  writeData(&value, 1);
}

void ST7789::setWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  if (x0 > x1 || x1 >= _width)  return;
  if (y0 > y1 || y1 >= _height) return;
  x0 += _xstart; x1 += _xstart;
  y0 += _ystart; y1 += _ystart;

  uint8_t colBuf[4] = { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 };
  writeCommand(ST77XX_CASET);
  writeData(colBuf, 4);

  uint8_t rowBuf[4] = { (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1 };
  writeCommand(ST77XX_RASET);
  writeData(rowBuf, 4);

  writeCommand(ST77XX_RAMWR);
}

void ST7789::init() {
  pinMode(_cs, OUTPUT);
  pinMode(_dc, OUTPUT);
  pinMode(_rst, OUTPUT);

  hardReset();
  softReset();
  writeCommand(ST77XX_SLPOUT);

  setColorMode(ColorMode_16bit_65K);
  delay(50);
  setMemAccessMode(0);

  writeCommand(ST77XX_INVON);
  delay(10);
  writeCommand(ST77XX_NORON);
  delay(10);

  fillRect(0, 0, _width, _height, 0x0000);

  writeCommand(ST77XX_DISPON);
  delay(500);
}

void ST7789::pixel(int16_t x, int16_t y, uint16_t color) {
  setWindow(x, y, x, y);
  uint8_t buf[2] = { (uint8_t)(color >> 8), (uint8_t)color };
  writeData(buf, 2);
}

void ST7789::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  setWindow(x, y, x + w - 1, y + h - 1);
  static const size_t CHUNK_PX = 256;
  uint8_t chunk[CHUNK_PX * 2];
  uint8_t hi = color >> 8, lo = color & 0xFF;
  for (size_t i = 0; i < CHUNK_PX; i++) { chunk[i*2] = hi; chunk[i*2+1] = lo; }

  uint32_t total = (uint32_t)w * h;
  dcHigh();
  while (total > 0) {
    size_t n = total < CHUNK_PX ? total : CHUNK_PX;
    writeData(chunk, n * 2);
    total -= n;
  }
}

void ST7789::blitBuffer(const uint16_t* buffer, int16_t x, int16_t y, int16_t w, int16_t h) {
  setWindow(x, y, x + w - 1, y + h - 1);
  // GFXcanvas16 stores pixels in native (little-endian on ESP32) uint16_t;
  // the panel wants big-endian RGB565 over the wire, so swap bytes here
  // rather than at every draw call.
  static const size_t CHUNK_PX = 256;
  uint8_t chunk[CHUNK_PX * 2];
  uint32_t total = (uint32_t)w * h;
  size_t src = 0;
  dcHigh();
  while (total > 0) {
    size_t n = total < CHUNK_PX ? total : CHUNK_PX;
    for (size_t i = 0; i < n; i++) {
      uint16_t px = buffer[src + i];
      chunk[i*2]   = px >> 8;
      chunk[i*2+1] = px & 0xFF;
    }
    writeData(chunk, n * 2);
    src += n;
    total -= n;
  }
}
```

- [ ] **Step 3: Wire up a bring-up test in `esp32c6-buddy.ino`**

```cpp
#include <Arduino.h>
#include <SPI.h>
#include "board_config.h"
#include "st7789.h"

static ST7789 lcd(SPI, PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST, LCD_WIDTH, LCD_HEIGHT);

void setup() {
  Serial.begin(115200);
  delay(500);
  SPI.begin(PIN_LCD_SCK, -1 /* no MISO */, PIN_LCD_MOSI, PIN_LCD_CS);
  lcd.init();
  Serial.println("st7789 bring-up: red/green/blue/white fill test");
}

void loop() {
  lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0xF800); delay(800); // red
  lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x07E0); delay(800); // green
  lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x001F); delay(800); // blue
  lcd.fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, 0xFFFF); delay(800); // white
}
```

- [ ] **Step 4: Flash and visually verify**

Run: `cd /Users/loc9493/proj/esp32-buddy/esp32c6-buddy && arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: the panel cycles red → green → blue → white, filling the whole
screen each time, no torn/offset rows. **If red and blue appear swapped**,
the panel is RGB-ordered, not BGR — edit `setMemAccessMode()` in
`st7789.cpp` to clear `MADCTL_BGR` instead of setting it, and re-flash.

- [ ] **Step 5: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/st7789.h esp32c6-buddy/st7789.cpp esp32c6-buddy/esp32c6-buddy.ino
git commit -m "esp32c6-buddy: port ST7789 SPI driver from st7789py.py"
```

---

## Task 3: GFXcanvas16 framebuffer + display integration

**Files:**
- Create: `esp32c6-buddy/display.h`
- Create: `esp32c6-buddy/display.cpp`
- Modify: `esp32c6-buddy/esp32c6-buddy.ino` (bring-up test, replaced fully in Task 12)

**Interfaces:**
- Consumes: `ST7789` (Task 2), `board_config.h` macros.
- Produces: `extern GFXcanvas16 spr;` (the shared 135×240 UI framebuffer every later task draws into — same variable name as the original's `TFT_eSprite spr` for a minimal diff against ported files), `void displayInit()`, `void displayPush()`.

- [ ] **Step 1: Write `display.h`**

```cpp
#pragma once
#include <Adafruit_GFX.h>

// Shared 135x240 UI framebuffer — same logical size as the original
// claude-desktop-buddy TFT_eSprite, so none of the ported drawing code's
// coordinate math changes. Named `spr` to match every ported call site
// (`spr.fillRect(...)`, `spr.print(...)`, etc.) verbatim.
extern GFXcanvas16 spr;

void displayInit();  // SPI + ST7789 init
void displayPush();  // blit spr's buffer to the panel, centered
```

- [ ] **Step 2: Write `display.cpp`**

```cpp
#include "display.h"
#include "board_config.h"
#include "st7789.h"
#include <SPI.h>

GFXcanvas16 spr(UI_WIDTH, UI_HEIGHT);
static ST7789 lcd(SPI, PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST, LCD_WIDTH, LCD_HEIGHT);

void displayInit() {
  SPI.begin(PIN_LCD_SCK, -1 /* no MISO */, PIN_LCD_MOSI, PIN_LCD_CS);
  lcd.init();
}

void displayPush() {
  lcd.blitBuffer(spr.getBuffer(), UI_X_OFFSET, UI_Y_OFFSET, UI_WIDTH, UI_HEIGHT);
}
```

- [ ] **Step 3: Bring-up test in `esp32c6-buddy.ino`**

```cpp
#include <Arduino.h>
#include "display.h"

void setup() {
  Serial.begin(115200);
  delay(500);
  displayInit();

  spr.fillScreen(0x0000);
  spr.drawRect(0, 0, spr.width(), spr.height(), 0xFFFF);
  spr.fillCircle(spr.width()/2, 60, 20, 0x07E0);
  spr.fillTriangle(20, 150, 60, 100, 100, 150, 0xF800);
  spr.setTextColor(0xFFFF, 0x0000);
  spr.setTextSize(1);
  spr.setCursor(4, 200);
  spr.print("Hello ESP32-C6!");
  displayPush();

  Serial.println("canvas bring-up: rect + circle + triangle + text, centered on panel");
}

void loop() { delay(1000); }
```

- [ ] **Step 4: Flash and visually verify**

Run: `arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: a white border rect, green circle, red triangle, and the text
"Hello ESP32-C6!" appear inside a 135×240 region **centered** on the
240×320 panel (visible black margin around it), not stretched or clipped.

- [ ] **Step 5: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/display.h esp32c6-buddy/display.cpp esp32c6-buddy/esp32c6-buddy.ino
git commit -m "esp32c6-buddy: GFXcanvas16 framebuffer centered on physical panel"
```

---

## Task 4: Rotary encoder driver

**Files:**
- Create: `esp32c6-buddy/encoder.h`
- Create: `esp32c6-buddy/encoder.cpp`
- Modify: `esp32c6-buddy/esp32c6-buddy.ino` (bring-up test, replaced fully in Task 12)

**Interfaces:**
- Consumes: `board_config.h` (`PIN_ENC_CLK`, `PIN_ENC_DT`, `PIN_ENC_SW`).
- Produces: `void encoderInit()`, `void encoderTick()` (call once per `loop()` iteration), `int8_t encoderReadDelta()` (net detents since last call, positive = one rotation direction, resets to 0 on read — **call exactly once per loop iteration** and store the result in a local, since a second call in the same iteration always returns 0), `bool encoderSwPressed()`, `bool encoderSwWasPressed()`, `bool encoderSwWasReleased()`, `bool encoderSwPressedFor(uint32_t ms)`.

- [ ] **Step 1: Write `encoder.h`**

```cpp
#pragma once
#include <stdint.h>

void encoderInit();

// Call once per loop() iteration, before reading any other encoder state.
void encoderTick();

// Net rotation detents since the last call (sign = direction). Resets to
// zero after every read — call this exactly once per loop() iteration and
// reuse the returned value; a second call in the same iteration returns 0.
int8_t encoderReadDelta();

// Switch (SW) state — mirrors the isPressed/wasPressed/wasReleased/
// pressedFor surface the original M5.BtnA code already calls.
bool encoderSwPressed();
bool encoderSwWasPressed();
bool encoderSwWasReleased();
bool encoderSwPressedFor(uint32_t ms);
```

- [ ] **Step 2: Write `encoder.cpp`**

```cpp
#include "encoder.h"
#include "board_config.h"
#include <Arduino.h>

// --- rotation: CLK-falling-edge decode, direction read from DT ---------
// Debounced by ignoring edges within 1ms of the last accepted one. This is
// a simple two-pin decode (not a full quadrature state machine) — accurate
// enough for a menu-navigation encoder, not for high-speed jog wheels.
static volatile int8_t  _delta = 0;
static volatile uint32_t _lastEdgeUs = 0;

static void IRAM_ATTR onClkChange() {
  uint32_t now = micros();
  if (now - _lastEdgeUs < 1000) return;
  _lastEdgeUs = now;
  if (digitalRead(PIN_ENC_CLK) == LOW) {
    if (digitalRead(PIN_ENC_DT) == HIGH) _delta++;
    else                                  _delta--;
  }
}

int8_t encoderReadDelta() {
  noInterrupts();
  int8_t d = _delta;
  _delta = 0;
  interrupts();
  return d;
}

// --- switch: polled debounce, mirrors M5.BtnA's event surface ---------
static bool     _swState      = false;  // debounced, true = pressed
static bool     _swRaw        = false;
static uint32_t _swChangeMs   = 0;
static uint32_t _swPressedMs  = 0;
static bool     _swPressedEvt = false;
static bool     _swReleasedEvt = false;
static const uint32_t DEBOUNCE_MS = 30;

void encoderInit() {
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT,  INPUT_PULLUP);
  pinMode(PIN_ENC_SW,  INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), onClkChange, CHANGE);
}

void encoderTick() {
  _swPressedEvt = false;
  _swReleasedEvt = false;

  bool raw = digitalRead(PIN_ENC_SW) == LOW;  // active-low
  uint32_t now = millis();
  if (raw != _swRaw) { _swRaw = raw; _swChangeMs = now; }
  if (now - _swChangeMs >= DEBOUNCE_MS && raw != _swState) {
    _swState = raw;
    if (_swState) { _swPressedMs = now; _swPressedEvt = true; }
    else          { _swReleasedEvt = true; }
  }
}

bool encoderSwPressed()     { return _swState; }
bool encoderSwWasPressed()  { return _swPressedEvt; }
bool encoderSwWasReleased() { return _swReleasedEvt; }
bool encoderSwPressedFor(uint32_t ms) {
  return _swState && (millis() - _swPressedMs) >= ms;
}
```

- [ ] **Step 3: Bring-up test in `esp32c6-buddy.ino`**

```cpp
#include <Arduino.h>
#include "encoder.h"

void setup() {
  Serial.begin(115200);
  delay(500);
  encoderInit();
  Serial.println("encoder bring-up: rotate and click, watch Serial");
}

void loop() {
  encoderTick();
  int8_t d = encoderReadDelta();
  if (d != 0) Serial.printf("rotate: %d\n", d);
  if (encoderSwWasPressed())  Serial.println("click: pressed");
  if (encoderSwWasReleased()) Serial.println("click: released");
  if (encoderSwPressedFor(600)) Serial.println("click: held 600ms+");
  delay(16);
}
```

- [ ] **Step 4: Flash and verify on the serial monitor**

Run: `arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: rotating the encoder one detent clockwise prints `rotate: 1`
(or `-1` — note whichever direction is positive, it doesn't matter which,
since the firmware treats all rotation as one undifferentiated "B" event),
clicking prints `pressed` then `released`, holding prints `held 600ms+`
repeatedly while held.

- [ ] **Step 5: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/encoder.h esp32c6-buddy/encoder.cpp esp32c6-buddy/esp32c6-buddy.ino
git commit -m "esp32c6-buddy: rotary encoder input driver"
```

---

## Task 5: NeoPixel attention indicator

**Files:**
- Create: `esp32c6-buddy/attention_led.h`
- Create: `esp32c6-buddy/attention_led.cpp`
- Modify: `esp32c6-buddy/esp32c6-buddy.ino` (bring-up test, replaced fully in Task 12)

**Interfaces:**
- Consumes: `board_config.h` (`PIN_NEOPIXEL`, `NUM_LEDS`).
- Produces: `void attentionLedInit()`, `void attentionLedSet(bool on)` (solid red when on, off otherwise — replaces the original's plain-GPIO LED pulse).

- [ ] **Step 1: Write `attention_led.h`**

```cpp
#pragma once

void attentionLedInit();
void attentionLedSet(bool on);
```

- [ ] **Step 2: Write `attention_led.cpp`**

```cpp
#include "attention_led.h"
#include "board_config.h"
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel strip(NUM_LEDS, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);

void attentionLedInit() {
  strip.begin();
  strip.setBrightness(40);
  strip.show();
}

void attentionLedSet(bool on) {
  strip.setPixelColor(0, on ? strip.Color(255, 0, 0) : 0);
  strip.show();
}
```

- [ ] **Step 3: Bring-up test in `esp32c6-buddy.ino`**

```cpp
#include <Arduino.h>
#include "attention_led.h"

void setup() {
  Serial.begin(115200);
  delay(500);
  attentionLedInit();
  Serial.println("neopixel bring-up: blinking red at 400ms");
}

void loop() {
  attentionLedSet((millis() / 400) % 2 == 0);
  delay(16);
}
```

- [ ] **Step 4: Flash and visually verify**

Run: `arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: the NeoPixel blinks solid red on/off roughly every 400ms.

- [ ] **Step 5: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/attention_led.h esp32c6-buddy/attention_led.cpp esp32c6-buddy/esp32c6-buddy.ino
git commit -m "esp32c6-buddy: NeoPixel attention indicator"
```

---

## Task 6: Port BLE bridge unchanged

**Files:**
- Create: `esp32c6-buddy/ble_bridge.h` (copy of `claude-desktop-buddy/src/ble_bridge.h`)
- Create: `esp32c6-buddy/ble_bridge.cpp` (copy of `claude-desktop-buddy/src/ble_bridge.cpp`)
- Modify: `esp32c6-buddy/esp32c6-buddy.ino` (bring-up test, replaced fully in Task 12)

**Interfaces:**
- Produces: `void bleInit(const char* deviceName)`, `bool bleConnected()`, `bool bleSecure()`, `uint32_t blePasskey()`, `void bleClearBonds()`, `size_t bleAvailable()`, `int bleRead()`, `size_t bleWrite(const uint8_t*, size_t)` — used by Task 7 (`data.h`) and Task 12 (`main.cpp`).

`ble_bridge.cpp/h` are already hardware-agnostic (arduino-esp32's `BLEDevice.h`, `BLEServer`, `BLECharacteristic`, `esp_read_mac` — no M5Stick-specific calls). Copy them verbatim; the only risk is whether `BLEDevice.h` is available for the C6 target in the installed `esp32:esp32` core (3.3.10, installed per the Toolchain note) — confirm by compiling in Step 3 below.

- [ ] **Step 1: Copy the files verbatim**

```bash
cp /Users/loc9493/proj/esp32-buddy/claude-desktop-buddy/src/ble_bridge.h \
   /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/ble_bridge.h
cp /Users/loc9493/proj/esp32-buddy/claude-desktop-buddy/src/ble_bridge.cpp \
   /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/ble_bridge.cpp
```

- [ ] **Step 2: Bring-up test in `esp32c6-buddy.ino`**

```cpp
#include <Arduino.h>
#include "ble_bridge.h"

void setup() {
  Serial.begin(115200);
  delay(500);
  bleInit("Claude-TEST");
  Serial.println("ble bring-up: advertising as Claude-TEST, connect with nRF Connect");
}

void loop() {
  static bool wasConnected = false;
  bool connected = bleConnected();
  if (connected != wasConnected) {
    Serial.printf("ble: %s\n", connected ? "connected" : "disconnected");
    wasConnected = connected;
  }
  while (bleAvailable()) {
    int c = bleRead();
    if (c < 0) break;
    Serial.printf("rx: %c\n", (char)c);
    if (c == '\n') bleWrite((const uint8_t*)"ack\n", 4);
  }
  delay(16);
}
```

- [ ] **Step 3: Build, flash, and verify with a BLE scanner app**

Run: `arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: build succeeds (confirms `BLEDevice.h` compiles for the C6
target — if it fails here, the arduino-esp32 core version needs pinning;
check the espressif32 platform release notes for C6 BLE support). Using
nRF Connect (or similar), scan for "Claude-TEST", connect, write a line of
text ending in `\n` to the RX characteristic, confirm you receive `ack`
back on the TX characteristic/notify.

- [ ] **Step 4: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/ble_bridge.h esp32c6-buddy/ble_bridge.cpp esp32c6-buddy/esp32c6-buddy.ino
git commit -m "esp32c6-buddy: port BLE bridge (Nordic UART) unchanged"
```

---

## Task 7: Port data.h and xfer.h (remove RTC time-sync)

**Files:**
- Create: `esp32c6-buddy/xfer.h` (copy of `claude-desktop-buddy/src/xfer.h`, unchanged)
- Create: `esp32c6-buddy/data.h` (copy of `claude-desktop-buddy/src/data.h`, edited)

**Interfaces:**
- Consumes: `ble_bridge.h` (Task 6), `xfer.h`.
- Produces: `struct TamaState`, `void dataSetDemo(bool)`, `bool dataDemo()`, `bool dataConnected()`, `bool dataBtActive()`, `const char* dataScenarioName()`, `void dataPoll(TamaState*)` — consumed by Task 10 (`buddy.cpp`) and Task 12 (`main.cpp`). Note `dataRtcValid()` is removed — it had no callers left once the RTC clock feature is dropped.

- [ ] **Step 1: Copy `xfer.h` verbatim**

```bash
cp /Users/loc9493/proj/esp32-buddy/claude-desktop-buddy/src/xfer.h \
   /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/xfer.h
```

- [ ] **Step 2: Copy `data.h` and remove the RTC time-sync block**

```bash
cp /Users/loc9493/proj/esp32-buddy/claude-desktop-buddy/src/data.h \
   /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/data.h
```

Then, in `esp32c6-buddy/data.h`, delete this block (it sets `M5.Rtc`,
which no longer exists — the RTC clock-face feature is dropped):

```cpp
// Set true once the bridge sends a time sync — until then the RTC may
// hold whatever was on the coin cell (or 2000-01-01 if it lost power).
static bool _rtcValid = false;
inline bool dataRtcValid() { return _rtcValid; }
```

And delete this block from inside `_applyJson()`:

```cpp
  // Bridge sends {"time":[epoch_sec, tz_offset_sec]}; gmtime_r on the
  // adjusted epoch yields local components including weekday.
  JsonArray t = doc["time"];
  if (!t.isNull() && t.size() == 2) {
    time_t local = (time_t)t[0].as<uint32_t>() + (int32_t)t[1];
    struct tm lt; gmtime_r(&local, &lt);
    RTC_TimeTypeDef tm = { (uint8_t)lt.tm_hour, (uint8_t)lt.tm_min, (uint8_t)lt.tm_sec };
    RTC_DateTypeDef dt = { (uint8_t)lt.tm_wday, (uint8_t)(lt.tm_mon + 1),
                           (uint8_t)lt.tm_mday, (uint16_t)(lt.tm_year + 1900) };
    M5.Rtc.SetTime(&tm);
    M5.Rtc.SetDate(&dt);
    extern uint32_t _clkLastRead;
    _clkLastRead = 0;   // force re-read so _clkDt and _rtcValid agree
    _rtcValid = true;
    _lastLiveMs = millis();
    return;
  }
```

- [ ] **Step 3: Verify the edited file has no leftover M5/RTC references**

Run: `grep -n 'M5\.\|RTC_\|_rtcValid\|dataRtcValid' /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/data.h`
Expected: no output.

- [ ] **Step 4: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/xfer.h esp32c6-buddy/data.h
git commit -m "esp32c6-buddy: port data.h + xfer.h, drop RTC time-sync"
```

This task has no standalone build/flash test — `data.h` is a header
consumed by `main.cpp`, which isn't assembled until Task 12. It gets
exercised end-to-end in Task 12's full smoke test.

---

## Task 8: Port stats.h (remove clock/energy/nap fields)

**Files:**
- Create: `esp32c6-buddy/stats.h` (copy of `claude-desktop-buddy/src/stats.h`, edited)

**Interfaces:**
- Produces: everything `claude-desktop-buddy/src/stats.h` produces **except** `statsOnNapEnd`, `statsOnWake`, `statsEnergyTier`, and the `Settings.clockRot` field / its settings-menu row — all now dead since IMU-based nap and the RTC clock face are dropped. Consumed by Task 10 (`buddy.cpp`) and Task 12 (`main.cpp`).

- [ ] **Step 1: Copy `stats.h`**

```bash
cp /Users/loc9493/proj/esp32-buddy/claude-desktop-buddy/src/stats.h \
   /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/stats.h
```

- [ ] **Step 2: Remove the `napSeconds` field and nap-ending function**

Change:
```cpp
struct Stats {
  uint32_t napSeconds;       // cumulative face-down time
  uint16_t approvals;
```
to:
```cpp
struct Stats {
  uint16_t approvals;
```

Change (in `statsLoad()`):
```cpp
  _prefs.begin("buddy", true);
  _stats.napSeconds = _prefs.getUInt("nap", 0);
  _stats.approvals  = _prefs.getUShort("appr", 0);
```
to:
```cpp
  _prefs.begin("buddy", true);
  _stats.approvals  = _prefs.getUShort("appr", 0);
```

Change (in `statsSave()`):
```cpp
  _prefs.begin("buddy", false);
  _prefs.putUInt("nap", _stats.napSeconds);
  _prefs.putUShort("appr", _stats.approvals);
```
to:
```cpp
  _prefs.begin("buddy", false);
  _prefs.putUShort("appr", _stats.approvals);
```

Delete entirely:
```cpp
inline void statsOnNapEnd(uint32_t seconds) {
  _stats.napSeconds += seconds;
  _dirty = true; statsSave();
}
```

- [ ] **Step 3: Remove the energy-tier mechanic (depended on nap-refill, which no longer exists)**

Delete entirely:
```cpp
// Energy: starts at 3/5 on boot, tops up to full on nap end, drains 1 tier per 2h.
static uint32_t _lastNapEndMs = 0;
static uint8_t  _energyAtNap  = 3;

inline void statsOnWake() { _lastNapEndMs = millis(); _energyAtNap = 5; }

inline uint8_t statsEnergyTier() {
  uint32_t hoursSince = (millis() - _lastNapEndMs) / 3600000;
  int8_t e = (int8_t)_energyAtNap - (int8_t)(hoursSince / 2);
  if (e < 0) e = 0; if (e > 5) e = 5;
  return (uint8_t)e;
}
```

- [ ] **Step 4: Remove `clockRot` from `Settings` (RTC clock face is dropped)**

Change:
```cpp
struct Settings {
  bool sound;
  bool bt;
  bool wifi;     // placeholder — no WiFi stack linked yet, just stores the pref
  bool led;
  bool hud;
  uint8_t clockRot;  // 0=auto 1=portrait 2=landscape
};

static Settings _settings = { true, true, false, true, true, 0 };
```
to:
```cpp
struct Settings {
  bool bt;
  bool wifi;     // placeholder — no WiFi stack linked yet, just stores the pref
  bool led;
  bool hud;
};

static Settings _settings = { true, false, true, true };
```

(`sound` is also removed here — the beeper hardware is gone, see Task 12.)

Change `settingsLoad()`:
```cpp
inline void settingsLoad() {
  _prefs.begin("buddy", true);
  _settings.sound = _prefs.getBool("s_snd", true);
  _settings.bt    = _prefs.getBool("s_bt",  true);
  _settings.wifi  = _prefs.getBool("s_wifi",false);
  _settings.led   = _prefs.getBool("s_led", true);
  _settings.hud      = _prefs.getBool("s_hud", true);
  _settings.clockRot = _prefs.getUChar("s_crot", 0);
  if (_settings.clockRot > 2) _settings.clockRot = 0;
  _prefs.end();
}
```
to:
```cpp
inline void settingsLoad() {
  _prefs.begin("buddy", true);
  _settings.bt    = _prefs.getBool("s_bt",  true);
  _settings.wifi  = _prefs.getBool("s_wifi",false);
  _settings.led   = _prefs.getBool("s_led", true);
  _settings.hud   = _prefs.getBool("s_hud", true);
  _prefs.end();
}
```

Change `settingsSave()`:
```cpp
inline void settingsSave() {
  _prefs.begin("buddy", false);
  _prefs.putBool("s_snd", _settings.sound);
  _prefs.putBool("s_bt",  _settings.bt);
  _prefs.putBool("s_wifi",_settings.wifi);
  _prefs.putBool("s_led", _settings.led);
  _prefs.putBool("s_hud", _settings.hud);
  _prefs.putUChar("s_crot", _settings.clockRot);
  _prefs.end();
}
```
to:
```cpp
inline void settingsSave() {
  _prefs.begin("buddy", false);
  _prefs.putBool("s_bt",  _settings.bt);
  _prefs.putBool("s_wifi",_settings.wifi);
  _prefs.putBool("s_led", _settings.led);
  _prefs.putBool("s_hud", _settings.hud);
  _prefs.end();
}
```

- [ ] **Step 5: Verify no leftover references**

Run: `grep -n 'napSeconds\|statsOnNapEnd\|statsEnergyTier\|statsOnWake\|clockRot\|\.sound\|s_snd\|s_crot' /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/stats.h`
Expected: no output.

- [ ] **Step 6: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/stats.h
git commit -m "esp32c6-buddy: port stats.h, drop clock/energy/nap/sound fields"
```

No standalone test — exercised in Task 12's full smoke test (approvals/
denials/level-up/mood still need to work correctly on-device there).

---

## Task 9: Port ASCII species files + buddy_common.h

**Files:**
- Create: `esp32c6-buddy/buddy_common.h` (copy, unchanged)
- Create: `esp32c6-buddy/*.cpp` (18 species files, copied flat — no `buddies/` subfolder, per the Toolchain note: Arduino sketch builds don't recurse into subfolders — with one mechanical edit each)

**Interfaces:**
- Produces: unchanged — each species file still defines its `Species` table entry with 7 `StateFn`s, matching `buddy.h`'s `Species` struct (Task 10).

Every one of the 18 species files only touches the display through
`buddy_common.h`'s helpers (`buddyPrintLine`, `buddyPrintSprite`,
`buddySetCursor`, `buddySetColor`, `buddyPrint`) — none of them call
`spr.` directly (confirmed: `grep -l 'spr\.' buddies/*.cpp` in the
original returns nothing) and none use any M5-specific symbol beyond a
stray `#include <M5StickCPlus.h>` line pulled in only for the `TFT_eSprite`
type they never actually reference. So porting all 18 is one mechanical
edit, not 18 separate hand-edits.

- [ ] **Step 1: Copy `buddy_common.h` unchanged**

```bash
cp /Users/loc9493/proj/esp32-buddy/claude-desktop-buddy/src/buddy_common.h \
   /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/buddy_common.h
```

- [ ] **Step 2: Copy all 18 species files flat (no `buddies/` subfolder), strip the unused M5 include, and fix the now-flat include paths**

The originals include `"../buddy_common.h"` and `"../buddy.h"` (relative to
the `buddies/` subfolder they used to live in). Since the destination here
is flat — `buddy_common.h`/`buddy.h` sit in the *same* directory as these
species files, not one level up — those includes must drop the `../` or
every one of the 18 files fails to compile with "file not found".

```bash
cp /Users/loc9493/proj/esp32-buddy/claude-desktop-buddy/src/buddies/*.cpp \
   /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/
sed -i '' \
  -e '/#include <M5StickCPlus.h>/d' \
  -e 's#include "\.\./buddy_common\.h"#include "buddy_common.h"#' \
  -e 's#include "\.\./buddy\.h"#include "buddy.h"#' \
  /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/{capybara,duck,goose,blob,cat,dragon,octopus,owl,penguin,turtle,snail,ghost,axolotl,cactus,robot,rabbit,mushroom,chonk}.cpp
```

- [ ] **Step 3: Verify the edit landed on all 18 files and nothing else changed**

Run: `grep -l 'M5StickCPlus\|\.\./buddy' /Users/loc9493/proj/esp32-buddy/esp32c6-buddy/{capybara,duck,goose,blob,cat,dragon,octopus,owl,penguin,turtle,snail,ghost,axolotl,cactus,robot,rabbit,mushroom,chonk}.cpp`
Expected: no output (no `M5StickCPlus` include and no `../buddy` relative-include left in any of the 18 files).

Run: `diff -rq /Users/loc9493/proj/esp32-buddy/claude-desktop-buddy/src/buddies /Users/loc9493/proj/esp32-buddy/esp32c6-buddy --exclude='*.h'`
(Compare by filename rather than directory structure since the destination is flat — or just diff each pair individually if this doesn't line up cleanly.) Expected: 18 differing-file reports, each showing only the one deleted include line, and no files silently unchanged or missed.

- [ ] **Step 4: Compile-check that nothing else in the sketch broke**

Run: `cd /Users/loc9493/proj/esp32-buddy && arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: still fails to link (no `setup()`/`loop()` symbols yet, expected until Task 12) but must **not** show errors from any of the 18 species `.cpp` files or `buddy_common.h` — check the compiler output specifically for those file names.

- [ ] **Step 5: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/buddy_common.h esp32c6-buddy/capybara.cpp esp32c6-buddy/duck.cpp esp32c6-buddy/goose.cpp esp32c6-buddy/blob.cpp esp32c6-buddy/cat.cpp esp32c6-buddy/dragon.cpp esp32c6-buddy/octopus.cpp esp32c6-buddy/owl.cpp esp32c6-buddy/penguin.cpp esp32c6-buddy/turtle.cpp esp32c6-buddy/snail.cpp esp32c6-buddy/ghost.cpp esp32c6-buddy/axolotl.cpp esp32c6-buddy/cactus.cpp esp32c6-buddy/robot.cpp esp32c6-buddy/rabbit.cpp esp32c6-buddy/mushroom.cpp esp32c6-buddy/chonk.cpp
git commit -m "esp32c6-buddy: port buddy_common.h + all 18 ASCII species files"
```

No standalone test — these are pure functions rendering into `spr` via
`buddy.cpp`'s helpers (Task 10); exercised together in Task 12's smoke
test (cycling through species).

---

## Task 10: Port buddy.h / buddy.cpp (drop TFT_eSPI retarget)

**Files:**
- Create: `esp32c6-buddy/buddy.h`
- Create: `esp32c6-buddy/buddy.cpp`

**Interfaces:**
- Consumes: `spr` (Task 3, `display.h`), `stats.h` (Task 8, for `speciesIdxLoad`/`speciesIdxSave`).
- Produces: `void buddyInit()`, `void buddyTick(uint8_t personaState)`, `void buddyInvalidate()`, `void buddySetSpecies(const char*)`, `void buddySetSpeciesIdx(uint8_t)`, `void buddyNextSpecies()`, `void buddySetPeek(bool)`, `uint8_t buddySpeciesIdx()`, `uint8_t buddySpeciesCount()`, `const char* buddySpeciesName()`. **`buddyRenderTo()` is removed** — it existed only to retarget rendering onto `M5.Lcd` for the landscape clock face, which is dropped.

- [ ] **Step 1: Write `buddy.h`**

```cpp
#pragma once
#include <stdint.h>

// Multi-species ASCII buddy renderer. Each species lives in its own
// <name>.cpp file and exposes 7 state functions matching the PersonaState
// enum order: sleep, idle, busy, attention, celebrate, dizzy, heart.
void buddyInit();
void buddyTick(uint8_t personaState);
void buddyInvalidate();
void buddySetSpecies(const char* name);
void buddySetSpeciesIdx(uint8_t idx);
void buddyNextSpecies();
void buddySetPeek(bool peek);
uint8_t buddySpeciesIdx();
uint8_t buddySpeciesCount();
const char* buddySpeciesName();

// Per-species state function: takes the global tickCount and renders
// the buddy + any overlays for the current state into the shared canvas.
typedef void (*StateFn)(uint32_t t);

struct Species {
  const char* name;
  uint16_t bodyColor;
  StateFn states[7];   // index by PersonaState (0=sleep .. 6=heart)
};
```

- [ ] **Step 2: Write `buddy.cpp`**

```cpp
#include "buddy.h"
#include "buddy_common.h"
#include "display.h"
#include <string.h>

// Mirrors PersonaState in main.cpp
enum { B_SLEEP, B_IDLE, B_BUSY, B_ATTENTION, B_CELEBRATE, B_DIZZY, B_HEART };

// ──────────────── shared geometry ────────────────
const int BUDDY_X_CENTER = 67;
const int BUDDY_CANVAS_W = 135;
const int BUDDY_Y_BASE   = 30;
const int BUDDY_Y_OVERLAY = 6;
const int BUDDY_CHAR_W   = 6;
const int BUDDY_CHAR_H   = 8;

// ──────────────── shared colors ────────────────
const uint16_t BUDDY_BG     = 0x0000;
const uint16_t BUDDY_HEART  = 0xF810;
const uint16_t BUDDY_DIM    = 0x8410;
const uint16_t BUDDY_YEL    = 0xFFE0;
const uint16_t BUDDY_WHITE  = 0xFFFF;
const uint16_t BUDDY_CYAN   = 0x07FF;
const uint16_t BUDDY_GREEN  = 0x07E0;
const uint16_t BUDDY_PURPLE = 0xA01F;
const uint16_t BUDDY_RED    = 0xF800;
const uint16_t BUDDY_BLUE   = 0x041F;

// ──────────────── shared rendering helpers ────────────────
// 2× on home screen, 1× in peek (PET/INFO). Species art is space-padded
// to a fixed width for alignment at 1×; at 2× we trim and re-center per
// line so the padding doesn't push ink off-screen.
static uint8_t _scale = 1;

void buddyPrintLine(const char* line, int yPx, uint16_t color, int xOff) {
  int len = strlen(line);
  if (_scale > 1) {
    while (len && line[len-1] == ' ') len--;
    while (len && *line == ' ')       { line++; len--; }
  }
  int w = len * BUDDY_CHAR_W * _scale;
  int x = BUDDY_X_CENTER - w / 2 + xOff * _scale;
  spr.setTextColor(color, BUDDY_BG);
  spr.setCursor(x, yPx);
  for (int i = 0; i < len; i++) spr.print(line[i]);
}

void buddyPrintSprite(const char* const* lines, uint8_t nLines, int yOffset, uint16_t color, int xOff) {
  spr.setTextSize(_scale);
  int yBase = BUDDY_Y_BASE * _scale - (_scale - 1) * 14;
  for (uint8_t i = 0; i < nLines; i++) {
    buddyPrintLine(lines[i], yBase + (yOffset + i * BUDDY_CHAR_H) * _scale, color, xOff);
  }
}

// Species pass 1× coords (relative to BUDDY_X_CENTER / BUDDY_Y_OVERLAY);
// transform here so all 18 species files stay scale-agnostic.
void buddySetCursor(int x, int y) {
  spr.setCursor(BUDDY_X_CENTER + (x - BUDDY_X_CENTER) * _scale, y * _scale);
}
void buddySetColor(uint16_t fg)   { spr.setTextColor(fg, BUDDY_BG); }
void buddyPrint(const char* s)    { spr.setTextSize(_scale); spr.print(s); }

// ──────────────── species registry ────────────────
extern const Species CAPYBARA_SPECIES;
extern const Species DUCK_SPECIES;
extern const Species GOOSE_SPECIES;
extern const Species BLOB_SPECIES;
extern const Species CAT_SPECIES;
extern const Species DRAGON_SPECIES;
extern const Species OCTOPUS_SPECIES;
extern const Species OWL_SPECIES;
extern const Species PENGUIN_SPECIES;
extern const Species TURTLE_SPECIES;
extern const Species SNAIL_SPECIES;
extern const Species GHOST_SPECIES;
extern const Species AXOLOTL_SPECIES;
extern const Species CACTUS_SPECIES;
extern const Species ROBOT_SPECIES;
extern const Species RABBIT_SPECIES;
extern const Species MUSHROOM_SPECIES;
extern const Species CHONK_SPECIES;

static const Species* SPECIES_TABLE[] = {
  &CAPYBARA_SPECIES, &DUCK_SPECIES, &GOOSE_SPECIES, &BLOB_SPECIES,
  &CAT_SPECIES, &DRAGON_SPECIES, &OCTOPUS_SPECIES, &OWL_SPECIES,
  &PENGUIN_SPECIES, &TURTLE_SPECIES, &SNAIL_SPECIES, &GHOST_SPECIES,
  &AXOLOTL_SPECIES, &CACTUS_SPECIES, &ROBOT_SPECIES, &RABBIT_SPECIES,
  &MUSHROOM_SPECIES, &CHONK_SPECIES,
};
static const uint8_t N_SPECIES = sizeof(SPECIES_TABLE) / sizeof(SPECIES_TABLE[0]);
static uint8_t currentSpeciesIdx = 0;

// ──────────────── tick state ────────────────
static uint32_t tickCount  = 0;
static uint32_t nextTickAt = 0;
static const uint32_t TICK_MS = 200;

#include "stats.h"

void buddyInit() {
  tickCount = 0;
  nextTickAt = 0;
  uint8_t saved = speciesIdxLoad();
  if (saved < N_SPECIES) currentSpeciesIdx = saved;
}

void buddySetSpeciesIdx(uint8_t idx) {
  if (idx < N_SPECIES) currentSpeciesIdx = idx;
}

void buddySetSpecies(const char* name) {
  for (uint8_t i = 0; i < N_SPECIES; i++) {
    if (strcmp(SPECIES_TABLE[i]->name, name) == 0) {
      currentSpeciesIdx = i;
      return;
    }
  }
}

const char* buddySpeciesName() {
  return SPECIES_TABLE[currentSpeciesIdx]->name;
}

uint8_t buddySpeciesCount() { return N_SPECIES; }

uint8_t buddySpeciesIdx() { return currentSpeciesIdx; }

void buddyNextSpecies() {
  currentSpeciesIdx = (currentSpeciesIdx + 1) % N_SPECIES;
  speciesIdxSave(currentSpeciesIdx);
}

// Only redraw when tickCount actually changes — animations run at TICK_MS
// (5 fps), the loop runs much faster, and the redraw is identical between
// ticks. State changes also need a redraw even mid-tick so transitions
// appear instantly.
static uint8_t lastDrawnState = 0xFF;
static uint8_t lastDrawnSpecies = 0xFF;
void buddyInvalidate() { lastDrawnState = 0xFF; }

void buddySetPeek(bool peek) {
  uint8_t s = peek ? 1 : 2;
  if (s == _scale) return;
  _scale = s;
  buddyInvalidate();
}

void buddyTick(uint8_t personaState) {
  uint32_t now = millis();
  bool ticked = false;
  if ((int32_t)(now - nextTickAt) >= 0) {
    nextTickAt = now + TICK_MS;
    tickCount++;
    ticked = true;
  }

  if (personaState >= 7) personaState = B_IDLE;
  if (!ticked && personaState == lastDrawnState
              && currentSpeciesIdx == lastDrawnSpecies) {
    return;
  }
  lastDrawnState = personaState;
  lastDrawnSpecies = currentSpeciesIdx;

  // Clear the whole render strip — at 2× the body reaches y≈126, at 1× ≈82.
  spr.fillRect(0, 0, BUDDY_CANVAS_W,
               (BUDDY_Y_BASE + 5 * BUDDY_CHAR_H + 12) * _scale, BUDDY_BG);

  const Species* sp = SPECIES_TABLE[currentSpeciesIdx];
  if (sp->states[personaState]) sp->states[personaState](tickCount);
}
```

- [ ] **Step 3: Verify it compiles standalone against the rest of the project so far**

Run: `cd /Users/loc9493/proj/esp32-buddy/esp32c6-buddy && arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
(This will fail to *link* until Task 12 provides `main.cpp`'s `setup()`/
`loop()`, but should not error on `buddy.cpp`/`buddy_common.h`/species
files themselves — check the build log for errors specifically in those
translation units.)
Expected: no compiler errors mentioning `buddy.cpp`, `buddy_common.h`, or
any file under `buddies/`.

- [ ] **Step 4: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/buddy.h esp32c6-buddy/buddy.cpp
git commit -m "esp32c6-buddy: port buddy.h/buddy.cpp, drop TFT_eSPI retarget"
```

---

## Task 11: Port character.h / character.cpp (GIF character packs)

**Files:**
- Create: `esp32c6-buddy/character.h`
- Create: `esp32c6-buddy/character.cpp`

**Interfaces:**
- Consumes: `spr` (Task 3), `AnimatedGIF` library, `LittleFS`, `ArduinoJson`.
- Produces: `bool characterInit(const char* name)`, `bool characterLoaded()`, `void characterSetState(uint8_t)`, `void characterTick()`, `void characterInvalidate()`, `void characterClose()`, `void characterSetPeek(bool)`, `const Palette& characterPalette()`, `struct Palette { uint16_t body, bg, text, textDim, ink; }`. **`characterRenderTo()` is removed** — same reason as `buddyRenderTo()` (Task 10): it only existed for the dropped landscape clock face.

- [ ] **Step 1: Write `character.h`**

```cpp
#pragma once
#include <stdint.h>

struct Palette {
  uint16_t body, bg, text, textDim, ink;
};

// Call after displayInit(). Mounts LittleFS, reads
// /characters/<name>/manifest.json, parses colors, caches GIF paths.
bool characterInit(const char* name);
bool characterLoaded();

// 0..6: sleep, idle, busy, attention, celebrate, dizzy, heart.
// Closes current GIF, opens the one for this state. No-op if same state.
void characterSetState(uint8_t state);

// Advances timing; if it's time for the next frame, decodes it into the
// canvas. Call every loop iteration. Does nothing if not loaded.
void characterTick();
void characterInvalidate();
void characterClose();   // close GIF + clear loaded flag; FS stays mounted

// Peek mode renders the GIF at half scale, centered in the info-panel
// header strip; off renders full-size centered in the upper home area.
void characterSetPeek(bool peek);

const Palette& characterPalette();
```

- [ ] **Step 2: Write `character.cpp`**

```cpp
#include "character.h"
#include "display.h"
#include <LittleFS.h>
#include <AnimatedGIF.h>
#include <ArduinoJson.h>

static const char* STATE_NAMES[] = {
  "sleep", "idle", "busy", "attention", "celebrate", "dizzy", "heart"
};
static const uint8_t N_STATES = 7;

// Text mode: manifest has "mode":"text", states contain {frames:[...],delay:N}.
// Frames are short strings rendered at text size 2, centered. No GIF pipeline.
struct TextState {
  char     frames[8][20];
  uint8_t  nFrames;
  uint16_t delayMs;
};
static TextState textStates[N_STATES];
static bool      textMode = false;
static uint8_t   textFrame = 0;
static uint32_t  textNext = 0;

static bool    loaded = false;
static Palette pal = { 0xC2A6, 0x0000, 0xFFFF, 0x8410, 0x0000 };
static char    basePath[48];
static const uint8_t MAX_GIFS = 32;
static char    gifPaths[MAX_GIFS][32];
static uint8_t stateStart[N_STATES];
static uint8_t stateCount[N_STATES];
static uint8_t stateRot[N_STATES];
static uint8_t gifTotal = 0;
static uint8_t curState = 0xFF;

static AnimatedGIF gif;
static File        gifFile;
static int         gifX = 0, gifY = 0, gifW = 0, gifH = 0;
// Peek mode pins the GIF bottom to the info-panel top (y=70) so the pet
// sits on the panel edge regardless of canvas height. Home mode centers
// in the upper 140px. No padding assumed in the source art.
static const int   PEEK_TOP = 70;
static bool        peekMode = false;
// Peek mode renders at half scale (2:1 nearest-neighbor in gifDrawCb) so
// the whole pet fits the 70px window instead of cropping the top.
static void gifPlace() {
  int outW = peekMode ? gifW / 2 : gifW;
  int outH = peekMode ? gifH / 2 : gifH;
  gifX = (spr.width() - outW) / 2;
  gifY = peekMode ? (PEEK_TOP - outH) / 2 : (140 - outH) / 2;
}
static uint32_t    nextFrameAt = 0;
static uint32_t    animPauseUntil = 0;
static uint32_t    variantStartedMs = 0;
static const uint32_t VARIANT_DWELL_MS = 5000;
static const uint32_t ANIM_PAUSE_MS    = 800;
static bool        gifOpen = false;

static uint16_t parseHexColor(const char* s, uint16_t fallback) {
  if (!s) return fallback;
  if (*s == '#') s++;
  uint32_t v = strtoul(s, nullptr, 16);
  return (uint16_t)(((v >> 19) & 0x1F) << 11 | ((v >> 10) & 0x3F) << 5 | ((v >> 3) & 0x1F));
}

// --- AnimatedGIF file callbacks (LittleFS) ------------------------------

static void* gifOpenCb(const char* fname, int32_t* pSize) {
  gifFile = LittleFS.open(fname, "r");
  if (!gifFile) return nullptr;
  *pSize = gifFile.size();
  return (void*)&gifFile;
}

static void gifCloseCb(void* handle) {
  File* f = (File*)handle;
  if (f) f->close();
}

static int32_t gifReadCb(GIFFILE* pFile, uint8_t* pBuf, int32_t iLen) {
  File* f = (File*)pFile->fHandle;
  int32_t n = f->read(pBuf, iLen);
  pFile->iPos = f->position();
  return n;
}

static int32_t gifSeekCb(GIFFILE* pFile, int32_t iPosition) {
  File* f = (File*)pFile->fHandle;
  f->seek(iPosition);
  pFile->iPos = (int32_t)f->position();
  return pFile->iPos;
}

// --- Draw callback: one scanline → line buffer → drawPixel -------------
// Transparent pixels get the character's bg color so each frame fully
// paints its region — no ghosting from prior frames.

static void gifDrawCb(GIFDRAW* d) {
  uint16_t* pal16 = d->pPalette;
  uint8_t*  src   = d->pPixels;
  uint8_t   t     = d->ucTransparent;
  bool      hasT  = d->ucHasTransparency;
  int       srcY  = d->iY + d->y;
  auto put = [&](int x, int y, uint8_t idx) {
    spr.drawPixel(x, y, (hasT && idx == t) ? pal.bg : pal16[idx]);
  };

  if (peekMode) {
    if (srcY & 1) return;
    int y = gifY + (srcY >> 1);
    if (y < 0 || y >= PEEK_TOP) return;
    int x0 = gifX + (d->iX >> 1);
    int w  = d->iWidth >> 1;
    for (int i = 0; i < w; i++) put(x0 + i, y, src[i << 1]);
    return;
  }

  int y = gifY + srcY;
  if (y < 0 || y >= spr.height()) return;
  int x0 = gifX + d->iX;
  int w  = d->iWidth;
  if (w > 256) w = 256;
  if (x0 < 0) { src -= x0; w += x0; x0 = 0; }
  if (x0 + w > spr.width()) w = spr.width() - x0;
  if (w <= 0) return;
  for (int i = 0; i < w; i++) put(x0 + i, y, src[i]);
}

// --- Public -------------------------------------------------------------

bool characterInit(const char* name) {
  if (!LittleFS.begin(false)) {
    if (!LittleFS.open("/")) {
      Serial.println("[char] LittleFS mount failed");
      return false;
    }
  }

  static char scanned[24];
  if (!name) {
    File d = LittleFS.open("/characters");
    if (d && d.isDirectory()) {
      File e = d.openNextFile();
      while (e) {
        if (e.isDirectory()) {
          const char* n = strrchr(e.name(), '/');
          strncpy(scanned, n ? n + 1 : e.name(), sizeof(scanned) - 1);
          scanned[sizeof(scanned) - 1] = 0;
          name = scanned;
          break;
        }
        e = d.openNextFile();
      }
      d.close();
    }
    if (!name) { Serial.println("[char] no characters installed"); return false; }
  }

  snprintf(basePath, sizeof(basePath), "/characters/%s", name);
  char mpath[64];
  snprintf(mpath, sizeof(mpath), "%s/manifest.json", basePath);

  File mf = LittleFS.open(mpath, "r");
  if (!mf) {
    Serial.printf("[char] manifest not found: %s\n", mpath);
    return false;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, mf);
  mf.close();
  if (err) {
    Serial.printf("[char] manifest parse: %s\n", err.c_str());
    return false;
  }

  JsonObject colors = doc["colors"];
  pal.body    = parseHexColor(colors["body"],    pal.body);
  pal.bg      = parseHexColor(colors["bg"],      pal.bg);
  pal.text    = parseHexColor(colors["text"],    pal.text);
  pal.textDim = parseHexColor(colors["textDim"], pal.textDim);
  pal.ink     = parseHexColor(colors["ink"],     pal.ink);

  const char* mode = doc["mode"];
  textMode = (mode && strcmp(mode, "text") == 0);

  JsonObject states = doc["states"];

  if (textMode) {
    for (uint8_t i = 0; i < N_STATES; i++) {
      TextState& ts = textStates[i];
      ts.nFrames = 0;
      ts.delayMs = 200;
      JsonObject st = states[STATE_NAMES[i]];
      if (st.isNull()) continue;
      ts.delayMs = st["delay"] | 200;
      JsonArray fr = st["frames"];
      for (JsonVariant v : fr) {
        if (ts.nFrames >= 8) break;
        const char* s = v.as<const char*>();
        strncpy(ts.frames[ts.nFrames], s ? s : "", 19);
        ts.frames[ts.nFrames][19] = 0;
        ts.nFrames++;
      }
    }
    loaded = true;
    Serial.printf("[char] loaded '%s' (text mode, %d states)\n", name, N_STATES);
    return true;
  }

  gifTotal = 0;
  for (uint8_t i = 0; i < N_STATES; i++) {
    stateStart[i] = gifTotal;
    stateCount[i] = 0;
    stateRot[i]   = 0;
    JsonVariant v = states[STATE_NAMES[i]];
    if (v.is<JsonArray>()) {
      for (JsonVariant e : v.as<JsonArray>()) {
        if (gifTotal >= MAX_GIFS) break;
        const char* fn = e.as<const char*>();
        if (fn) { snprintf(gifPaths[gifTotal], 32, "%s", fn); gifTotal++; stateCount[i]++; }
      }
    } else {
      const char* fn = v.as<const char*>();
      if (fn) { snprintf(gifPaths[gifTotal], 32, "%s", fn); gifTotal++; stateCount[i] = 1; }
    }
  }

  gif.begin(LITTLE_ENDIAN_PIXELS);
  loaded = true;
  Serial.printf("[char] loaded '%s' from %s\n", (const char*)doc["name"], basePath);
  return true;
}

bool characterLoaded() { return loaded; }
const Palette& characterPalette() { return pal; }

void characterSetPeek(bool peek) {
  if (peekMode == peek) return;
  peekMode = peek;
  characterInvalidate();
}

void characterClose() {
  if (gifOpen) { gif.close(); gifOpen = false; }
  loaded = false;
  textMode = false;
  curState = 0xFF;
}

void characterInvalidate() {
  if (!loaded) return;
  if (textMode) {
    spr.fillScreen(pal.bg);
    uint8_t s = curState; curState = 0xFF;
    characterSetState(s);
    return;
  }
  if (gifOpen) { gif.close(); gifOpen = false; }
  animPauseUntil = 0;
  uint8_t s = curState; curState = 0xFF;
  characterSetState(s);
}

void characterSetState(uint8_t s) {
  if (!loaded || s >= N_STATES || s == curState) return;

  if (textMode) {
    curState = s;
    textFrame = 0;
    textNext = 0;
    spr.fillScreen(pal.bg);
    return;
  }

  if (gifOpen) { gif.close(); gifOpen = false; }
  animPauseUntil = 0;
  curState = s;

  if (stateCount[s] == 0) {
    Serial.printf("[char] no gif for state %d\n", s);
    return;
  }

  uint8_t idx = stateStart[s] + stateRot[s];
  char full[80];
  snprintf(full, sizeof(full), "%s/%s", basePath, gifPaths[idx]);
  if (gif.open(full, gifOpenCb, gifCloseCb, gifReadCb, gifSeekCb, gifDrawCb)) {
    gifOpen = true;
    gifW = gif.getCanvasWidth();
    gifH = gif.getCanvasHeight();
    gifPlace();
    spr.fillScreen(pal.bg);
    nextFrameAt = 0;
    variantStartedMs = millis();
    Serial.printf("[char] %s: %dx%d @ (%d,%d) heap=%u\n",
      gifPaths[idx], gifW, gifH, gifX, gifY, ESP.getFreeHeap());
  } else {
    Serial.printf("[char] open failed: %s (err %d)\n", full, gif.getLastError());
  }
}

void characterTick() {
  if (!loaded) return;

  if (textMode) {
    TextState& ts = textStates[curState];
    if (ts.nFrames == 0) return;
    uint32_t now = millis();
    if (now < textNext) return;
    textNext = now + ts.delayMs;

    int cy = peekMode ? 35 : 60;
    spr.fillRect(0, cy - 14, spr.width(), 28, pal.bg);

    const char* line = ts.frames[textFrame];
    int len = strlen(line);
    int tw = len * 12;   // size-2 glyph width
    spr.setTextColor(pal.body, pal.bg);
    spr.setTextSize(2);
    spr.setCursor((spr.width() - tw) / 2, cy - 8);
    spr.print(line);

    textFrame = (textFrame + 1) % ts.nFrames;
    return;
  }

  uint32_t now = millis();

  if (!gifOpen) {
    if (animPauseUntil && now >= animPauseUntil) {
      animPauseUntil = 0;
      uint8_t s = curState; curState = 0xFF;
      characterSetState(s);
    }
    return;
  }
  if (now < nextFrameAt) return;

  int delayMs = 0;
  if (!gif.playFrame(false, &delayMs)) {
    if (stateCount[curState] == 1) {
      gif.close();
      gifOpen = false;
      return;
    }
    if (now - variantStartedMs < VARIANT_DWELL_MS) {
      gif.reset();
      nextFrameAt = now;
      return;
    }
    gif.close(); gifOpen = false;
    stateRot[curState] = (stateRot[curState] + 1) % stateCount[curState];
    animPauseUntil = now + ANIM_PAUSE_MS;
    return;
  }
  nextFrameAt = now + (delayMs > 0 ? delayMs : 100);
}
```

- [ ] **Step 3: Verify it compiles standalone so far**

Run: `cd /Users/loc9493/proj/esp32-buddy/esp32c6-buddy && arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: no compiler errors mentioning `character.cpp` (link errors about
missing `setup()`/`loop()` symbols are expected until Task 12).

- [ ] **Step 4: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/character.h esp32c6-buddy/character.cpp
git commit -m "esp32c6-buddy: port character.h/character.cpp, drop TFT_eSPI retarget"
```

---

## Task 12: Rewrite main.cpp and full smoke test

**Files:**
- Create/Modify: `esp32c6-buddy/esp32c6-buddy.ino` (full rewrite, replacing every bring-up placeholder from Tasks 1–5)

**Interfaces:**
- Consumes: everything produced by Tasks 2–11 (`ST7789`/`display.h`, `encoder.h`, `attention_led.h`, `ble_bridge.h`, `data.h`, `stats.h`, `buddy.h`, `character.h`).
- Produces: the complete firmware entry point (`setup()`/`loop()`) — nothing downstream depends on `main.cpp`, so there's no further porting task after this.

This assembles the original `main.cpp` with M5-specific pieces replaced or
removed per the approved spec: IMU/shake/nap/energy, AXP192 battery/
brightness/power-off, RTC clock face, and beep/tone are all gone;
button semantics are re-mapped onto the rotary encoder (rotate = "B" event,
click = "A" event, hold-click 600ms = menu); the attention LED pulse now
drives the NeoPixel.

- [ ] **Step 1: Write the complete `esp32c6-buddy.ino`**

```cpp
#include <Arduino.h>
#include <LittleFS.h>
#include <stdarg.h>
#include "display.h"
#include "encoder.h"
#include "attention_led.h"
#include "ble_bridge.h"
#include "data.h"
#include "buddy.h"
#include "character.h"
#include "stats.h"

const int W = 135, H = 240;  // logical UI canvas — see board_config.h UI_WIDTH/UI_HEIGHT

// Advertise as "Claude-XXXX" (last two BT MAC bytes) so multiple devices
// in one room are distinguishable in the desktop picker. Name persists in
// btName for the BLUETOOTH info page.
static char btName[16] = "Claude";
static void startBt() {
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_BT);
  snprintf(btName, sizeof(btName), "Claude-%02X%02X", mac[4], mac[5]);
  bleInit(btName);
}

// Colors used across multiple UI surfaces
const uint16_t HOT   = 0xFA20;   // red-orange: warnings, impatience, deny
const uint16_t PANEL = 0x2104;   // overlay panel background
const uint16_t GREEN = 0x07E0;
const uint16_t RED   = 0xF800;

enum PersonaState { P_SLEEP, P_IDLE, P_BUSY, P_ATTENTION, P_CELEBRATE, P_DIZZY, P_HEART };
const char* stateNames[] = { "sleep", "idle", "busy", "attention", "celebrate", "dizzy", "heart" };

TamaState    tama;
PersonaState baseState   = P_SLEEP;
PersonaState activeState = P_SLEEP;
uint32_t     oneShotUntil = 0;
unsigned long t = 0;

// Menu
bool    menuOpen    = false;
uint8_t menuSel     = 0;
bool    btnALong    = false;

enum DisplayMode { DISP_NORMAL, DISP_PET, DISP_INFO, DISP_COUNT };
uint8_t displayMode = DISP_NORMAL;
uint8_t infoPage = 0;
uint8_t petPage = 0;
const uint8_t PET_PAGES = 2;
uint8_t msgScroll = 0;
uint16_t lastLineGen = 0;
char     lastPromptId[40] = "";
uint32_t lastInteractMs = 0;
bool     screenOff = false;
bool     swallowClick = false;
bool     swallowRot   = false;
bool     buddyMode = false;
bool     gifAvailable = false;
const uint8_t SPECIES_GIF = 0xFF;   // species NVS sentinel: use the installed GIF

// Cycle GIF (if installed) → ASCII species 0..N-1 → GIF. Persisted to the
// existing "species" NVS key; 0xFF means GIF mode.
static void nextPet() {
  uint8_t n = buddySpeciesCount();
  if (!buddyMode) {
    buddyMode = true;
    buddySetSpeciesIdx(0);
    speciesIdxSave(0);
  } else if (buddySpeciesIdx() + 1 >= n && gifAvailable) {
    buddyMode = false;
    speciesIdxSave(SPECIES_GIF);
  } else {
    buddyNextSpecies();
  }
  characterInvalidate();
  if (buddyMode) buddyInvalidate();
}
uint32_t wakeTransitionUntil = 0;
const uint32_t SCREEN_OFF_MS = 30000;

uint32_t promptArrivedMs = 0;

static void wake() {
  lastInteractMs = millis();
  if (screenOff) {
    screenOff = false;
    wakeTransitionUntil = millis() + 12000;
  }
}
bool responseSent = false;

static void sendCmd(const char* json) {
  Serial.println(json);
  size_t n = strlen(json);
  bleWrite((const uint8_t*)json, n);
  bleWrite((const uint8_t*)"\n", 1);
}
const uint8_t INFO_PAGES = 6;
const uint8_t INFO_PG_BUTTONS = 1;
const uint8_t INFO_PG_CREDITS = 5;

void applyDisplayMode() {
  bool peek = displayMode != DISP_NORMAL;
  characterSetPeek(peek);
  buddySetPeek(peek);
  spr.fillScreen(0x0000);
  characterInvalidate();
}

const char* menuItems[] = { "settings", "help", "about", "demo", "close" };
const uint8_t MENU_N = 5;

bool    settingsOpen = false;
uint8_t settingsSel  = 0;
const char* settingsItems[] = { "bluetooth", "wifi", "led", "transcript", "ascii pet", "reset", "back" };
const uint8_t SETTINGS_N = 7;

bool    resetOpen = false;
uint8_t resetSel  = 0;
const char* resetItems[] = { "delete char", "factory reset", "back" };
const uint8_t RESET_N = 3;
static uint32_t resetConfirmUntil = 0;
static uint8_t  resetConfirmIdx = 0xFF;

static void applySetting(uint8_t idx) {
  Settings& s = settings();
  switch (idx) {
    case 0: s.bt = !s.bt; break;
    case 1: s.wifi = !s.wifi; break;   // stored only — no WiFi stack linked
    case 2: s.led = !s.led; break;
    case 3: s.hud = !s.hud; break;
    case 4: nextPet(); return;
    case 5: resetOpen = true; resetSel = 0; resetConfirmIdx = 0xFF; return;
    case 6: settingsOpen = false; characterInvalidate(); return;
  }
  settingsSave();
}

// Tap-twice confirm: first tap arms (label flips to "really?"), second
// within 3s executes. Scrolling away clears the arm.
static void applyReset(uint8_t idx) {
  uint32_t now = millis();
  bool armed = (resetConfirmIdx == idx) && (int32_t)(now - resetConfirmUntil) < 0;

  if (idx == 2) { resetOpen = false; return; }

  if (!armed) {
    resetConfirmIdx = idx;
    resetConfirmUntil = now + 3000;
    return;
  }

  if (idx == 0) {
    // delete char: wipe /characters/, reboot into ASCII mode
    File d = LittleFS.open("/characters");
    if (d && d.isDirectory()) {
      File e;
      while ((e = d.openNextFile())) {
        char path[80];
        snprintf(path, sizeof(path), "/characters/%s", e.name());
        if (e.isDirectory()) {
          File f;
          while ((f = e.openNextFile())) {
            char fp[128];
            snprintf(fp, sizeof(fp), "%s/%s", path, f.name());
            f.close();
            LittleFS.remove(fp);
          }
          e.close();
          LittleFS.rmdir(path);
        } else {
          e.close();
          LittleFS.remove(path);
        }
      }
      d.close();
    }
  } else {
    // factory reset: NVS namespace wipe + filesystem format + BLE bonds.
    _prefs.begin("buddy", false);
    _prefs.clear();
    _prefs.end();
    LittleFS.format();
    bleClearBonds();
  }
  delay(300);
  ESP.restart();
}

// Footer hint row inside a menu panel: "<downLbl> ↓  <rightLbl> →" with
// pixel triangles. Panels add MENU_HINT_H to height and call this at bottom.
const int MENU_HINT_H = 14;
static void drawMenuHints(const Palette& p, int mx, int mw, int hy,
                          const char* downLbl = "click", const char* rightLbl = "turn") {
  spr.drawFastHLine(mx + 6, hy - 4, mw - 12, p.textDim);
  spr.setTextColor(p.textDim, PANEL);
  int x = mx + 8;
  spr.setCursor(x, hy); spr.print(downLbl);
  x += strlen(downLbl) * 6 + 4;
  spr.fillTriangle(x, hy + 1, x + 6, hy + 1, x + 3, hy + 6, p.textDim);
  x = mx + mw / 2 + 4;
  spr.setCursor(x, hy); spr.print(rightLbl);
  x += strlen(rightLbl) * 6 + 4;
  spr.fillTriangle(x, hy, x, hy + 6, x + 5, hy + 3, p.textDim);
}

static void drawSettings() {
  const Palette& p = characterPalette();
  int mw = 118, mh = 16 + SETTINGS_N * 14 + MENU_HINT_H;
  int mx = (W - mw) / 2, my = (H - mh) / 2;
  spr.fillRoundRect(mx, my, mw, mh, 4, PANEL);
  spr.drawRoundRect(mx, my, mw, mh, 4, p.textDim);
  spr.setTextSize(1);
  Settings& s = settings();
  bool vals[] = { s.bt, s.wifi, s.led, s.hud };
  for (int i = 0; i < SETTINGS_N; i++) {
    bool sel = (i == settingsSel);
    spr.setTextColor(sel ? p.text : p.textDim, PANEL);
    spr.setCursor(mx + 6, my + 8 + i * 14);
    spr.print(sel ? "> " : "  ");
    spr.print(settingsItems[i]);
    spr.setCursor(mx + mw - 36, my + 8 + i * 14);
    spr.setTextColor(p.textDim, PANEL);
    if (i >= 0 && i <= 3) {
      spr.setTextColor(vals[i] ? GREEN : p.textDim, PANEL);
      spr.print(vals[i] ? " on" : "off");
    } else if (i == 4) {
      uint8_t total = buddySpeciesCount() + (gifAvailable ? 1 : 0);
      uint8_t pos   = buddyMode ? buddySpeciesIdx() + 1 : total;
      spr.printf("%u/%u", pos, total);
    }
  }
  drawMenuHints(p, mx, mw, my + mh - 12, "next", "change");
}

static void drawReset() {
  const Palette& p = characterPalette();
  int mw = 118, mh = 16 + RESET_N * 14 + MENU_HINT_H;
  int mx = (W - mw) / 2, my = (H - mh) / 2;
  spr.fillRoundRect(mx, my, mw, mh, 4, PANEL);
  spr.drawRoundRect(mx, my, mw, mh, 4, HOT);
  spr.setTextSize(1);
  for (int i = 0; i < RESET_N; i++) {
    bool sel = (i == resetSel);
    spr.setTextColor(sel ? p.text : p.textDim, PANEL);
    spr.setCursor(mx + 6, my + 8 + i * 14);
    spr.print(sel ? "> " : "  ");
    bool armed = (i == resetConfirmIdx) &&
                 (int32_t)(millis() - resetConfirmUntil) < 0;
    if (armed) spr.setTextColor(HOT, PANEL);
    spr.print(armed ? "really?" : resetItems[i]);
  }
  drawMenuHints(p, mx, mw, my + mh - 12);
}

void menuConfirm() {
  switch (menuSel) {
    case 0: settingsOpen = true; menuOpen = false; settingsSel = 0; break;
    case 1:
    case 2:
      menuOpen = false;
      displayMode = DISP_INFO;
      infoPage = (menuSel == 1) ? INFO_PG_BUTTONS : INFO_PG_CREDITS;
      applyDisplayMode();
      characterInvalidate();
      break;
    case 3: dataSetDemo(!dataDemo()); break;
    case 4: menuOpen = false; characterInvalidate(); break;
  }
}

void drawMenu() {
  const Palette& p = characterPalette();
  int mw = 118, mh = 16 + MENU_N * 14 + MENU_HINT_H;
  int mx = (W - mw) / 2, my = (H - mh) / 2;
  spr.fillRoundRect(mx, my, mw, mh, 4, PANEL);
  spr.drawRoundRect(mx, my, mw, mh, 4, p.textDim);
  spr.setTextSize(1);
  for (int i = 0; i < MENU_N; i++) {
    bool sel = (i == menuSel);
    spr.setTextColor(sel ? p.text : p.textDim, PANEL);
    spr.setCursor(mx + 6, my + 8 + i * 14);
    spr.print(sel ? "> " : "  ");
    spr.print(menuItems[i]);
    if (i == 3) spr.print(dataDemo() ? "  on" : "  off");
  }
  drawMenuHints(p, mx, mw, my + mh - 12);
}

PersonaState derive(const TamaState& s) {
  if (!s.connected)            return P_IDLE;
  if (s.sessionsWaiting > 0)   return P_ATTENTION;
  if (s.recentlyCompleted)     return P_CELEBRATE;
  if (s.sessionsRunning >= 3)  return P_BUSY;
  return P_IDLE;
}

void triggerOneShot(PersonaState s, uint32_t durMs) {
  activeState = s;
  oneShotUntil = millis() + durMs;
}

// Persistent screen-level title row ("INFO  n/3") matching the PET header,
// then a per-page section label below it.
static void _infoHeader(const Palette& p, int& y, const char* section, uint8_t page) {
  spr.setTextColor(p.text, p.bg);
  spr.setCursor(4, y); spr.print("Info");
  spr.setTextColor(p.textDim, p.bg);
  spr.setCursor(W - 28, y); spr.printf("%u/%u", page + 1, INFO_PAGES);
  y += 12;
  spr.setTextColor(p.body, p.bg);
  spr.setCursor(4, y); spr.print(section);
  y += 12;
}

void drawPasskey() {
  const Palette& p = characterPalette();
  spr.fillScreen(p.bg);
  spr.setTextSize(1);
  spr.setTextColor(p.textDim, p.bg);
  spr.setCursor(8, 56);  spr.print("BLUETOOTH PAIRING");
  spr.setCursor(8, 184); spr.print("enter on desktop:");
  spr.setTextSize(3);
  spr.setTextColor(p.text, p.bg);
  char b[8]; snprintf(b, sizeof(b), "%06lu", (unsigned long)blePasskey());
  spr.setCursor((W - 18 * 6) / 2, 110);
  spr.print(b);
}

void drawInfo() {
  const Palette& p = characterPalette();
  const int TOP = 70;
  spr.fillRect(0, TOP, W, H - TOP, p.bg);
  spr.setTextSize(1);
  int y = TOP + 2;
  auto ln = [&](const char* fmt, ...) {
    char b[32]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof(b), fmt, a); va_end(a);
    spr.setCursor(4, y); spr.print(b); y += 8;
  };

  if (infoPage == 0) {
    _infoHeader(p, y, "ABOUT", infoPage);
    spr.setTextColor(p.textDim, p.bg);
    ln("I watch your Claude");
    ln("desktop sessions.");
    y += 6;
    ln("I sleep when nothing's");
    ln("happening, wake when");
    ln("you start working,");
    ln("get impatient when");
    ln("approvals pile up.");
    y += 6;
    spr.setTextColor(p.text, p.bg);
    ln("Click on a prompt");
    ln("to approve from here.");
    y += 6;
    spr.setTextColor(p.textDim, p.bg);
    ln("18 species. Settings");
    ln("> ascii pet to cycle.");

  } else if (infoPage == 1) {
    _infoHeader(p, y, "CONTROLS", infoPage);
    spr.setTextColor(p.text, p.bg);    ln("click");
    spr.setTextColor(p.textDim, p.bg); ln("    next screen");
    ln("    approve prompt"); y += 4;
    spr.setTextColor(p.text, p.bg);    ln("rotate");
    spr.setTextColor(p.textDim, p.bg); ln("    next page");
    ln("    deny prompt"); y += 4;
    spr.setTextColor(p.text, p.bg);    ln("hold click");
    spr.setTextColor(p.textDim, p.bg); ln("    menu");

  } else if (infoPage == 2) {
    _infoHeader(p, y, "CLAUDE", infoPage);
    spr.setTextColor(p.textDim, p.bg);
    ln("  sessions  %u", tama.sessionsTotal);
    ln("  running   %u", tama.sessionsRunning);
    ln("  waiting   %u", tama.sessionsWaiting);
    y += 8;
    spr.setTextColor(p.text, p.bg);
    ln("LINK");
    spr.setTextColor(p.textDim, p.bg);
    ln("  via       %s", dataScenarioName());
    ln("  ble       %s", !bleConnected() ? "-" : bleSecure() ? "encrypted" : "OPEN");
    uint32_t age = (millis() - tama.lastUpdated) / 1000;
    ln("  last msg  %lus", (unsigned long)age);
    ln("  state     %s", stateNames[activeState]);

  } else if (infoPage == 3) {
    _infoHeader(p, y, "DEVICE", infoPage);
    spr.setTextColor(p.text, p.bg);
    ln("SYSTEM");
    spr.setTextColor(p.textDim, p.bg);
    if (ownerName()[0]) ln("  owner    %s", ownerName());
    uint32_t up = millis() / 1000;
    ln("  uptime   %luh %02lum", up / 3600, (up / 60) % 60);
    ln("  heap     %uKB", ESP.getFreeHeap() / 1024);
    ln("  bt       %s", settings().bt ? (dataBtActive() ? "linked" : "on") : "off");

  } else if (infoPage == 4) {
    _infoHeader(p, y, "BLUETOOTH", infoPage);
    bool linked = settings().bt && dataBtActive();

    spr.setTextColor(linked ? GREEN : (settings().bt ? HOT : p.textDim), p.bg);
    spr.setTextSize(2);
    spr.setCursor(4, y);
    spr.print(linked ? "linked" : (settings().bt ? "discover" : "off"));
    spr.setTextSize(1);
    y += 20;

    spr.setTextColor(p.textDim, p.bg);
    spr.setTextColor(p.text, p.bg);
    ln("  %s", btName);
    spr.setTextColor(p.textDim, p.bg);
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_BT);
    ln("  %02X:%02X:%02X:%02X:%02X:%02X",
       mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    y += 8;

    if (linked) {
      uint32_t age = (millis() - tama.lastUpdated) / 1000;
      ln("  last msg  %lus", (unsigned long)age);
    } else if (settings().bt) {
      spr.setTextColor(p.text, p.bg);
      ln("TO PAIR");
      spr.setTextColor(p.textDim, p.bg);
      ln(" Open Claude desktop");
      ln(" > Developer");
      ln(" > Hardware Buddy");
      y += 4;
      ln(" auto-connects via BLE");
    }

  } else {
    _infoHeader(p, y, "CREDITS", infoPage);
    spr.setTextColor(p.textDim, p.bg);
    ln("made by");
    y += 4;
    spr.setTextColor(p.text, p.bg);
    ln("Felix Rieseberg");
    y += 12;
    spr.setTextColor(p.textDim, p.bg);
    ln("source");
    y += 4;
    spr.setTextColor(p.text, p.bg);
    ln("github.com/anthropics");
    ln("/claude-desktop-buddy");
    y += 12;
    spr.setTextColor(p.textDim, p.bg);
    ln("hardware");
    y += 4;
    ln("ESP32-C6 + ST7789");
  }
}

// Greedy word-wrap into fixed-width rows. Continuation rows get a leading
// space. Returns number of rows written.
static uint8_t wrapInto(const char* in, char out[][24], uint8_t maxRows, uint8_t width) {
  uint8_t row = 0, col = 0;
  const char* p = in;
  while (*p && row < maxRows) {
    while (*p == ' ') p++;
    const char* w = p;
    while (*p && *p != ' ') p++;
    uint8_t wlen = p - w;
    if (wlen == 0) break;
    uint8_t need = (col > 0 ? 1 : 0) + wlen;
    if (col + need > width) {
      out[row][col] = 0;
      if (++row >= maxRows) return row;
      out[row][0] = ' '; col = 1;
    }
    if (col > 1 || (col == 1 && out[row][0] != ' ')) out[row][col++] = ' ';
    else if (col == 1 && row > 0) {}
    while (wlen > width - col) {
      uint8_t take = width - col;
      memcpy(&out[row][col], w, take); col += take; w += take; wlen -= take;
      out[row][col] = 0;
      if (++row >= maxRows) return row;
      out[row][0] = ' '; col = 1;
    }
    memcpy(&out[row][col], w, wlen); col += wlen;
  }
  if (col > 0 && row < maxRows) { out[row][col] = 0; row++; }
  return row;
}

static void drawApproval() {
  const Palette& p = characterPalette();
  const int AREA = 78;
  spr.fillRect(0, H - AREA, W, AREA, p.bg);
  spr.drawFastHLine(0, H - AREA, W, p.textDim);

  spr.setTextSize(1);
  spr.setTextColor(p.textDim, p.bg);
  spr.setCursor(4, H - AREA + 4);
  uint32_t waited = (millis() - promptArrivedMs) / 1000;
  if (waited >= 10) spr.setTextColor(HOT, p.bg);
  spr.printf("approve? %lus", (unsigned long)waited);

  int toolLen = strlen(tama.promptTool);
  spr.setTextColor(p.text, p.bg);
  spr.setTextSize(toolLen <= 10 ? 2 : 1);
  spr.setCursor(4, H - AREA + (toolLen <= 10 ? 14 : 18));
  spr.print(tama.promptTool);
  spr.setTextSize(1);

  spr.setTextColor(p.textDim, p.bg);
  int hlen = strlen(tama.promptHint);
  spr.setCursor(4, H - AREA + 34);
  spr.printf("%.21s", tama.promptHint);
  if (hlen > 21) {
    spr.setCursor(4, H - AREA + 42);
    spr.printf("%.21s", tama.promptHint + 21);
  }

  if (responseSent) {
    spr.setTextColor(p.textDim, p.bg);
    spr.setCursor(4, H - 12);
    spr.print("sent...");
  } else {
    spr.setTextColor(GREEN, p.bg);
    spr.setCursor(4, H - 12);
    spr.print("click: approve");
    spr.setTextColor(HOT, p.bg);
    spr.setCursor(W - 60, H - 12);
    spr.print("turn: deny");
  }
}

static void tinyHeart(int x, int y, bool filled, uint16_t col) {
  if (filled) {
    spr.fillCircle(x - 2, y, 2, col);
    spr.fillCircle(x + 2, y, 2, col);
    spr.fillTriangle(x - 4, y + 1, x + 4, y + 1, x, y + 5, col);
  } else {
    spr.drawCircle(x - 2, y, 2, col);
    spr.drawCircle(x + 2, y, 2, col);
    spr.drawLine(x - 4, y + 1, x, y + 5, col);
    spr.drawLine(x + 4, y + 1, x, y + 5, col);
  }
}

static void drawPetStats(const Palette& p) {
  const int TOP = 70;
  spr.fillRect(0, TOP, W, H - TOP, p.bg);
  spr.setTextSize(1);
  int y = TOP + 16;

  spr.setTextColor(p.textDim, p.bg);
  spr.setCursor(6, y - 2); spr.print("mood");
  uint8_t mood = statsMoodTier();
  uint16_t moodCol = (mood >= 3) ? RED : (mood >= 2) ? HOT : p.textDim;
  for (int i = 0; i < 4; i++) tinyHeart(54 + i * 16, y + 2, i < mood, moodCol);

  y += 20;
  spr.setCursor(6, y - 2); spr.print("fed");
  uint8_t fed = statsFedProgress();
  for (int i = 0; i < 10; i++) {
    int px = 38 + i * 9;
    if (i < fed) spr.fillCircle(px, y + 1, 2, p.body);
    else spr.drawCircle(px, y + 1, 2, p.textDim);
  }

  y += 24;
  spr.fillRoundRect(6, y - 2, 42, 14, 3, p.body);
  spr.setTextColor(p.bg, p.body);
  spr.setCursor(11, y + 1); spr.printf("Lv %u", stats().level);

  y += 20;
  spr.setTextColor(p.textDim, p.bg);
  spr.setCursor(6, y);
  spr.printf("approved %u", stats().approvals);
  spr.setCursor(6, y + 10);
  spr.printf("denied   %u", stats().denials);
  auto tokFmt = [&](const char* label, uint32_t v, int yPx) {
    spr.setCursor(6, yPx);
    if (v >= 1000000)   spr.printf("%s%lu.%luM", label, v/1000000, (v/100000)%10);
    else if (v >= 1000) spr.printf("%s%lu.%luK", label, v/1000, (v/100)%10);
    else                spr.printf("%s%lu", label, v);
  };
  tokFmt("tokens   ", stats().tokens, y + 20);
  tokFmt("today    ", tama.tokensToday, y + 30);
}

static void drawPetHowTo(const Palette& p) {
  const int TOP = 70;
  spr.fillRect(0, TOP, W, H - TOP, p.bg);
  spr.setTextSize(1);
  int y = TOP + 2;
  auto ln = [&](uint16_t c, const char* s) {
    spr.setTextColor(c, p.bg); spr.setCursor(6, y); spr.print(s); y += 9;
  };
  auto gap = [&]() { y += 4; };

  y += 12;  // room for the PET header drawn by drawPet()

  ln(p.body,    "MOOD");
  ln(p.textDim, " approve fast = up");
  ln(p.textDim, " deny lots = down"); gap();

  ln(p.body,    "FED");
  ln(p.textDim, " 50K tokens =");
  ln(p.textDim, " level up + confetti"); gap();

  ln(p.textDim, "idle 30s = off");
  ln(p.textDim, "any input = wake"); gap();

  ln(p.textDim, "click: screens");
  ln(p.textDim, "turn: page  hold: menu");
}

void drawPet() {
  const Palette& p = characterPalette();
  int y = 70;

  if (petPage == 0) drawPetStats(p);
  else drawPetHowTo(p);

  spr.setTextSize(1);
  spr.setTextColor(p.text, p.bg);
  spr.setCursor(4, y + 2);
  if (ownerName()[0]) {
    spr.printf("%s's %s", ownerName(), petName());
  } else {
    spr.print(petName());
  }
  spr.setTextColor(p.textDim, p.bg);
  spr.setCursor(W - 28, y + 2);
  spr.printf("%u/%u", petPage + 1, PET_PAGES);
}

void drawHUD() {
  if (tama.promptId[0]) { drawApproval(); return; }
  const Palette& p = characterPalette();
  const int SHOW = 3, LH = 8, WIDTH = 21;
  const int AREA = SHOW * LH + 4;
  spr.fillRect(0, H - AREA, W, AREA, p.bg);
  spr.setTextSize(1);

  if (tama.lineGen != lastLineGen) { msgScroll = 0; lastLineGen = tama.lineGen; wake(); }

  if (tama.nLines == 0) {
    spr.setTextColor(p.text, p.bg);
    spr.setCursor(4, H - LH - 2);
    spr.print(tama.msg);
    return;
  }

  static char disp[32][24];
  static uint8_t srcOf[32];
  uint8_t nDisp = 0;
  for (uint8_t i = 0; i < tama.nLines && nDisp < 32; i++) {
    uint8_t got = wrapInto(tama.lines[i], &disp[nDisp], 32 - nDisp, WIDTH);
    for (uint8_t j = 0; j < got; j++) srcOf[nDisp + j] = i;
    nDisp += got;
  }

  uint8_t maxBack = (nDisp > SHOW) ? (nDisp - SHOW) : 0;
  if (msgScroll > maxBack) msgScroll = maxBack;

  int end = (int)nDisp - msgScroll;
  int start = end - SHOW; if (start < 0) start = 0;
  uint8_t newest = tama.nLines - 1;
  for (int i = 0; start + i < end; i++) {
    uint8_t row = start + i;
    bool fresh = (srcOf[row] == newest) && (msgScroll == 0);
    spr.setTextColor(fresh ? p.text : p.textDim, p.bg);
    spr.setCursor(4, H - AREA + 2 + i * LH);
    spr.print(disp[row]);
  }
  if (msgScroll > 0) {
    spr.setTextColor(p.body, p.bg);
    spr.setCursor(W - 18, H - LH - 2);
    spr.printf("-%u", msgScroll);
  }
}

void setup() {
  Serial.begin(115200);
  displayInit();
  encoderInit();
  attentionLedInit();
  startBt();
  lastInteractMs = millis();
  statsLoad();
  settingsLoad();
  petNameLoad();
  buddyInit();

  characterInit(nullptr);  // scan /characters/ for whatever is installed
  gifAvailable = characterLoaded();
  buddyMode = !(gifAvailable && speciesIdxLoad() == SPECIES_GIF);
  applyDisplayMode();

  {
    const Palette& p = characterPalette();
    spr.fillScreen(p.bg);
    spr.setTextSize(2);
    int16_t bx, by; uint16_t tw, th;
    if (ownerName()[0]) {
      char line[40];
      snprintf(line, sizeof(line), "%s's", ownerName());
      spr.setTextColor(p.text, p.bg);
      spr.getTextBounds(line, 0, 0, &bx, &by, &tw, &th);
      spr.setCursor((W - tw) / 2, H/2 - 12); spr.print(line);
      spr.setTextColor(p.body, p.bg);
      spr.getTextBounds(petName(), 0, 0, &bx, &by, &tw, &th);
      spr.setCursor((W - tw) / 2, H/2 + 12); spr.print(petName());
    } else {
      spr.setTextColor(p.body, p.bg);
      spr.getTextBounds("Hello!", 0, 0, &bx, &by, &tw, &th);
      spr.setCursor((W - tw) / 2, H/2 - 12); spr.print("Hello!");
      spr.setTextSize(1);
      spr.setTextColor(p.textDim, p.bg);
      spr.getTextBounds("a buddy appears", 0, 0, &bx, &by, &tw, &th);
      spr.setCursor((W - tw) / 2, H/2 + 12); spr.print("a buddy appears");
    }
    spr.setTextSize(1);
    displayPush();
    delay(1800);
  }

  Serial.printf("buddy: %s\n", buddyMode ? "ASCII mode" : "GIF character loaded");
}

void loop() {
  encoderTick();
  int8_t rot = encoderReadDelta();  // read exactly once per loop iteration
  t++;
  uint32_t now = millis();

  dataPoll(&tama);
  if (statsPollLevelUp()) triggerOneShot(P_CELEBRATE, 3000);
  baseState = derive(tama);

  // After waking the screen, hold sleep for 12s so users see the wake-up
  // animation. Urgent states (attention, celebrate, busy) override this.
  if (baseState == P_IDLE && (int32_t)(now - wakeTransitionUntil) < 0) baseState = P_SLEEP;

  if ((int32_t)(now - oneShotUntil) >= 0) activeState = baseState;

  // NeoPixel: pulse on attention, otherwise off
  if (activeState == P_ATTENTION && settings().led) {
    attentionLedSet((now / 400) % 2 == 0);
  } else {
    attentionLedSet(false);
  }

  // Prompt arrival: reset response flag, jump to approval screen
  if (strcmp(tama.promptId, lastPromptId) != 0) {
    strncpy(lastPromptId, tama.promptId, sizeof(lastPromptId)-1);
    lastPromptId[sizeof(lastPromptId)-1] = 0;
    responseSent = false;
    if (tama.promptId[0]) {
      promptArrivedMs = millis();
      wake();
      displayMode = DISP_NORMAL;
      menuOpen = settingsOpen = resetOpen = false;
      applyDisplayMode();
      characterInvalidate();
      if (buddyMode) buddyInvalidate();
    }
  }

  bool inPrompt = tama.promptId[0] && !responseSent;

  // Wake on any input. Track which input woke the screen so its full
  // press/rotation is swallowed — you don't want the wake-up input to
  // also cycle displayMode or deny a prompt.
  bool clickHeld = encoderSwPressed();
  if (clickHeld || rot != 0) {
    if (screenOff) {
      if (clickHeld) swallowClick = true;
      if (rot != 0)  swallowRot = true;
    }
    wake();
  }

  if (encoderSwPressedFor(600) && !btnALong && !swallowClick) {
    btnALong = true;
    if (resetOpen) { resetOpen = false; }
    else if (settingsOpen) { settingsOpen = false; characterInvalidate(); }
    else {
      menuOpen = !menuOpen;
      menuSel = 0;
      if (!menuOpen) characterInvalidate();
    }
    Serial.println(menuOpen ? "menu open" : "menu close");
  }
  if (encoderSwWasReleased()) {
    if (!btnALong && !swallowClick) {
      if (inPrompt) {
        char cmd[96];
        snprintf(cmd, sizeof(cmd), "{\"cmd\":\"permission\",\"id\":\"%s\",\"decision\":\"once\"}", tama.promptId);
        sendCmd(cmd);
        responseSent = true;
        uint32_t tookS = (millis() - promptArrivedMs) / 1000;
        statsOnApproval(tookS);
        if (tookS < 5) triggerOneShot(P_HEART, 2000);
      } else if (resetOpen) {
        resetSel = (resetSel + 1) % RESET_N;
        resetConfirmIdx = 0xFF;
      } else if (settingsOpen) {
        settingsSel = (settingsSel + 1) % SETTINGS_N;
      } else if (menuOpen) {
        menuSel = (menuSel + 1) % MENU_N;
      } else {
        displayMode = (displayMode + 1) % DISP_COUNT;
        applyDisplayMode();
      }
    }
    btnALong = false;
    swallowClick = false;
  }

  // Rotation: deny / confirm / scroll / next page
  if (rot != 0) {
    if (swallowRot) {
      swallowRot = false;
    } else if (inPrompt) {
      char cmd[96];
      snprintf(cmd, sizeof(cmd), "{\"cmd\":\"permission\",\"id\":\"%s\",\"decision\":\"deny\"}", tama.promptId);
      sendCmd(cmd);
      responseSent = true;
      statsOnDenial();
    } else if (resetOpen) {
      applyReset(resetSel);
    } else if (settingsOpen) {
      applySetting(settingsSel);
    } else if (menuOpen) {
      menuConfirm();
    } else if (displayMode == DISP_INFO) {
      infoPage = (infoPage + 1) % INFO_PAGES;
    } else if (displayMode == DISP_PET) {
      petPage = (petPage + 1) % PET_PAGES;
      applyDisplayMode();
    } else {
      msgScroll = (msgScroll >= 30) ? 0 : msgScroll + 1;
    }
  }

  if (!screenOff) {
    if (buddyMode) {
      buddyTick(activeState);
    } else if (characterLoaded()) {
      characterSetState(activeState);
      characterTick();
    } else {
      const Palette& p = characterPalette();
      spr.fillScreen(p.bg);
      spr.setTextColor(p.textDim, p.bg);
      spr.setTextSize(1);
      if (xferActive()) {
        uint32_t done = xferProgress(), total = xferTotal();
        spr.setCursor(8, 90);
        spr.print("installing");
        spr.setCursor(8, 102);
        spr.printf("%luK / %luK", done/1024, total/1024);
        int barW = W - 16;
        spr.drawRect(8, 116, barW, 8, p.textDim);
        if (total > 0) {
          int fill = (int)((uint64_t)barW * done / total);
          if (fill > 1) spr.fillRect(9, 117, fill - 1, 6, p.body);
        }
      } else {
        spr.setCursor(8, 100);
        spr.print("no character loaded");
      }
    }

    if (blePasskey()) drawPasskey();
    else if (displayMode == DISP_INFO) drawInfo();
    else if (displayMode == DISP_PET) drawPet();
    else if (settings().hud) drawHUD();
    if (resetOpen) drawReset();
    else if (settingsOpen) drawSettings();
    else if (menuOpen) drawMenu();
    displayPush();
  }

  if (!screenOff && !inPrompt && millis() - lastInteractMs > SCREEN_OFF_MS) {
    screenOff = true;
    spr.fillScreen(0x0000);
    displayPush();
  }

  delay(screenOff ? 100 : 16);
}
```

- [ ] **Step 2: Build**

Run: `cd /Users/loc9493/proj/esp32-buddy/esp32c6-buddy && arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`
Expected: build succeeds with no errors. Fix any compile errors by
cross-checking the exact function/type names against Tasks 2–11's
"Produces" lists before guessing at signatures.

- [ ] **Step 3: Flash and run the full smoke test**

Run: `arduino-cli compile --fqbn esp32:esp32:esp32c6 esp32c6-buddy`

Manually verify, per the spec's testing plan:
1. Boot shows the "Hello! / a buddy appears" (or owner/pet name) welcome screen, centered on the panel, then the home screen.
2. Pair via BLE (nRF Connect or the Claude desktop app's Hardware Buddy window) — confirm connect, and that `dataConnected()`/state transitions (idle → busy → attention) render correctly as you send test JSON lines.
3. Clicking the encoder cycles display modes (NORMAL → PET → INFO → NORMAL); rotating scrolls the transcript / cycles INFO and PET pages.
4. Trigger a permission prompt (send `{"prompt":{"id":"t1","tool":"Bash","hint":"test"}}`) — confirm the approval screen appears, click approves (NeoPixel attention blink stops, "sent..." shows), a fresh prompt + deny-via-rotation works too.
5. Holding the click 600ms opens the menu; navigate settings, toggle bluetooth/wifi/led/transcript, cycle "ascii pet" through all 18 species + GIF mode (if a character pack is installed under `/characters/`).
6. Leave it idle 30s — screen goes black (no backlight to dim, so full black fill); any input wakes it.
7. Confirm the `attentionLedSet` NeoPixel actually blinks red during a pending approval when `led` is enabled in settings.

- [ ] **Step 4: Commit**

```bash
cd /Users/loc9493/proj/esp32-buddy
git add esp32c6-buddy/esp32c6-buddy.ino
git commit -m "esp32c6-buddy: full main.cpp port — encoder input, NeoPixel attention, no clock/IMU/AXP/beep"
```

---

## Self-Review Notes

- **Spec coverage:** ST7789 driver port (Task 2), Canvas via GFXcanvas16 (Task 3), board pins (Task 1), encoder input mapping (Task 4), NeoPixel attention (Task 5), BLE bridge (Task 6), data/xfer (Task 7), stats (Task 8), species files (Task 9), buddy.cpp (Task 10), character.cpp (Task 11), main.cpp assembly + smoke test (Task 12) — every component in the approved spec has a task.
- **Dropped features cross-checked:** IMU/shake/nap/energy (Task 8 removes the stats fields, Task 12's main.cpp never references them), AXP battery/brightness/power-off (Task 12 has no `M5.Axp.*` calls, brightness menu item removed from `settingsItems`), RTC clock face (Task 7 strips the time-sync block from `data.h`, Task 12 has no `drawClock`/`clockOrient`/`_clkTm` etc.), beep (Task 8 drops `sound` from `Settings`, Task 12 has no `beep()` calls), IR (never referenced anywhere).
- **Type/signature consistency:** `spr` is `GFXcanvas16` everywhere it's used (Tasks 3, 10, 11, 12) via `extern GFXcanvas16 spr;` in `display.h`. `ST7789::blitBuffer` signature matches its one call site in `displayPush()`. `encoderReadDelta()`'s "call once per loop" contract is stated in Task 4's interface and honored by the single `rot` local in Task 12's `loop()`.
- **Known risk flagged, not hidden:** the ST7789 driver's BGR/RGB assumption is called out explicitly in Task 2 Step 4 as something to verify (and fix) against the physical panel during bring-up, rather than asserted as certain.
