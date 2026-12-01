# Änderungen

## Unveröffentlicht

- Neue Beispiele DataLogger, Receipt und BarChart (bisher nur in der Anleitung),
  auf dem MX10 mit ESP32 (WROOM-32D) und Core 3.3.12 getestet.
- Neues Beispiel IppPrinter: der ESP32 als Netzwerkdrucker (IPP Everywhere,
  PWG-Raster und Text), WLAN-Einrichtung über einen eigenen Zugangspunkt;
  unter Windows 11 mit ESP32-S3 getestet, auf dem ESP32-C3 mit IPP-Testclient.
- README: kurze englische Zusammenfassung.
- Repository auf GitHub mit CI (arduino-lint, Builds für Core 3.x/4.x,
  native Tests); Tests liegen jetzt in `extras/test/`.

## 1.1.0 – 2026-12-01

### Neu
- Unterstützung für den Arduino-ESP32-Core 4.x mit seiner neuen
  BLE-Bibliothek (`BLE.h`); Core 3.x weiterhin, mit Bluedroid und NimBLE.
- `end()`: Auftrag abschließen und Verbindung trennen (Gegenstück zu `begin()`).
- `poll()`: anderer Name für `loop()`, wie bei anderen Arduino-Bibliotheken.
- `setDebug()` gibt zusätzlich jede Meldung des Druckers als Hex aus.
- Ausführliche Dokumentation in `docs/` (Anleitung und API-Referenz).

### Verbessert
- Klassischer ESP32 mit Core 3.x (Bluedroid): Die größere MTU wird
  nachgefordert, wenn die automatische Aushandlung scheitert – dadurch volle
  Paketgröße (180 statt 20 Byte), der Druck ist rund neunmal schneller.
- LinePrinterDemo druckt die Kopftemperatur nur, wenn der Drucker eine
  gemeldet hat.
- `keywords.txt` vollständig, Lizenz heißt jetzt `LICENSE.txt`, erzeugte
  Schriftdaten liegen in `src/fonts/`.

### Getestet
- MX10 mit ESP32 (WROOM-32D), ESP32-S3 und ESP32-C3, jeweils mit
  Core 3.3.12 und 4.0.0.

## 1.0.0 – 2026-11-30

- Erste Version.
