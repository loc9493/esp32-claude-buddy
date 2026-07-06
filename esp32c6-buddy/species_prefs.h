#pragma once
#include <Arduino.h>
#include <Preferences.h>

// Persists the selected ASCII-species index across reboots. Split out of
// stats.h so buddy.cpp doesn't need to pull in (and duplicate) all of
// stats.h's file-static Stats/Settings/name state — this is the only piece
// buddy.cpp actually needs.
static Preferences _speciesPrefs;

inline uint8_t speciesIdxLoad() {
  _speciesPrefs.begin("buddy", true);
  uint8_t v = _speciesPrefs.getUChar("species", 0xFF);
  _speciesPrefs.end();
  return v;
}

inline void speciesIdxSave(uint8_t idx) {
  _speciesPrefs.begin("buddy", false);
  _speciesPrefs.putUChar("species", idx);
  _speciesPrefs.end();
}
