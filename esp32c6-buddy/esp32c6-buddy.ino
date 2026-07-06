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
