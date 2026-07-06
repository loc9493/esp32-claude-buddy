#pragma once
#include <Adafruit_GFX.h>

// Shared 135x240 UI framebuffer — same logical size as the original
// claude-desktop-buddy TFT_eSprite, so none of the ported drawing code's
// coordinate math changes. Named `spr` to match every ported call site
// (`spr.fillRect(...)`, `spr.print(...)`, etc.) verbatim.
extern GFXcanvas16 spr;

void displayInit();  // SPI + ST7789 init
void displayPush();  // blit spr's buffer to the panel, centered
