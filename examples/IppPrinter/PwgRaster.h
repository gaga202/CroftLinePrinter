// PWG-Raster (image/pwg-raster) Zeile für Zeile drucken.
// Beliebige Seitenbreite wird auf 384 Pixel skaliert, Graustufen werden per
// Fehlerstreuung (Floyd-Steinberg) gerastert, Weißraum am Seitenende entfällt.
#pragma once
#include <Arduino.h>
#include <CroftLinePrinter.h>

/// Datenquelle für das Dokument (z. B. der HTTP-Körper). read() = -1 am Ende.
class ByteSource {
public:
  virtual ~ByteSource() {}
  virtual int read() = 0;
  /// Liest bis zu n Byte; weniger nur am Ende der Daten
  virtual size_t read(uint8_t* buf, size_t n) {
    size_t i = 0;
    for (; i < n; i++) { int c = read(); if (c < 0) break; buf[i] = (uint8_t)c; }
    return i;
  }
};

struct PwgResult {
  uint32_t pages = 0;
  bool ok = false;
  const char* error = "";
};

/// Liest ein komplettes PWG-Raster-Dokument und druckt es.
PwgResult printPwgRaster(ByteSource& in, CroftLinePrinter& printer);
