#include "attention_led.h"
#include "board_config.h"
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel strip(NUM_LEDS, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);

void attentionLedInit() {
  strip.begin();
  strip.setBrightness(40);
  strip.show();
}

void attentionLedSet(bool on) {
  strip.setPixelColor(0, on ? strip.Color(255, 0, 0) : 0);
  strip.show();
}
