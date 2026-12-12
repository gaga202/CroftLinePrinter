// ---------------------------------------------------------------------------
//  CroftTextRenderer – wandelt Textzeilen in 1-Bit-Druckzeilen (384 Pixel)
//
//  Plattformunabhängig (kein Arduino, kein BLE): liefert jede Pixelzeile über
//  einen Callback. So bleibt der RAM-Bedarf minimal (eine Zeile = 48 Byte).
//
//  Teil der Bibliothek CroftLinePrinter · © 2026 Dennis Gluth · www.gluth.mobi
// ---------------------------------------------------------------------------
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "CroftFont.h"

#ifndef CROFT_PRINT_WIDTH
#define CROFT_PRINT_WIDTH 384            // Druckbreite in Pixeln (58-mm-Drucker)
#endif
#define CROFT_ROW_BYTES (CROFT_PRINT_WIDTH / 8)

// Grenze der Mini-Drucker (gemessen am MX10): Pixelzeilen mit mehr als etwa
// 300 schwarzen Punkten kommen grau, weil die Heizleistung nicht für alle
// Punkte reicht. Bis 288 Punkte (36 mm, 75 %) drucken sie tiefschwarz.
#ifndef CROFT_SAFE_BLACK_DOTS
#define CROFT_SAFE_BLACK_DOTS 288        // so breit dürfen schwarze Flächen sicher sein
#endif
#ifndef CROFT_DENSE_ROW_DOTS
#define CROFT_DENSE_ROW_DOTS 300         // ab hier wird eine Zeile grau
#endif

#ifndef CROFT_MAX_LINE
#define CROFT_MAX_LINE 512               // max. Zeichen (Codepoints) pro logischer Zeile
#endif

enum class CroftAlign : uint8_t { Left, Center, Right };

/// Wird für jede fertige Pixelzeile aufgerufen (48 Byte, LSB = linkes Pixel)
typedef void (*CroftRowSink)(const uint8_t* row, void* ctx);

class CroftTextRenderer {
public:
  CroftTextRenderer();

  /// Zeichen pro Zeile (4..96). Schrift und Skalierung werden automatisch gewählt.
  bool setCharsPerLine(uint8_t cpl);
  uint8_t charsPerLine() const { return _cpl; }

  /// Zusätzliche Vergrößerung in der Höhe (1 = normal, 2 = doppelt hoch ...)
  void setHeightScale(uint8_t f) { _heightScale = f < 1 ? 1 : (f > 4 ? 4 : f); }
  void setBold(bool on)          { _bold = on; }
  void setInverse(bool on)       { _inverse = on; }
  void setUnderline(bool on)     { _underline = on; }
  void setAlign(CroftAlign a)    { _align = a; }
  void setLineSpacing(uint8_t px){ _lineSpacing = px; }
  void setTabSize(uint8_t n)     { _tabSize = n ? n : 1; }
  /// Zeilenumbruch an Wortgrenzen (Standard) oder hart nach N Zeichen
  void setWordWrap(bool on)      { _wordWrap = on; }

  bool bold() const { return _bold; }
  CroftAlign align() const { return _align; }

  /// Ausgewählte Schrift und Maße (zur Info / Debug-Ausgabe)
  const CroftFont* font() const { return _font; }
  uint8_t cellWidth() const  { return _cell; }
  uint8_t scaleX() const     { return _sx; }
  uint8_t scaleY() const     { return _sy * _heightScale; }
  uint16_t lineHeight() const;

  /// Rendert eine logische Zeile (UTF-8 oder Latin-1, ohne '\n').
  /// Zu lange Zeilen werden umgebrochen. Gibt die Anzahl Pixelzeilen zurück.
  uint32_t renderLine(const char* utf8, size_t len, CroftRowSink sink, void* ctx);

  /// Codepoint -> Glyphen-Index (0..CROFT_GLYPH_COUNT-1), unbekannt -> '?'
  static uint8_t glyphIndex(uint32_t cp);

private:
  uint8_t _cpl, _cell, _sx, _sy, _heightScale, _lineSpacing, _tabSize;
  bool _bold, _inverse, _underline, _wordWrap;
  CroftAlign _align;
  const CroftFont* _font;
  uint8_t _glyphs[CROFT_MAX_LINE];

  void selectFont();
  uint32_t emitPhysical(const uint8_t* g, uint16_t n, CroftRowSink sink, void* ctx);
};
