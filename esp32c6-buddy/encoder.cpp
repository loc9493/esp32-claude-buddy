#include "encoder.h"
#include "board_config.h"
#include <Arduino.h>

// --- rotation: CLK-falling-edge decode, direction read from DT ---------
// Debounced by ignoring edges within 1ms of the last accepted one. This is
// a simple two-pin decode (not a full quadrature state machine) — accurate
// enough for a menu-navigation encoder, not for high-speed jog wheels.
static volatile int8_t  _delta = 0;
static volatile uint32_t _lastEdgeUs = 0;

static void IRAM_ATTR onClkChange() {
  uint32_t now = micros();
  if (now - _lastEdgeUs < 1000) return;
  _lastEdgeUs = now;
  if (digitalRead(PIN_ENC_CLK) == LOW) {
    if (digitalRead(PIN_ENC_DT) == HIGH) _delta++;
    else                                  _delta--;
  }
}

int8_t encoderReadDelta() {
  noInterrupts();
  int8_t d = _delta;
  _delta = 0;
  interrupts();
  return d;
}

// --- switch: polled debounce, mirrors M5.BtnA's event surface ---------
static bool     _swState      = false;  // debounced, true = pressed
static bool     _swRaw        = false;
static uint32_t _swChangeMs   = 0;
static uint32_t _swPressedMs  = 0;
static bool     _swPressedEvt = false;
static bool     _swReleasedEvt = false;
static const uint32_t DEBOUNCE_MS = 30;

void encoderInit() {
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT,  INPUT_PULLUP);
  pinMode(PIN_ENC_SW,  INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), onClkChange, CHANGE);
}

void encoderTick() {
  _swPressedEvt = false;
  _swReleasedEvt = false;

  bool raw = digitalRead(PIN_ENC_SW) == LOW;  // active-low
  uint32_t now = millis();
  if (raw != _swRaw) { _swRaw = raw; _swChangeMs = now; }
  if (now - _swChangeMs >= DEBOUNCE_MS && raw != _swState) {
    _swState = raw;
    if (_swState) { _swPressedMs = now; _swPressedEvt = true; }
    else          { _swReleasedEvt = true; }
  }
}

bool encoderSwPressed()     { return _swState; }
bool encoderSwWasPressed()  { return _swPressedEvt; }
bool encoderSwWasReleased() { return _swReleasedEvt; }
bool encoderSwPressedFor(uint32_t ms) {
  return _swState && (millis() - _swPressedMs) >= ms;
}
