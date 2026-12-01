/*
  CroftLinePrinter – Messwerte protokollieren
  -------------------------------------------
  Druckt alle 10 Sekunden eine Zeile mit Laufzeit und der Spannung an
  GPIO 4. Nach 5 Sekunden ohne neue Zeile schiebt der Drucker das Papier
  vor. Reißt die Verbindung ab, wird erneut gesucht.

  SENSOR_PIN an das eigene Board anpassen (ein ADC-fähiger Pin).
  Board-Core: Arduino-ESP32 3.x oder 4.x.

  © 2026 Dennis Gluth · www.gluth.mobi
*/
#include <CroftLinePrinter.h>

CroftLinePrinter printer;
const int SENSOR_PIN = 4;

void setup() {
  Serial.begin(115200);
  printer.begin("Messlogger");
  while (!printer.connect("MX", 10000)) Serial.println("Drucker nicht gefunden");
  printer.setCharsPerLine(48);
  printer.setAutoFlush(5000);
  printer.println("Messprotokoll");
  printer.separator('-');
}

void loop() {
  printer.loop();
  if (!printer.isConnected()) { printer.connect("MX", 10000); return; }

  static uint32_t last = 0;
  if (millis() - last >= 10000) {
    last = millis();
    uint32_t mv = analogReadMilliVolts(SENSOR_PIN);
    printer.printf("%8lu s   %4lu mV\n", millis() / 1000, (unsigned long)mv);
  }
}
