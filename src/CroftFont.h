// Schriftbeschreibung für CroftLinePrinter (Daten in fonts/CroftFonts.h)
#pragma once
#include <stdint.h>

#define CROFT_GLYPH_COUNT 106   // ASCII 32..126 + Ä Ö Ü ä ö ü ß € ° µ §

struct CroftFont {
  uint8_t width;        // Glyphenbreite in Pixeln (<= 8)
  uint8_t height;       // Glyphenhöhe in Pixeln
  uint8_t yMul;         // zusätzliche vertikale Streckung (3x5 wirkt doppelt hoch besser)
  const uint8_t* data;  // CROFT_GLYPH_COUNT * height Bytes, Bit 7 = linkes Pixel
  const char* name;
};
