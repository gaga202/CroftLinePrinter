/*
  CroftLinePrinter – Balkendiagramm
  ---------------------------------
  Zeigt, wie man eigene Grafik zeilenweise druckt: Jeder Balken besteht
  aus 16 gleichen Pixelzeilen (printRow, 384 Pixel = 48 Byte, LSB = linkes
  Pixel), darüber steht die Beschriftung als normaler Text.

  100 % entspricht CROFT_SAFE_BLACK_DOTS (288 Punkte = 36 mm): Breitere
  schwarze Flächen druckt der Drucker nur grau.

  Board-Core: Arduino-ESP32 3.x oder 4.x.

  © 2026 Dennis Gluth · www.gluth.mobi
*/
#include <CroftLinePrinter.h>

CroftLinePrinter printer;

void balken(const char* name, uint8_t prozent) {
  printer.printf("%s  %u %%\n", name, prozent);
  uint8_t zeile[CROFT_ROW_BYTES];
  memset(zeile, 0, sizeof zeile);
  int breite = prozent * CROFT_SAFE_BLACK_DOTS / 100;   // nicht CROFT_PRINT_WIDTH: sonst grau
  for (int x = 0; x < breite; x++) zeile[x >> 3] |= (uint8_t)(1u << (x & 7));
  for (int i = 0; i < 16; i++) printer.printRow(zeile);
  printer.feed(8);
}

void setup() {
  printer.begin();
  if (!printer.connect("MX")) return;
  printer.setCharsPerLine(32);
  printer.println("Auslastung");
  printer.setCharsPerLine(48);
  balken("Montag", 35);
  balken("Dienstag", 80);
  balken("Mittwoch", 55);
  printer.flush();
}

void loop() { printer.loop(); }
