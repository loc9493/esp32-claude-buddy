#include "st7789.h"

// Command bytes — from st7789py.py.
static const uint8_t ST77XX_SWRESET = 0x01;
static const uint8_t ST77XX_SLPOUT  = 0x11;
static const uint8_t ST77XX_INVON   = 0x21;
static const uint8_t ST77XX_DISPON  = 0x29;
static const uint8_t ST77XX_CASET   = 0x2A;
static const uint8_t ST77XX_RASET   = 0x2B;
static const uint8_t ST77XX_RAMWR   = 0x2C;
static const uint8_t ST77XX_NORON   = 0x13;
static const uint8_t ST77XX_COLMOD  = 0x3A;
static const uint8_t ST7789_MADCTL  = 0x36;

static const uint8_t MADCTL_MY  = 0x80;
static const uint8_t MADCTL_MX  = 0x40;
static const uint8_t MADCTL_MV  = 0x20;
static const uint8_t MADCTL_BGR = 0x08;

static const uint8_t ColorMode_16bit_65K = 0x55;  // ColorMode_65K | ColorMode_16bit

ST7789::ST7789(SPIClass& spi, int8_t cs, int8_t dc, int8_t rst,
               int16_t width, int16_t height, int16_t xstart, int16_t ystart)
  : _spi(spi), _cs(cs), _dc(dc), _rst(rst),
    _width(width), _height(height), _xstart(xstart), _ystart(ystart) {}

void ST7789::writeCommand(uint8_t cmd) {
  csLow();
  dcLow();
  _spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
  _spi.transfer(cmd);
  _spi.endTransaction();
  csHigh();
}

void ST7789::writeData(const uint8_t* data, size_t len) {
  csLow();
  dcHigh();
  _spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
  _spi.transferBytes(data, nullptr, len);
  _spi.endTransaction();
  csHigh();
}

void ST7789::hardReset() {
  csLow();
  digitalWrite(_rst, HIGH); delay(50);
  digitalWrite(_rst, LOW);  delay(50);
  digitalWrite(_rst, HIGH); delay(150);
  csHigh();
}

void ST7789::softReset() {
  writeCommand(ST77XX_SWRESET);
  delay(150);
}

void ST7789::setColorMode(uint8_t mode) {
  writeCommand(ST77XX_COLMOD);
  uint8_t m = mode & 0x77;
  writeData(&m, 1);
}

void ST7789::setMemAccessMode(uint8_t rotation) {
  uint8_t value;
  switch (rotation & 3) {
    case 0:  value = 0; break;
    case 1:  value = MADCTL_MX | MADCTL_MV; break;
    case 2:  value = MADCTL_MX | MADCTL_MY; break;
    default: value = MADCTL_MY | MADCTL_MV; break;
  }
  value |= MADCTL_BGR;
  writeCommand(ST7789_MADCTL);
  writeData(&value, 1);
}

void ST7789::setWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  if (x0 > x1 || x1 >= _width)  return;
  if (y0 > y1 || y1 >= _height) return;
  x0 += _xstart; x1 += _xstart;
  y0 += _ystart; y1 += _ystart;

  uint8_t colBuf[4] = { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 };
  writeCommand(ST77XX_CASET);
  writeData(colBuf, 4);

  uint8_t rowBuf[4] = { (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1 };
  writeCommand(ST77XX_RASET);
  writeData(rowBuf, 4);

  writeCommand(ST77XX_RAMWR);
}

void ST7789::init() {
  pinMode(_cs, OUTPUT);
  pinMode(_dc, OUTPUT);
  pinMode(_rst, OUTPUT);

  hardReset();
  softReset();
  writeCommand(ST77XX_SLPOUT);

  setColorMode(ColorMode_16bit_65K);
  delay(50);
  setMemAccessMode(0);

  writeCommand(ST77XX_INVON);
  delay(10);
  writeCommand(ST77XX_NORON);
  delay(10);

  fillRect(0, 0, _width, _height, 0x0000);

  writeCommand(ST77XX_DISPON);
  delay(500);
}

void ST7789::pixel(int16_t x, int16_t y, uint16_t color) {
  setWindow(x, y, x, y);
  uint8_t buf[2] = { (uint8_t)(color >> 8), (uint8_t)color };
  writeData(buf, 2);
}

void ST7789::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  setWindow(x, y, x + w - 1, y + h - 1);
  static const size_t CHUNK_PX = 256;
  uint8_t chunk[CHUNK_PX * 2];
  uint8_t hi = color >> 8, lo = color & 0xFF;
  for (size_t i = 0; i < CHUNK_PX; i++) { chunk[i*2] = hi; chunk[i*2+1] = lo; }

  uint32_t total = (uint32_t)w * h;
  dcHigh();
  while (total > 0) {
    size_t n = total < CHUNK_PX ? total : CHUNK_PX;
    writeData(chunk, n * 2);
    total -= n;
  }
}

void ST7789::blitBuffer(const uint16_t* buffer, int16_t x, int16_t y, int16_t w, int16_t h) {
  setWindow(x, y, x + w - 1, y + h - 1);
  // GFXcanvas16 stores pixels in native (little-endian on ESP32) uint16_t;
  // the panel wants big-endian RGB565 over the wire, so swap bytes here
  // rather than at every draw call.
  static const size_t CHUNK_PX = 256;
  uint8_t chunk[CHUNK_PX * 2];
  uint32_t total = (uint32_t)w * h;
  size_t src = 0;
  dcHigh();
  while (total > 0) {
    size_t n = total < CHUNK_PX ? total : CHUNK_PX;
    for (size_t i = 0; i < n; i++) {
      uint16_t px = buffer[src + i];
      chunk[i*2]   = px >> 8;
      chunk[i*2+1] = px & 0xFF;
    }
    writeData(chunk, n * 2);
    src += n;
    total -= n;
  }
}
