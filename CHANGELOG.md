# Änderungen

## 1.2.0 – 2026-12-01

Die Bibliothek selbst ist unverändert; neu sind Beispiele und das Repository.

### Neu
- **IppPrinter**: der ESP32 als Netzwerkdrucker „CROFT MX10IPP“
  (IPP Everywhere). Windows 10/11, macOS, Linux, Android und iOS drucken
  ohne eigenen Treiber darauf. PWG-Raster wird skaliert und gerastert,
  Weißraum am Seitenende entfällt; `text/plain` mit den eingebauten
  Schriften. Papierformate 50 mm bis 1 m, darunter Foto 2:3 und 3:4.
  WLAN-Einrichtung über einen eigenen Zugangspunkt mit Einrichtungsseite.
- **DataLogger**, **Receipt**, **BarChart** als eigene Beispiele (bisher nur
  in der Anleitung).
- README mit kurzer englischer Zusammenfassung.
- Repository auf GitHub mit CI: arduino-lint, Builds aller Beispiele für
  ESP32/-S3/-C3 mit Core 3.3.12 und 4.0.0, native Tests (jetzt in
  `extras/test/`).

### Getestet
- IppPrinter: ESP32-S3 mit Windows 11 (Testseite, Ausdrucke aus Programmen),
  Papierformate im Windows-Druckdialog, ESP32-C3 mit WLAN-Einrichtung und IPP-Testclient,
  jeweils Core 3.3.12; mit Core 4.0.0 nur kompiliert.
- DataLogger, Receipt, BarChart: ESP32 (WROOM-32D), Core 3.3.12.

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
