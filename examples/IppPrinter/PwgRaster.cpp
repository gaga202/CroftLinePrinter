#include "PwgRaster.h"
#include <memory>
#include <new>

static const uint16_t OUT = CROFT_PRINT_WIDTH;   // 384 Pixel Druckbreite

static uint32_t be32(const uint8_t* p) {
  return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

// Nimmt Graustufenzeilen (0 = schwarz, 255 = weiß) beliebiger Breite an,
// skaliert sie auf 384 Pixel, rastert sie und druckt sie.
class GrayToPrinter {
public:
  explicit GrayToPrinter(CroftLinePrinter& p) : _p(p) {}
  ~GrayToPrinter() { free(_map); }

  bool begin(uint32_t width) {
    _w = width;
    free(_map); _map = nullptr;
    _rowsIn = _emitted = 0;
    _bucketRows = 0;
    _white = 0;
    memset(_sum, 0, sizeof _sum);
    memset(_errA, 0, sizeof _errA);
    memset(_errB, 0, sizeof _errB);
    if (_w > OUT) {                       // verkleinern: Quellspalte -> Zielspalte
      _map = (uint16_t*)malloc(_w * sizeof(uint16_t));
      if (!_map) return false;
      memset(_cnt, 0, sizeof _cnt);
      for (uint32_t x = 0; x < _w; x++) {
        _map[x] = (uint16_t)(x * OUT / _w);
        _cnt[_map[x]]++;
      }
    }
    return true;
  }

  void line(const uint8_t* g) {
    uint8_t out[OUT];
    if (_w <= OUT) {                      // schmaler oder gleich: mittig, 1:1
      memset(out, 255, OUT);
      memcpy(out + (OUT - _w) / 2, g, _w);
      emit(out);
      return;
    }
    for (uint32_t x = 0; x < _w; x++) _sum[_map[x]] += g[x];
    _bucketRows++;
    _rowsIn++;
    // gleiches Verhältnis auch senkrecht: Zeile ausgeben, sobald genug gesammelt
    if ((uint64_t)_rowsIn * OUT >= (uint64_t)(_emitted + 1) * _w) {
      for (uint16_t x = 0; x < OUT; x++)
        out[x] = (uint8_t)(_sum[x] / ((uint32_t)_cnt[x] * _bucketRows));
      emit(out);
      _emitted++;
      memset(_sum, 0, sizeof _sum);
      _bucketRows = 0;
    }
  }

  /// Seitenende: Weißraum, der noch aussteht, wird nicht gedruckt
  void endPage() { _white = 0; }

private:
  void emit(const uint8_t* g) {
    uint8_t row[CROFT_ROW_BYTES];
    memset(row, 0, sizeof row);
    bool black = false;
    int16_t* cur = _errA;
    int16_t* nxt = _errB;
    for (uint16_t x = 0; x < OUT; x++) {        // Floyd-Steinberg
      int v = g[x] + cur[x + 1];
      int o = v < 128 ? 0 : 255;
      if (o == 0) { row[x >> 3] |= (uint8_t)(1u << (x & 7)); black = true; }
      int e = v - o;
      cur[x + 2] += (int16_t)(e * 7 / 16);
      nxt[x]     += (int16_t)(e * 3 / 16);
      nxt[x + 1] += (int16_t)(e * 5 / 16);
      nxt[x + 2] += (int16_t)(e / 16);
    }
    memcpy(_errA, _errB, sizeof _errA);
    memset(_errB, 0, sizeof _errB);

    if (!black) { _white++; return; }           // Weißraum erst bei Bedarf vorschieben
    if (_white) { _p.feed(_white); _white = 0; }
    _p.printRow(row);
  }

  CroftLinePrinter& _p;
  uint32_t _w = 0;
  uint16_t* _map = nullptr;
  uint16_t _cnt[OUT];
  uint32_t _sum[OUT];
  uint32_t _rowsIn = 0, _emitted = 0, _bucketRows = 0;
  int16_t _errA[OUT + 2], _errB[OUT + 2];
  uint16_t _white = 0;
};

// Eine entpackte Rasterzeile in Graustufen umrechnen
static void toGray(const uint8_t* line, uint8_t* gray, uint32_t w, uint32_t bpp, uint32_t cs) {
  const bool inkIsOne = (cs == 3);           // Farbraum "black": 1/255 = schwarz
  if (bpp == 1) {
    for (uint32_t x = 0; x < w; x++) {
      bool bit = line[x >> 3] & (0x80 >> (x & 7));
      gray[x] = (bit == inkIsOne) ? 0 : 255;
    }
  } else if (bpp == 8) {
    for (uint32_t x = 0; x < w; x++) gray[x] = inkIsOne ? 255 - line[x] : line[x];
  } else {                                   // 24 bit RGB
    for (uint32_t x = 0; x < w; x++) {
      const uint8_t* p = line + x * 3;
      gray[x] = (uint8_t)((p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8);
    }
  }
}

PwgResult printPwgRaster(ByteSource& in, CroftLinePrinter& printer) {
  PwgResult r;
  uint8_t sync[4];
  if (in.read(sync, 4) != 4 || memcmp(sync, "RaS2", 4) != 0) { r.error = "kein PWG-Raster"; return r; }

  static uint8_t hdr[1796];                  // Seitenkopf (cups_page_header2_t)
  GrayToPrinter* outp = new (std::nothrow) GrayToPrinter(printer);   // ~4 KB: nicht auf den Stapel
  if (!outp) { r.error = "zu wenig Speicher"; return r; }
  std::unique_ptr<GrayToPrinter> holder(outp);
  GrayToPrinter& out = *outp;

  while (true) {
    size_t n = in.read(hdr, sizeof hdr);
    if (n == 0) break;                       // keine weitere Seite
    if (n != sizeof hdr) { r.error = "Seitenkopf unvollständig"; return r; }

    uint32_t w   = be32(hdr + 372);          // cupsWidth
    uint32_t h   = be32(hdr + 376);          // cupsHeight
    uint32_t bpp = be32(hdr + 388);          // cupsBitsPerPixel
    uint32_t bpl = be32(hdr + 392);          // cupsBytesPerLine
    uint32_t cs  = be32(hdr + 400);          // cupsColorSpace
    if (w == 0 || h == 0 || w > 10000 || (bpp != 1 && bpp != 8 && bpp != 24) ||
        bpl != (w * bpp + 7) / 8) {
      r.error = "Seitenformat nicht unterstützt"; return r;
    }
    const uint32_t unit = bpp < 8 ? 1 : bpp / 8;    // Einheit der Kompression
    const uint8_t white = (cs == 3) ? 0x00 : 0xFF;

    uint8_t* line = (uint8_t*)malloc(bpl);
    uint8_t* gray = (uint8_t*)malloc(w);
    if (!line || !gray || !out.begin(w)) {
      free(line); free(gray); r.error = "zu wenig Speicher"; return r;
    }

    const char* err = nullptr;
    uint32_t y = 0;
    while (y < h && !err) {
      int rep = in.read();                   // Zeile wird rep+1 mal wiederholt
      if (rep < 0) { err = "Daten zu kurz"; break; }
      uint32_t pos = 0;
      while (pos < bpl) {
        int c = in.read();
        if (c < 0) { err = "Daten zu kurz"; break; }
        if (c == 128) {                      // Rest der Zeile weiß
          memset(line + pos, white, bpl - pos);
          pos = bpl;
        } else if (c < 128) {                // ein Pixel c+1 mal
          uint8_t px[3];
          if (in.read(px, unit) != unit) { err = "Daten zu kurz"; break; }
          for (int i = 0; i <= c && pos + unit <= bpl; i++) { memcpy(line + pos, px, unit); pos += unit; }
        } else {                             // 257-c Pixel wörtlich
          uint32_t cnt = (uint32_t)(257 - c) * unit;
          if (pos + cnt > bpl) { err = "Daten fehlerhaft"; break; }
          if (in.read(line + pos, cnt) != cnt) { err = "Daten zu kurz"; break; }
          pos += cnt;
        }
      }
      if (err) break;
      toGray(line, gray, w, bpp, cs);
      for (int i = 0; i <= rep && y < h; i++, y++) out.line(gray);
      if (!printer.isConnected()) err = "Verbindung zum Drucker verloren";
    }
    free(line); free(gray);
    out.endPage();
    if (err) { r.error = err; return r; }
    r.pages++;
  }
  r.ok = r.pages > 0;
  if (!r.ok) r.error = "keine Seite";
  return r;
}
