# CroftLinePrinter

Arduino-Bibliothek für den **ESP32**: Ein Bluetooth-Thermo-Minidrucker
(MX10 und baugleiche Geräte mit dem Protokoll „51 78“, Service `AE30`) wird
zum **Zeilendrucker** – ideal als Log-, Protokoll- oder Bondrucker.

**→ Ausführliche Anleitung mit Referenz, Beispielen und Fehlersuche:
[extras/ANLEITUNG.md](extras/ANLEITUNG.md)**

```cpp
#include <CroftLinePrinter.h>
CroftLinePrinter printer;

void setup() {
  printer.begin();
  if (printer.connect("MX")) {            // Drucker suchen und verbinden
    printer.setCharsPerLine(32);
    printer.println("Hallo Welt! Grüße, 12,50 €");
    printer.flush();                      // Auftrag beenden, Papier vorschieben
  }
}
void loop() { printer.loop(); }
```

## Funktionen

- erbt von Arduino `Print`: `print`, `println`, `printf`, Zahlen, `String` …
- **eingebaute Schriften**, 4 bis 96 Zeichen pro Zeile – Schrift und Größe
  werden automatisch gewählt
- UTF-8 mit **Ä Ö Ü ä ö ü ß € ° µ §**, typografische Zeichen („ “ – …) werden ersetzt
- automatischer Zeilenumbruch an Wortgrenzen, Tabulatoren
- **fett, invers, unterstrichen, doppelt hoch**, links/zentriert/rechts
- Trennlinien, Pixellinien, zweispaltige Zeilen (`leftRight`), Vorschub
- eigene Grafik zeilenweise (`printRow`, 384 Pixel)
- Flusskontrolle des Druckers, Energieanpassung bei heißem Druckkopf
- sehr wenig RAM: Text wird Pixelzeile für Pixelzeile gestreamt

## Voraussetzungen

| | |
|---|---|
| Boards | ESP32, ESP32-S3, ESP32-C3 (getestet); andere ESP32 mit BLE ungetestet; **nicht** ESP32-S2 und ESP8266 (kein Bluetooth) |
| Arduino-Core | Arduino-ESP32 3.x oder 4.x (getestet: 3.3.12 und 4.0.0); 2.x ungetestet |
| Drucker | MX10 (getestet); andere Drucker mit Protokoll „51 78“ wahrscheinlich |

## Installation

1. In der Arduino IDE: *Sketch › Bibliothek einbinden › .ZIP-Bibliothek
   hinzufügen* (oder den Ordner `CroftLinePrinter` nach
   `Dokumente\Arduino\libraries\` kopieren).
2. *Datei › Beispiele › CroftLinePrinter › LinePrinterDemo* öffnen und hochladen.
3. Bei „Sketch too big“: *Werkzeuge › Partition Scheme › Huge APP (3MB No OTA)*.
4. Boards mit USB direkt am ESP32 (typisch ESP32-C3): *Werkzeuge › USB CDC On
   Boot › Enabled*, sonst bleibt der serielle Monitor leer.

## Beispiele

- **LinePrinterDemo** – Vorführseite mit allen Größen, Attributen und einem
  Kassenbon; die BOOT-Taste druckt eine Statuszeile.
- **SerialToPrinter** – alles, was im seriellen Monitor eingegeben wird,
  wird gedruckt. Befehle wie `/cpl 48`, `/bold on`, `/center`, `/feed`.

Weitere Beispiele (Messwert-Protokoll, Kassenbon, Balkendiagramm) stehen in
der [Anleitung](extras/ANLEITUNG.md#9-beispiele).

## Das Wichtigste in Kürze

- Eine Zeile wird gedruckt, sobald `'\n'` kommt (`println`).
- **Attribute gelten zeilenweise** – vor der Zeile setzen, nicht mittendrin.
- `printer.loop()` in `loop()` aufrufen: Es beendet einen Auftrag nach
  1,5 s Pause und schiebt das Papier vor. Alternativ `flush()`.
- Ohne Verbindung werden Ausgaben verworfen – `isConnected()` prüfen.
- Druck zu blass: `printer.settings().energy` erhöhen (Standard 30000, bis ~40000).
- `temperature()` ist meist -1: Der MX10 meldet seine Temperatur nur gelegentlich.

## Versionen

- **1.1.0** – unterstützt den Arduino-ESP32-Core 4.x mit seiner neuen
  BLE-Bibliothek (Core 3.x weiterhin, auch mit NimBLE);
  `setDebug()` zeigt zusätzlich die Meldungen des Druckers; klassischer ESP32
  (Bluedroid): größere MTU wird nachgefordert, dadurch volle Paketgröße;
  ausführliche Anleitung. Getestet mit MX10 auf ESP32, ESP32-S3 und
  ESP32-C3, jeweils mit Core 3.3 und 4.0.
- **1.0.0** – erste Version

## Lizenz

Privat und nicht kommerziell frei nutzbar, kommerzielle Nutzung nur mit
Zustimmung – siehe [LIZENZ.txt](LIZENZ.txt), zu den Schriften siehe
[FONTS.txt](FONTS.txt).

© 2026 Dennis Gluth · [www.gluth.mobi](https://www.gluth.mobi)
