# Änderungen

## 1.3.1 – 2026-12-12

### Geändert
- `rule()` zeichnet höchstens 288 Punkte (36 mm) breit, mittig. Breitere
  Linien hat der Drucker nur grau gedruckt.
- Beispiel BarChart: 100 % entsprechen 288 Punkten statt der vollen Breite.

### Neu
- Konstanten `CROFT_SAFE_BLACK_DOTS` (288) und `CROFT_DENSE_ROW_DOTS` (300).
- Mit `setDebug()` meldet die Bibliothek am Auftragsende, wie viele
  Pixelzeilen mehr als 300 schwarze Punkte hatten (diese kommen grau).

### Doku
- Grenze der Mini-Drucker gemessen (MX10): bis 288 schwarze Punkte pro Zeile
  tiefschwarz, ab etwa 330 grau, volle 384 deutlich grau; ein Raster wird noch
  heller. Hinweise bei `setInverse()`, `rule()`, `printRow()`, `energy`.

### Getestet
- MX10 mit ESP32-C3 (Core 3.3.12): Balken mit 288 Punkten schwarz, 384 Punkte grau,
  `rule()` mittig; die Debug-Meldung zu grauen Zeilen erscheint.

## 1.3.0 – 2026-12-12

### Neu
- **DP-Drucker** (DP_L1, DP_L1S …, App „Pocket Printer“): Dienst `FF00`,
  ESC/POS-artige Befehle, Rasterblöcke „GS v 0“ und Flusskontrolle über
  Credits. Das Protokoll wird beim Verbinden automatisch erkannt.
- `family()` und `CroftPrinterFamily` (MX/DP), `settings().dpDensity`
  (0 hell … 2 dunkel), `CroftPrinterState::CoverOpen`.
- Bilder für DP_L1S & Co. im zlib-Format (`1F 10`), wie die Hersteller-App –
  der DP_L1S nimmt unkomprimierte Bilder nicht an. Die Daten gehen als
  „stored“-Block (ohne Rechenaufwand). `settings().dpCompress`: -1 automatisch,
  0 nie, 1 immer.
- Vor jedem DP-Auftrag wird der Status abgefragt; ohne Papier oder bei offenem
  Deckel wird der Auftrag verworfen.
- Schutz für DP-Drucker: nie mehr Credits ansammeln, als der Drucker auf einmal
  vergibt; hängt der Drucker 30 s mitten im Bild, wird bis zum Neuverbinden
  nichts mehr gesendet (statt weiterzusenden und Zeichensalat zu erzeugen).
- Native Tests mit simuliertem DP-Drucker (`driver_test_dp`), zlib- und
  unkomprimierter Durchlauf; die zlib-Blöcke werden entpackt und per Adler-32
  geprüft (zlib ist dafür nicht nötig; ist zlib vorhanden, zusätzlich gegengeprüft).
- README: Liste kompatibler Drucker.

### Geändert
- `connect()` sucht standardmäßig nach MX- **und** DP-Druckern (Filter `""`
  statt `"MX"`). Mit `connect("MX")` bleibt das alte Verhalten erhalten.
- Beispiele LinePrinterDemo und SerialToPrinter verbinden mit beiden Familien.

### Getestet
- MX10 mit ESP32-C3 (Core 3.3.12): LinePrinterDemo, IppPrinter (Text, Raster,
  Windows-Testseite) – unverändert korrekt.

### Hinweis
- Mit DP-Druckern am ESP32 noch nicht auf echter Hardware getestet.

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
