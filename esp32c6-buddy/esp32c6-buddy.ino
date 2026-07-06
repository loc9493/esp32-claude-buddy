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
