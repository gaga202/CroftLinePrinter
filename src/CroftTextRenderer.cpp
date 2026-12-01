// CroftTextRenderer – siehe Header
#include "CroftTextRenderer.h"
#include <string.h>
#include "fonts/CroftFonts.h"

CroftTextRenderer::CroftTextRenderer()
  : _cpl(48), _cell(8), _sx(1), _sy(1), _heightScale(1), _lineSpacing(2), _tabSize(8),
    _bold(false), _inverse(false), _underline(false), _wordWrap(true),
    _align(CroftAlign::Left), _font(&font8x16) {
  selectFont();
}

bool CroftTextRenderer::setCharsPerLine(uint8_t cpl) {
  if (cpl < 4 || CROFT_PRINT_WIDTH / cpl < 4) return false;   // mindestens 4 px je Zeichen
  _cpl = cpl;
  selectFont();
  return true;
}

void CroftTextRenderer::selectFont() {
  _cell = CROFT_PRINT_WIDTH / _cpl;
  if (_cell < 6) {                       // 65..96 Zeichen: winzige 3x5-Schrift, doppelt hoch
    _font = &font3x5;
    _sx = 1;
  } else {                               // sonst 6x11 oder 8x16, ganzzahlig vergrößert
    const CroftFont* best = nullptr;
    uint8_t bestS = 1;
    unsigned bestW = 0;
    const CroftFont* cand[2] = { &font6x11, &font8x16 };
    for (const CroftFont* f : cand) {
      uint8_t s = _cell / f->width;
      if (s == 0) continue;
      unsigned w = (unsigned)f->width * s;
      if (w >= bestW) { best = f; bestS = s; bestW = w; }   // bei Gleichstand die feinere 8x16
    }
    _font = best;
    _sx = bestS;
  }
  _sy = _sx * _font->yMul;
}

uint16_t CroftTextRenderer::lineHeight() const {
  uint16_t sy = (uint16_t)_sy * _heightScale;
  return (uint16_t)(_font->height * sy + _lineSpacing * (sy > 2 ? sy / 2 : 1));
}

uint8_t CroftTextRenderer::glyphIndex(uint32_t cp) {
  if (cp >= 32 && cp <= 126) return (uint8_t)(cp - 32);
  switch (cp) {
    case 0xC4: return 95;  case 0xD6: return 96;  case 0xDC: return 97;    // Ä Ö Ü
    case 0xE4: return 98;  case 0xF6: return 99;  case 0xFC: return 100;   // ä ö ü
    case 0xDF: case 0x1E9E: return 101;                                    // ß ẞ
    case 0x20AC: case 0x80: return 102;                                    // € (auch CP1252)
    case 0xB0: return 103;                                                 // °
    case 0xB5: case 0x3BC: return 104;                                     // µ
    case 0xA7: return 105;                                                 // §
    // typografische Zeichen auf ASCII abbilden
    case 0xA0: return 0;                                                   // geschütztes Leerzeichen
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2212: return '-' - 32;
    case 0x2018: case 0x2019: case 0x201A: case 0xB4: return '\'' - 32;
    case 0x201C: case 0x201D: case 0x201E: case 0xAB: case 0xBB: return '"' - 32;
    case 0x2026: return '.' - 32;                                          // …
    case 0xD7: return 'x' - 32;                                            // ×
    case 0x2022: case 0xB7: return '*' - 32;                               // • ·
  }
  return '?' - 32;
}

// Liest einen Codepoint; ungültiges UTF-8 wird als Latin-1 gedeutet
static uint32_t nextCodepoint(const uint8_t*& p, const uint8_t* end) {
  uint8_t b = *p++;
  if (b < 0x80) return b;
  int n = (b & 0xE0) == 0xC0 ? 1 : (b & 0xF0) == 0xE0 ? 2 : (b & 0xF8) == 0xF0 ? 3 : 0;
  if (n == 0 || p + n > end) return b;
  uint32_t cp = b & (0x3F >> n);
  for (int i = 0; i < n; i++) {
    if ((p[i] & 0xC0) != 0x80) return b;
    cp = (cp << 6) | (p[i] & 0x3F);
  }
  p += n;
  return cp;
}

