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
#define PIN_ENC_DT   0    // GPIO0 is a boot-strap pin — verify the encoder's
                          // idle level doesn't interfere with boot before
                          // relying on this wiring long-term.
#define PIN_ENC_SW   2

// Attention indicator — config.py.
#define PIN_NEOPIXEL 8
#define NUM_LEDS     1
