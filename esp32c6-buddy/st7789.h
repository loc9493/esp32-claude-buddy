#pragma once
#include <Arduino.h>
#include <SPI.h>

// Direct C++ port of st7789py.py (MicroPython ST7789 driver) for
// Arduino/ESP32. Synchronous only — the uasyncio variant in the Python
// source has no Arduino equivalent in play here.
class ST7789 {
public:
  ST7789(SPIClass& spi, int8_t cs, int8_t dc, int8_t rst,
         int16_t width, int16_t height, int16_t xstart = 0, int16_t ystart = 0);

  void init();
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
  void pixel(int16_t x, int16_t y, uint16_t color);
  // Blits a pre-encoded RGB565 buffer (big-endian per pixel, matching the
  // panel's native byte order) into the window starting at (x, y).
  void blitBuffer(const uint16_t* buffer, int16_t x, int16_t y, int16_t w, int16_t h);

  int16_t width()  const { return _width; }
  int16_t height() const { return _height; }

private:
  SPIClass& _spi;
  int8_t  _cs, _dc, _rst;
  int16_t _width, _height, _xstart, _ystart;

  void csLow()  { digitalWrite(_cs, LOW); }
  void csHigh() { digitalWrite(_cs, HIGH); }
  void dcLow()  { digitalWrite(_dc, LOW); }
  void dcHigh() { digitalWrite(_dc, HIGH); }

  void writeCommand(uint8_t cmd);
  void writeData(const uint8_t* data, size_t len);
  void hardReset();
  void softReset();
  void setColorMode(uint8_t mode);
  // rotation: 0..3, standard 0/90/180/270. BGR bit is always set — most
  // generic ST7789 breakouts are BGR-ordered panels. If first bring-up
  // shows red/blue swapped, flip the BGR bit here (see Task 2 Step 4 note).
  void setMemAccessMode(uint8_t rotation);
  void setWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
};