uint32_t CroftTextRenderer::renderLine(const char* utf8, size_t len, CroftRowSink sink, void* ctx) {
  // 1) dekodieren, Tabs expandieren
  uint16_t n = 0;
  const uint8_t* p = (const uint8_t*)utf8;
  const uint8_t* end = p + len;
  while (p < end && n < CROFT_MAX_LINE) {
    uint32_t cp = nextCodepoint(p, end);
    if (cp == '\r' || cp == '\n') continue;
    if (cp == '\t') {
      do { _glyphs[n++] = 0; } while (n < CROFT_MAX_LINE && (n % _tabSize) != 0);
      continue;
    }
    if (cp < 32) continue;               // übrige Steuerzeichen ignorieren
    _glyphs[n++] = glyphIndex(cp);
  }
  if (n == 0) return emitPhysical(_glyphs, 0, sink, ctx);   // Leerzeile

  // 2) umbrechen
  uint32_t rows = 0;
  uint16_t pos = 0;
  while (pos < n) {
    uint16_t take = n - pos;
    if (take > _cpl) {
      take = _cpl;
      if (_wordWrap && _glyphs[pos + _cpl] != 0) {        // nicht mitten im Wort trennen
        for (uint16_t i = _cpl; i > _cpl / 3; i--)
          if (_glyphs[pos + i - 1] == 0) { take = i; break; }
      }
    }
    rows += emitPhysical(_glyphs + pos, take, sink, ctx);
    pos += take;
    if (_wordWrap)
      while (pos < n && _glyphs[pos] == 0) pos++;          // Leerzeichen am Zeilenanfang weg
  }
  return rows;
}

static inline void setPx(uint8_t* row, int x) {
  if (x >= 0 && x < CROFT_PRINT_WIDTH) row[x >> 3] |= (uint8_t)(1u << (x & 7));
}

uint32_t CroftTextRenderer::emitPhysical(const uint8_t* g, uint16_t n, CroftRowSink sink, void* ctx) {
  if (n > _cpl) n = _cpl;
  const uint8_t w = _font->width, h = _font->height;
  const uint8_t sx = _sx;
  const uint16_t sy = (uint16_t)_sy * _heightScale;
  const uint16_t glyphRows = h * sy;
  const uint16_t total = lineHeight();
  const int margin = (CROFT_PRINT_WIDTH - _cpl * _cell) / 2;
  int startCell = 0;
  if (_align == CroftAlign::Center) startCell = (_cpl - n) / 2;
  else if (_align == CroftAlign::Right) startCell = _cpl - n;
  // Glyphe innerhalb der Zelle zentrieren
  const int inset = (_cell - w * sx) / 2;
  const uint16_t ulRow = glyphRows < total ? glyphRows : glyphRows - 1;

  uint8_t row[CROFT_ROW_BYTES];
  for (uint16_t y = 0; y < total; y++) {
    memset(row, 0, sizeof(row));
    if (y < glyphRows) {
      const uint8_t gy = y / sy;
      for (uint16_t c = 0; c < n; c++) {
        uint8_t bits = _font->data[(uint16_t)g[c] * h + gy];
        if (!bits) continue;
        const int x0 = margin + (startCell + c) * _cell + inset;
        for (uint8_t gx = 0; gx < w; gx++) {
          if (!(bits & (0x80 >> gx))) continue;
          const int px = x0 + gx * sx;
          for (uint8_t k = 0; k < sx; k++) setPx(row, px + k);
          if (_bold) setPx(row, px + sx);              // fett: 1 Pixel nach rechts verdoppeln
        }
      }
    }
    if (_underline && y == ulRow && n > 0) {
      const int x0 = margin + startCell * _cell;
      for (int x = 0; x < n * _cell; x++) setPx(row, x0 + x);
    }
    if (_inverse && n > 0) {                          // Text weiß auf schwarz
      const int x0 = margin + startCell * _cell, x1 = x0 + n * _cell;
      for (int x = x0; x < x1; x++) row[x >> 3] ^= (uint8_t)(1u << (x & 7));
    }
    sink(row, ctx);
  }
  return total;
}
