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
