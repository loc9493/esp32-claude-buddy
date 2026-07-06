#pragma once
#include <stdint.h>

void encoderInit();

// Call once per loop() iteration, before reading any other encoder state.
void encoderTick();

// Net rotation detents since the last call (sign = direction). Resets to
// zero after every read — call this exactly once per loop() iteration and
// reuse the returned value; a second call in the same iteration returns 0.
int8_t encoderReadDelta();

// Switch (SW) state — mirrors the isPressed/wasPressed/wasReleased/
// pressedFor surface the original M5.BtnA code already calls.
bool encoderSwPressed();
bool encoderSwWasPressed();
bool encoderSwWasReleased();
bool encoderSwPressedFor(uint32_t ms);
