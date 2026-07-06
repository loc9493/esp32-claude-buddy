#include "display.h"
#include "board_config.h"
#include "st7789.h"
#include <SPI.h>

GFXcanvas16 spr(UI_WIDTH, UI_HEIGHT);
static ST7789 lcd(SPI, PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST, LCD_WIDTH, LCD_HEIGHT);

void displayInit() {
  // Do NOT pass PIN_LCD_CS as the ss arg here: st7789.cpp toggles CS itself
  // via plain digitalWrite() on every transaction (matching st7789py.py's
  // software-controlled CS). Handing the same pin to the SPI peripheral's
  // hardware slave-select as well causes ownership conflicts on ESP32-C6's
  // GPIO-matrix SPI — CS can end up never actually asserting low, so no
  // command/data ever latches into the panel (observed: solid black/blank
  // screen regardless of what's drawn).
  SPI.begin(PIN_LCD_SCK, -1 /* no MISO */, PIN_LCD_MOSI, -1 /* no HW SS */);
  lcd.init();
}

void displayPush() {
  lcd.blitBuffer(spr.getBuffer(), UI_X_OFFSET, UI_Y_OFFSET, UI_WIDTH, UI_HEIGHT);
}
