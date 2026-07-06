#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("esp32c6-buddy: boot placeholder — replaced in Task 12");
}

void loop() {
  delay(1000);
}
