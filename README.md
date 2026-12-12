# CroftLinePrinter

Arduino-Bibliothek für den **ESP32**: Ein Bluetooth-Thermo-Minidrucker
(MX10, Cat-Printer mit Protokoll „51 78“ oder DP-Drucker wie DP_L1S) wird
zum **Zeilendrucker** – ideal als Log-, Protokoll- oder Bondrucker.

**→ Anleitung: [docs/readme.md](docs/readme.md) · API-Referenz: [docs/api.md](docs/api.md) · Änderungen: [CHANGELOG.md](CHANGELOG.md)**

> **English:** Arduino library for the **ESP32** that turns a cheap Bluetooth
> thermal mini printer (MX10 and compatible "51 78" models, service `AE30`,
> or DP printers such as the DP_L1S, service `FF00`) into a **line printer**. It inherits from Arduino `Print`
> (`print`, `println`, `printf`), has built-in fonts from 4 to 96 characters
> per line, UTF-8 with German umlauts and €, bold/inverse/underline/double
> height, alignment, word wrap and printer flow control. Tested on ESP32,
> ESP32-S3 and ESP32-C3 with Arduino-ESP32 core 3.3.12 and 4.0.0.
> The code example below works as is; the documentation is in German.

```cpp
#include <CroftLinePrinter.h>
CroftLinePrinter printer;

void setup() {
  printer.begin();
  if (printer.connect()) {                // MX- oder DP-Drucker suchen und verbinden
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
| Drucker | MX-Protokoll „51 78“ (Service `AE30`) oder DP-Protokoll (Service `FF00`), siehe [Kompatible Drucker](#kompatible-drucker) |

## Kompatible Drucker

| Drucker | Handy-App | Protokoll | CroftLinePrinter | CROFT Stickerei (PC) | Getestet |
|---|---|---|---|---|---|
| MX10 | Fun Print | MX („51 78“, Service `AE30`) | ✔ | ✔ | selbst |
| Cat-Printer | iPrint | MX („51 78“, Service `AE30`) | ✔ (erwartet) | ✔ | Rückmeldung eines Nutzers |
| DP_L1S (SwitchOn) | Pocket Printer | DP (Service `FF00`) | ✔ ab 1.3.0 (noch ungetestet) | ✔ ab 1.1 | Rückmeldung eines Nutzers (PC) |

**Passt mein Drucker?** Den besten Hinweis gibt die Handy-App: „Fun Print“,
„iPrint“ und ähnliche Cat-Printer-Apps sprechen sehr wahrscheinlich das
MX-Protokoll. Gerätenamen mit „DP_“ bzw. die App „Pocket Printer“ stehen für
das DP-Protokoll. Die Bibliothek erkennt das Protokoll beim Verbinden selbst
(`printer.family()`).

Rückmeldungen zu weiteren Druckern – funktioniert oder nicht, mit
Gerätename und App – gerne als [Issue](https://github.com/gaga202/CroftLinePrinter/issues)
oder über [www.gluth.mobi](https://www.gluth.mobi).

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

- **DataLogger** – druckt alle 10 s eine Zeile mit Laufzeit und Messwert.
- **Receipt** – Kassenbon mit Posten, Punkten bis zum Betrag und Summe.
- **BarChart** – Balkendiagramm aus eigenen Pixelzeilen (`printRow`).
- **IppPrinter** – der ESP32 wird zum **Netzwerkdrucker** (IPP Everywhere):
  Windows, macOS, Linux, Android und iOS drucken ohne eigenen Treiber
  darauf, aus jedem Programm. ESP32-S3 empfohlen.

Erklärt werden alle Beispiele in der [Anleitung](docs/readme.md#9-beispiele).

## Das Wichtigste in Kürze

- Eine Zeile wird gedruckt, sobald `'\n'` kommt (`println`).
- **Attribute gelten zeilenweise** – vor der Zeile setzen, nicht mittendrin.
- `printer.loop()` (oder `printer.poll()`) in `loop()` aufrufen: Es beendet
  einen Auftrag nach 1,5 s Pause und schiebt das Papier vor. Alternativ
  `flush()`; `end()` beendet und trennt.
- Ohne Verbindung werden Ausgaben verworfen – `isConnected()` prüfen.
- Druck zu blass: `printer.settings().energy` erhöhen (Standard 30000, bis ~40000).
- Große schwarze Flächen (inverse Zeilen, dicke Linien) kommen grau und streifig –
  eine Grenze des Druckkopfs, kein Einstellungsfehler. Schwarze Flächen schmal halten.
- `temperature()` ist meist -1: Der MX10 meldet seine Temperatur nur gelegentlich.

## Versionen

Aktuell **1.3.1** – alle Änderungen stehen in [CHANGELOG.md](CHANGELOG.md).

## Lizenz

Privat und nicht kommerziell frei nutzbar, kommerzielle Nutzung nur mit
Zustimmung – siehe [LICENSE.txt](LICENSE.txt), zu den Schriften siehe
[FONTS.txt](FONTS.txt).

© 2026 Dennis Gluth · [www.gluth.mobi](https://www.gluth.mobi)
