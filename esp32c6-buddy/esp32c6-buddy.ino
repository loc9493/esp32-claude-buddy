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
