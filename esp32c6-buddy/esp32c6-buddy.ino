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
