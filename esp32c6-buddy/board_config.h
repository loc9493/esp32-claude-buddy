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

// Logical UI canvas — fills the full physical panel (bring-up on real
// hardware showed the original 135x240 (claude-desktop-buddy's M5StickC
// sprite size) only used the center of this board's much bigger 240x320
// glass, leaving a large unused black border). No offset needed now that
// the canvas equals the panel size.
#define UI_WIDTH    LCD_WIDTH
#define UI_HEIGHT   LCD_HEIGHT
#define UI_X_OFFSET 0
#define UI_Y_OFFSET 0

// Rotary encoder — config.py.
#define PIN_ENC_CLK  1
#define PIN_ENC_DT   0    // GPIO0 is a boot-strap pin — verify the encoder's
                          // idle level doesn't interfere with boot before
                          // relying on this wiring long-term.
#define PIN_ENC_SW   2

// Attention indicator — config.py.
#define PIN_NEOPIXEL 8
#define NUM_LEDS     1
