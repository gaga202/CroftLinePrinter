/*
  CroftLinePrinter – Kassenbon
  ----------------------------
  Druckt nach dem Verbinden einen Kassenbon: Kopf groß und zentriert,
  Posten mit Punkten bis zum Betrag (leftRight), Summe fett.

  Akzentbuchstaben wie "É" sind nicht im Zeichensatz und würden als "?"
  gedruckt – deshalb "CAFE".
  Board-Core: Arduino-ESP32 3.x oder 4.x.

  © 2026 Dennis Gluth · www.gluth.mobi
*/
#include <CroftLinePrinter.h>

CroftLinePrinter printer;

struct Posten { const char* name; int menge; float preis; };
const Posten posten[] = { {"Kaffee", 2, 2.50}, {"Apfelkuchen", 1, 3.20}, {"Wasser", 1, 2.30} };

void bon() {
  printer.resetStyle();
  printer.setCharsPerLine(24);
  printer.setAlign(CroftAlign::Center);
  printer.setBold(true);
  printer.println("CAFE AM MARKT");
  printer.resetStyle();
  printer.setCharsPerLine(42);
  printer.setAlign(CroftAlign::Center);
  printer.println("Marktplatz 1, 12345 Musterstadt");
  printer.setAlign(CroftAlign::Left);
  printer.separator('=');

  float summe = 0;
  char links[32], rechts[16];
  for (const Posten& p : posten) {
    float betrag = p.menge * p.preis;
    summe += betrag;
    snprintf(links, sizeof links, "%dx %s", p.menge, p.name);
    snprintf(rechts, sizeof rechts, "%.2f €", betrag);
    printer.leftRight(links, rechts, '.');
  }
  printer.separator('-');
  snprintf(rechts, sizeof rechts, "%.2f €", summe);
  printer.setBold(true);
  printer.leftRight("SUMME", rechts);
  printer.setBold(false);
  printer.println();
  printer.setAlign(CroftAlign::Center);
  printer.println("Vielen Dank!");
  printer.resetStyle();
  printer.settings().endFeed = 80;
  printer.flush();
}

void setup() {
  printer.begin();
  if (printer.connect("MX")) bon();
}

void loop() { printer.loop(); }
