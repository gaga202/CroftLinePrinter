/*
  CroftLinePrinter – Demo
  -----------------------
  Verbindet einen ESP32 per Bluetooth LE mit einem Thermo-Minidrucker (MX10)
  und druckt eine Vorführseite: alle Schriftgrößen, Textattribute und einen
  Beispiel-Kassenbon. Danach druckt die BOOT-Taste eine Statuszeile.

  Hardware: ESP32 / ESP32-S3 / ESP32-C3 (mit BLE), Drucker eingeschaltet.
  Board-Core: Arduino-ESP32 3.x oder 4.x.
  Hinweis: Bei "Sketch too big" unter Werkzeuge > Partition Scheme
           "Huge APP (3MB No OTA)" wählen – die BLE-Bibliothek ist groß.
           ESP32-C3 u. a. mit USB direkt am Chip: Werkzeuge > USB CDC On Boot
           > "Enabled", sonst bleibt der serielle Monitor leer.

  © 2026 Dennis Gluth · www.gluth.mobi
*/
#include <CroftLinePrinter.h>

// BOOT-Taste: GPIO 0 bei ESP32/ESP32-S3, GPIO 9 bei ESP32-C3
#if CONFIG_IDF_TARGET_ESP32C3
const int BUTTON_PIN = 9;
#else
const int BUTTON_PIN = 0;
#endif

CroftLinePrinter printer;

void demoPage() {
  printer.resetStyle();

  // Überschrift: groß, zentriert, invers
  printer.setCharsPerLine(16);
  printer.setAlign(CroftAlign::Center);
  printer.setInverse(true);
  printer.println(" CROFT ");
  printer.setInverse(false);
  printer.setCharsPerLine(32);
  printer.println("Zeilendrucker-Demo");
  printer.rule();

  // Alle Größen
  printer.setAlign(CroftAlign::Left);
  const uint8_t sizes[] = { 96, 80, 64, 48, 42, 32, 24 };
  for (uint8_t cpl : sizes) {
    printer.setCharsPerLine(cpl);
    printer.printf("%u Zeichen: Grüße! Äpfel & Öl, 12,50 € bei 21 °C\n", cpl);
  }

  // Attribute
  printer.setCharsPerLine(32);
  printer.separator('=');
  printer.setBold(true);       printer.println("Fett gedruckt");      printer.setBold(false);
  printer.setUnderline(true);  printer.println("Unterstrichen");      printer.setUnderline(false);
  printer.setInverse(true);    printer.println(" Invers ");           printer.setInverse(false);
  printer.setDoubleHeight(true); printer.println("Doppelt hoch");     printer.setDoubleHeight(false);
  printer.setAlign(CroftAlign::Center); printer.println("zentriert");
  printer.setAlign(CroftAlign::Right);  printer.println("rechtsbündig");
  printer.setAlign(CroftAlign::Left);

  // Kassenbon
  printer.separator('=');
  printer.setCharsPerLine(42);
  printer.leftRight("2x Kaffee", "5,00 €", '.');
  printer.leftRight("1x Apfelkuchen", "3,20 €", '.');
  printer.leftRight("1x Mineralwasser", "2,30 €", '.');
  printer.separator('-');
  printer.setBold(true);
  printer.leftRight("SUMME", "10,50 €");
  printer.setBold(false);
  printer.println();
  printer.setAlign(CroftAlign::Center);
  printer.println("Vielen Dank für Ihren Besuch!");
  printer.resetStyle();

  printer.flush();             // Auftrag beenden und Papier vorschieben
}

void statusLine() {
  printer.setCharsPerLine(48);
  int t = printer.temperature();       // -1, solange der Drucker keine gemeldet hat
  if (t >= 0) printer.printf("Laufzeit %lu s  ·  Kopf %d °C\n", millis() / 1000, t);
  else        printer.printf("Laufzeit %lu s\n", millis() / 1000);
  // Kein flush(): printer.loop() schließt den Auftrag nach 1,5 s ohne Text ab
}

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  printer.setDebug(Serial);     // Meldungen im seriellen Monitor
  printer.begin("CROFT-Demo");

  // Bewährte Werte für den MX10 sind voreingestellt; bei Bedarf anpassen:
  // printer.settings().energy  = 30000;   // dunkler: 40000
  // printer.settings().quality = 5;
  // printer.settings().endFeed = 64;

  Serial.println("Drucker einschalten ...");
  while (!printer.connect("", 10000)) {     // "" = MX- und DP-Drucker, sonst z. B. "MX10" oder "DP_L1S"
    Serial.println("Nicht gefunden – neuer Versuch");
  }
  Serial.printf("Verbunden mit %s, Schrift bei 48 Zeichen: %s\n",
                printer.printerName().c_str(), printer.renderer().font()->name);
  demoPage();
}

void loop() {
  printer.loop();

  if (!printer.isConnected()) {
    Serial.println("Verbindung verloren – verbinde neu ...");
    printer.connect("", 10000);
    return;
  }

  static bool last = HIGH;
  bool now = digitalRead(BUTTON_PIN);
  if (last == HIGH && now == LOW) statusLine();
  last = now;
  delay(10);
}
