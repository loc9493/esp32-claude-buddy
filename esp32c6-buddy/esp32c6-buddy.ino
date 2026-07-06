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
