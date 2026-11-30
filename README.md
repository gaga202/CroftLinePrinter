# CroftLinePrinter

Arduino-Bibliothek für den **ESP32**: Ein Bluetooth-Thermo-Minidrucker
(MX10 und baugleiche Geräte mit dem Protokoll „51 78“, Service `AE30`) wird
zum **Zeilendrucker** – ideal als Log-, Protokoll- oder Bondrucker.

```cpp
#include <CroftLinePrinter.h>
CroftLinePrinter printer;

void setup() {
  printer.begin();
  printer.connect("MX");                  // Drucker suchen und verbinden
  printer.setCharsPerLine(32);
  printer.println("Hallo Welt! Grüße, 12,50 €");
  printer.flush();                        // Auftrag beenden, Papier vorschieben
}
void loop() { printer.loop(); }
```

## Funktionen

- erbt von Arduino `Print`: `print`, `println`, `printf`, Zahlen, `String` …
- **eingebettete Schriften** – keine SD-Karte, kein Download:

  | Zeichen/Zeile | Schrift | Vergrößerung |
  |---|---|---|
  | 65–96 (z. B. 80, 96) | 3x5 | doppelt hoch |
  | 49–64 (z. B. 64) | 6x11 | 1× |
  | 33–48 (z. B. 42, 48) | 8x16 | 1× |
  | 25–32 (z. B. 32) | 6x11 | 2× |
  | 22–24 | 8x16 | 2× |
  | 17–21 | 6x11 | 3× |
  | 16 | 8x16 | 3× |

- UTF-8 mit **Ä Ö Ü ä ö ü ß € ° µ §**, typografische Zeichen („ “ – …) werden ersetzt
- automatischer Zeilenumbruch an Wortgrenzen, Tabulatoren
- **fett, invers, unterstrichen, doppelt hoch**, links/zentriert/rechts
- `separator()`, `rule()`, `leftRight("Summe", "12,50 €", '.')`, `feed()`
- `printRow()` für eigene Grafik (48 Byte = 384 Pixel)
- Flusskontrolle des Druckers, automatische Energie-Anpassung bei heißem Druckkopf
- sehr wenig RAM: Text wird Pixelzeile für Pixelzeile gestreamt

## Installation

1. Ordner `CroftLinePrinter` nach `Dokumente\Arduino\libraries\` kopieren
   (oder in der Arduino IDE: *Sketch › Bibliothek einbinden › .ZIP-Bibliothek hinzufügen*).
2. Board: ESP32, ESP32-S3 oder ESP32-C3 mit Arduino-ESP32-Core 3.x oder 4.x
   (getestet). ESP32-C6 und Core 2.x sollten ebenfalls gehen, sind aber ungetestet.
3. *Datei › Beispiele › CroftLinePrinter › LinePrinterDemo* öffnen und hochladen.
4. Bei „Sketch too big“: *Werkzeuge › Partition Scheme › Huge APP (3MB No OTA)*.
5. Boards, deren USB-Buchse direkt am ESP32 hängt (typisch bei ESP32-C3 und
   vielen S3-Boards, „USB JTAG/serial debug unit“): *Werkzeuge › USB CDC On
   Boot › Enabled* wählen, sonst bleibt der serielle Monitor leer.

Der ESP32-S2 hat kein Bluetooth und wird nicht unterstützt.

## Beispiele

- **LinePrinterDemo** – Vorführseite mit allen Größen, Attributen und einem
  Kassenbon; die BOOT-Taste druckt eine Statuszeile.
- **SerialToPrinter** – alles, was im seriellen Monitor eingegeben wird,
  wird gedruckt. Befehle wie `/cpl 48`, `/bold on`, `/center`, `/feed`.

## Wichtige Funktionen

| Funktion | Bedeutung |
|---|---|
| `begin(name)` | BLE starten (einmal in `setup()`) |
| `connect(filter, timeoutMs)` | Drucker suchen; Filter = Namensanfang (`"MX10"`, `"MX"`, `""`) |
| `connectAddress("aa:bb:…")` | direkt per MAC-Adresse verbinden |
| `isConnected()` / `disconnect()` | Verbindung prüfen / trennen |
| `setCharsPerLine(n)` | 4…96 Zeichen, Schrift wird automatisch gewählt |
| `setBold`, `setInverse`, `setUnderline`, `setDoubleHeight`, `setAlign` | Textattribute (gelten zeilenweise) |
| `resetStyle()` | alle Attribute zurücksetzen |
| `separator('-')`, `rule(2)`, `leftRight(l, r, '.')` | Linien und Spalten |
| `feed(n)` | n Pixelzeilen vorschieben (8 Zeilen ≈ 1 mm) |
| `flush()` / `endJob(n)` | Auftrag beenden und vorschieben |
| `loop()` | in `loop()` aufrufen: beendet Aufträge nach `setAutoFlush(ms)` Pause |
| `settings()` | `quality`, `energy`, `density`, `speed`, `endFeed` |
| `temperature()`, `state()`, `requestState()` | Kopftemperatur und Status |
| `setDebug(Serial)` | Meldungen ausgeben |

Textattribute gelten jeweils für ganze Zeilen: Ein Attributwechsel druckt
eine angefangene Zeile vorher aus.

## Druckqualität

Voreingestellt sind die bewährten Werte für den MX10: Qualität 5,
Energie 30000, Dichte 200, Geschwindigkeit 10. Zu blass → `energy` erhöhen
(bis 40000), zu dunkel oder Drucker wird heiß → senken. Bei langen Ausdrucken
den Drucker zwischendurch abkühlen lassen.

Die Kopftemperatur (`temperature()`) kennt die Bibliothek nur, wenn der
Drucker sie von sich aus meldet – abfragen lässt sie sich nicht. Der MX10
tut das nur gelegentlich (mal nach dem Verbinden, mal nach einem Druck,
oft gar nicht). Bis dahin – und 3 Minuten nach der letzten Meldung – liefert
`temperature()` den Wert -1, und die Energie wird nicht angepasst.

## Versionen

- **1.1.0** – unterstützt den Arduino-ESP32-Core 4.x mit seiner neuen
  BLE-Bibliothek (Core 3.x weiterhin, auch mit NimBLE);
  `setDebug()` zeigt zusätzlich die Meldungen des Druckers; klassischer ESP32
  (Bluedroid): größere MTU wird nachgefordert, dadurch volle Paketgröße.
  Getestet mit MX10 auf ESP32, ESP32-S3 und ESP32-C3, jeweils mit Core 3.3
  und 4.0.
- **1.0.0** – erste Version

## Lizenz

Privat und nicht kommerziell frei nutzbar, kommerzielle Nutzung nur mit
Zustimmung – siehe [LIZENZ.txt](LIZENZ.txt), zu den Schriften siehe
[FONTS.txt](FONTS.txt).

© 2026 Dennis Gluth · [www.gluth.mobi](https://www.gluth.mobi)
