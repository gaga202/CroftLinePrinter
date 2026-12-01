# CroftLinePrinter – Anleitung und Referenz

Version 1.1.0 · © 2026 Dennis Gluth · [www.gluth.mobi](https://www.gluth.mobi)

CroftLinePrinter macht aus einem Bluetooth-Thermo-Minidrucker (MX10 und
Geräte mit demselben Protokoll) einen **Zeilendrucker für den ESP32**. Text
wird wie auf `Serial` ausgegeben – mit `print()`, `println()` und `printf()` –
und landet Zeile für Zeile auf dem Papier. Schriften sind eingebaut, Umlaute
und € funktionieren, eine SD-Karte oder ein Bildkonverter ist nicht nötig.

![Simulierter Ausdruck der Demo](vorschau_demo.png)

## Inhalt

1. [Was du brauchst](#1-was-du-brauchst)
2. [Installation](#2-installation)
3. [Erste Schritte](#3-erste-schritte)
4. [So arbeitet die Bibliothek](#4-so-arbeitet-die-bibliothek)
5. [Text gestalten](#5-text-gestalten)
6. [Linien, Spalten, Vorschub und Grafik](#6-linien-spalten-vorschub-und-grafik)
7. [Verbindung](#7-verbindung)
8. [Druckqualität, Status und Temperatur](#8-druckqualität-status-und-temperatur)
9. [Beispiele](#9-beispiele)
10. [Referenz](#10-referenz)
11. [Fehlersuche](#11-fehlersuche)
12. [Grenzen und bekannte Eigenheiten](#12-grenzen-und-bekannte-eigenheiten)
13. [Anhang: Protokoll des Druckers](#13-anhang-protokoll-des-druckers)

---

## 1. Was du brauchst

**Mikrocontroller** – ein ESP32 mit Bluetooth LE:

| Board | Status |
|---|---|
| ESP32 (z. B. WROOM-32, DevKitC) | getestet (Core 3.3 und 4.0) |
| ESP32-S3 | getestet (Core 3.3 und 4.0) |
| ESP32-C3 | getestet (Core 3.3 und 4.0) |
| ESP32-C6, -H2 und andere mit BLE | sollte gehen, ungetestet |
| ESP32-S2, ESP8266 | **geht nicht** – kein Bluetooth |

**Arduino-Umgebung** – Arduino IDE 2 oder arduino-cli mit dem
**Arduino-ESP32-Core 3.x oder 4.x** (Boardverwalter-URL
`https://espressif.github.io/arduino-esp32/package_esp32_index.json`).
Core 2.x sollte funktionieren, ist aber ungetestet.

**Drucker** – ein Thermodrucker mit dem Protokoll „51 78“ und dem
Bluetooth-Dienst `AE30`. Getestet ist der **MX10** (58-mm-Papier, 384 Pixel
Druckbreite). Viele baugleiche „Cat Printer“ nutzen dasselbe Protokoll; sie
sind wahrscheinlich kompatibel, aber nicht getestet. Drucker mit dem anderen
Protokoll „22 21“ (V5X) werden nicht unterstützt.

## 2. Installation

**Arduino IDE:** *Sketch › Bibliothek einbinden › .ZIP-Bibliothek
hinzufügen…* und `CroftLinePrinter-1.1.0.zip` auswählen. Alternativ den
Ordner `CroftLinePrinter` nach `Dokumente\Arduino\libraries\` kopieren und die
IDE neu starten.

**arduino-cli:**

```
arduino-cli lib install --zip-path CroftLinePrinter-1.1.0.zip
```

(Dafür muss in der arduino-cli-Konfiguration
`library.enable_unsafe_install: true` gesetzt sein.)

**Board-Einstellungen in der IDE** (*Werkzeuge*):

| Einstellung | Wert | Warum |
|---|---|---|
| Board | dein ESP32-Modell | |
| Partition Scheme | *Huge APP (3MB No OTA)*, falls „Sketch too big“ | die BLE-Bibliothek belegt 0,6–1,1 MB |
| USB CDC On Boot | *Enabled* bei Boards mit USB direkt am Chip (typisch ESP32-C3, viele S3) | sonst bleibt der serielle Monitor leer |

Ob ein Board „USB direkt am Chip“ hat, siehst du im Geräte-Manager: Steht
dort „USB JTAG/serial debug unit“ oder „USB-Serial/JTAG“ (Hersteller-ID 303A),
dann ja. Steht dort „CP210x“ oder „CH340“, sitzt ein eigener USB-Seriell-Chip
auf dem Board, und die Einstellung ist egal.

## 3. Erste Schritte

1. Drucker einschalten und Papier einlegen – die beschichtete Seite muss zum
   Druckkopf zeigen. Welche das ist, zeigt ein Kratzer mit dem Fingernagel:
   Die beschichtete Seite wird dabei dunkel.
2. Sicherstellen, dass **kein Handy** mit dem Drucker verbunden ist. Der
   Drucker nimmt immer nur eine Verbindung an.
3. *Datei › Beispiele › CroftLinePrinter › LinePrinterDemo* öffnen, hochladen,
   seriellen Monitor mit 115200 Baud öffnen.

Im seriellen Monitor erscheint:

```
Drucker einschalten ...
[Drucker] Suche Drucker 'MX' ...
[Drucker] verbinde mit MX10 (09:12:19:38:30:4f) ...
[Drucker] verbunden, MTU 247, Paket 180 Byte
Verbunden mit MX10, Schrift bei 48 Zeichen: 8x16
```

Danach druckt der Drucker die Vorführseite. Die BOOT-Taste des ESP32 druckt
eine Statuszeile.

Das kleinste sinnvolle Programm:

```cpp
#include <CroftLinePrinter.h>

CroftLinePrinter printer;

void setup() {
  printer.begin();
  if (printer.connect("MX")) {            // Drucker suchen und verbinden
    printer.println("Hallo Welt!");
    printer.println("Grüße, 12,50 € bei 21 °C");
    printer.flush();                      // Auftrag beenden, Papier vorschieben
  }
}

void loop() {
  printer.loop();
}
```

## 4. So arbeitet die Bibliothek

Wer diese vier Punkte kennt, versteht fast alles Weitere.

**Zeilen.** Text wird gesammelt, bis ein Zeilenende `'\n'` kommt (also bei
`println()`). Dann wird die Zeile in Pixel umgewandelt und sofort gedruckt.
Zu lange Zeilen werden automatisch an Wortgrenzen umgebrochen.

**Aufträge.** Der Drucker arbeitet in Aufträgen: Am Anfang stehen Einstellungen
(Energie, Qualität …), dann die Pixelzeilen, am Ende ein Papiervorschub. Die
Bibliothek beginnt einen Auftrag automatisch mit der ersten Ausgabe. Beendet
wird er

- ausdrücklich mit `flush()` oder `endJob(n)`, oder
- automatisch durch `loop()`, wenn 1,5 Sekunden lang nichts gedruckt wurde
  (einstellbar mit `setAutoFlush()`).

Beim Beenden wird auch eine angefangene Zeile ohne `'\n'` noch gedruckt.

**Attribute gelten zeilenweise.** Fett, invers, Ausrichtung, Schriftgröße
usw. gelten immer für eine ganze Zeile. Ändert man ein Attribut mitten in
einer Zeile, wird der bisherige Teil vorher als eigene Zeile gedruckt:

```cpp
printer.print("Preis: ");
printer.setBold(true);          // druckt "Preis: " als eigene Zeile!
printer.println("12,50 €");
```

Richtig ist, das Attribut **vor** der Zeile zu setzen.

**Kein Puffer bei getrennter Verbindung.** Ist der Drucker nicht verbunden,
werden Zeilen verworfen. Prüfe vor wichtigen Ausgaben `isConnected()` (siehe
[Abschnitt 7](#7-verbindung)).

Die Bibliothek braucht sehr wenig RAM (rund 2 KB): Jede Zeile wird
Pixelzeile für Pixelzeile erzeugt und sofort gesendet. Der größte Brocken
ist die BLE-Bibliothek des ESP32 selbst.

## 5. Text gestalten

### Zeichen pro Zeile und Schriftgröße

Mit `setCharsPerLine(n)` legst du fest, wie viele Zeichen in eine Zeile
passen (4 bis 96). Die Bibliothek wählt dazu automatisch die passende
eingebaute Schrift und Vergrößerung:

| Zeichen pro Zeile | Schrift | Vergrößerung | Zeichenhöhe |
|---|---|---|---|
| 65–96 (z. B. 80, 96) | 3x5 | doppelt hoch | 10 px ≈ 1,3 mm |
| 49–64 (z. B. 64) | 6x11 | 1× | 11 px ≈ 1,4 mm |
| 33–48 (z. B. 42, **48** = Standard) | 8x16 | 1× | 16 px = 2 mm |
| 25–32 (z. B. 32) | 6x11 | 2× | 22 px ≈ 2,8 mm |
| 22–24 | 8x16 | 2× | 32 px = 4 mm |
| 17–21 | 6x11 | 3× | 33 px ≈ 4,1 mm |
| 16 | 8x16 | 3× | 48 px = 6 mm |
| 4–15 | 6x11 oder 8x16 | 3× bis 12× | bis 24 mm |

Gut lesbar und typisch: **48** (Protokolle), **42** (Kassenbons), **32**
(größerer Text), **16** (Überschriften). 64 bis 96 Zeichen sind sehr klein,
aber für lange Logzeilen praktisch.

Die Druckbreite beträgt 384 Pixel = 48 mm (8 Pixel pro mm). Bleibt bei
einer Zeichenzahl ein Rest, wird die Zeile mittig auf das Papier gesetzt.

```cpp
printer.setCharsPerLine(16);
printer.println("GROSS");
printer.setCharsPerLine(48);
printer.println("normal");
```

`setCharsPerLine()` gibt `false` zurück, wenn der Wert außerhalb 4…96 liegt;
die alte Einstellung bleibt dann erhalten.

### Zeichensatz

- ASCII (Leerzeichen bis `~`)
- **Ä Ö Ü ä ö ü ß € ° µ §** (auch ẞ, und € als Windows-1252-Byte 0x80)
- Typografische Zeichen werden ersetzt: „ “ » « → `"`, ‘ ’ ‚ ´ → `'`,
  – — − → `-`, … → `.`, × → `x`, • · → `*`, geschütztes Leerzeichen → Leerzeichen
- alle anderen Zeichen werden als `?` gedruckt
- Text wird als UTF-8 gelesen (Standard der Arduino IDE). Ungültige
  UTF-8-Bytes werden als Latin-1 gedeutet – Text aus alten Quellen mit
  Umlauten im Latin-1-Format funktioniert also auch.

Steuerzeichen außer `'\n'` und `'\t'` werden ignoriert, `'\r'` ebenfalls.

### Attribute

```cpp
printer.setBold(true);           printer.println("fett");          printer.setBold(false);
printer.setUnderline(true);      printer.println("unterstrichen"); printer.setUnderline(false);
printer.setInverse(true);        printer.println(" invers ");      printer.setInverse(false);
printer.setDoubleHeight(true);   printer.println("doppelt hoch");  printer.setDoubleHeight(false);
printer.resetStyle();            // alles zurück: links, normal, nicht fett …
```

| Funktion | Wirkung |
|---|---|
| `setBold(bool)` | fett (jedes Pixel wird um eines nach rechts verbreitert) |
| `setUnderline(bool)` | Linie unter dem Text |
| `setInverse(bool)` | weiß auf schwarz |
| `setDoubleHeight(bool)` | doppelt hoch (gleiche Breite) |
| `setHeightScale(1…4)` | 1- bis 4-fache Höhe |
| `setAlign(CroftAlign::Left / Center / Right)` | Ausrichtung |
| `setLineSpacing(px)` | zusätzlicher Abstand unter jeder Zeile (Standard 2 px, wächst bei großen Schriften mit) |
| `setTabSize(n)` | Tabulatorweite in Zeichen (Standard 8) |
| `setWordWrap(bool)` | Umbruch an Wortgrenzen (Standard) oder hart nach n Zeichen |
| `resetStyle()` | fett, invers, unterstrichen, Höhe und Ausrichtung zurücksetzen |

Unterstreichen und Invertieren betreffen nur die Breite des Textes, nicht
die ganze Papierbreite. Für einen Balken mit etwas Rand: Leerzeichen
davor und dahinter setzen (`" invers "`).

Bei mehrzeiligem (umgebrochenem) Text wird jede Zeile für sich ausgerichtet.
Beim Umbruch an Wortgrenzen fallen Leerzeichen am Zeilenanfang weg.

`resetStyle()` setzt Zeichenzahl, Zeilenabstand, Tabulator und Umbruch
**nicht** zurück.

### Zahlen und Formatierung

Weil `CroftLinePrinter` von Arduino-`Print` erbt, funktioniert alles, was
du von `Serial` kennst:

```cpp
printer.println(42);
printer.println(3.14159, 2);              // "3.14"
printer.println(255, HEX);                // "FF"
printer.printf("%-10s %6.2f €\n", "Kaffee", 2.5);
String s = "Hallo"; printer.println(s);
```

## 6. Linien, Spalten, Vorschub und Grafik

```cpp
printer.separator('-');                       // ------------------------
printer.separator('=');                       // ========================
printer.rule(2);                              // durchgezogene Linie, 2 Pixel dick
printer.leftRight("Summe", "12,50 €", '.');   // Summe ............ 12,50 €
printer.feed(40);                             // 40 Pixelzeilen = 5 mm Vorschub
```

- `separator(c)` druckt das Zeichen `c` über die volle Zeichenzahl.
- `rule(dicke)` zeichnet eine Pixellinie über die Textbreite, mit je einer
  leeren Pixelzeile darüber und darunter.
- `leftRight(links, rechts, füllzeichen)` setzt einen Text links und einen
  rechts in dieselbe Zeile und füllt dazwischen auf. Passen beide nicht in
  eine Zeile, kommt der linke Text in eine Zeile und der rechte
  rechtsbündig in die nächste.
- `feed(n)` schiebt das Papier um n Pixelzeilen vor (8 Zeilen ≈ 1 mm).
- Eine leere Zeile druckst du mit `println()`.

### Eigene Grafik

`printRow(zeile)` druckt eine Pixelzeile aus 48 Byte (384 Pixel).
**Bit 0 des ersten Bytes ist das Pixel ganz links** (LSB zuerst), ein
gesetztes Bit ist schwarz.

```cpp
// Balken mit "prozent" % der Papierbreite, 12 Pixel hoch
void balken(uint8_t prozent) {
  uint8_t zeile[CROFT_ROW_BYTES];
  memset(zeile, 0, sizeof zeile);
  int breite = prozent * CROFT_PRINT_WIDTH / 100;
  for (int x = 0; x < breite; x++) zeile[x >> 3] |= (uint8_t)(1u << (x & 7));
  for (int i = 0; i < 12; i++) printer.printRow(zeile);
  printer.feed(4);
}
```

Bilder im **XBM-Format** (z. B. aus GIMP exportiert) haben dieselbe Bitfolge
(LSB = links) und können zeilenweise direkt übergeben werden, wenn das Bild
384 Pixel breit ist. Bitmaps für Adafruit-GFX-Displays sind dagegen MSB-first;
dort muss jedes Byte gespiegelt werden.

## 7. Verbindung

### Suchen und verbinden

```cpp
printer.begin("Mein-ESP32");        // einmal in setup(); Name des ESP32 in Bluetooth
printer.connect("MX", 10000);       // bis zu 10 s suchen
```

`connect(filter, timeoutMs)` sucht nach einem Drucker, dessen Name mit
`filter` beginnt (Groß-/Kleinschreibung egal), und verbindet sich mit dem
ersten Treffer. Mit `""` als Filter wird jeder Drucker genommen, der den
Dienst `AE30` anbietet oder dessen Name mit „MX“ beginnt. Die Funktion
**blockiert**, bis ein Drucker verbunden ist oder die Zeit abläuft, und gibt
`true` oder `false` zurück. `connect()` ruft `begin()` bei Bedarf selbst auf;
ein eigener Aufruf von `begin()` lohnt sich, um dem ESP32 einen Namen zu geben.

Bei mehreren Druckern in Reichweite nimmst du einen genaueren Namen oder
verbindest direkt mit der MAC-Adresse (sie steht nach dem ersten Verbinden
im Debug-Log, siehe `setDebug()`):

```cpp
printer.connectAddress("09:12:19:38:30:4f");
```

`printerName()` und `printerAddress()` liefern Name und Adresse des
verbundenen Druckers.

### Verbindung verloren

Wird der Drucker ausgeschaltet oder entfernt er sich zu weit, merkt der ESP32
das nach einigen Sekunden; `isConnected()` liefert dann `false`. In dieser
kurzen Zeit gesendete Daten gehen verloren (im Test: eine Zeile). Danach
werden alle Ausgaben verworfen, bis wieder eine Verbindung besteht.

Bewährtes Muster für `loop()`:

```cpp
void loop() {
  printer.loop();
  if (!printer.isConnected()) {
    printer.connect("MX", 10000);   // blockiert bis zu 10 s je Versuch
    return;                          // erst weitermachen, wenn verbunden
  }
  // ... hier drucken
}
```

Beachte: Während `connect()` sucht, läuft der Rest von `loop()` nicht.
Daten, die in dieser Zeit anfallen (Sensorwerte, serielle Eingaben), musst du
bei Bedarf selbst zwischenspeichern.

### Nur ein Drucker, nur ein Objekt

Es darf nur **ein** `CroftLinePrinter`-Objekt im Programm geben, und es
verbindet sich mit einem Drucker gleichzeitig. Der Drucker selbst nimmt ebenfalls nur
eine Verbindung an – solange der ESP32 verbunden ist, findet ihn die
Handy-App nicht, und umgekehrt.

## 8. Druckqualität, Status und Temperatur

### Druckparameter

Über `settings()` erreichst du die Parameter, die zu Beginn jedes Auftrags
an den Drucker gehen. Voreingestellt sind die bewährten Werte für den MX10:

| Feld | Standard | Bedeutung |
|---|---|---|
| `quality` | 5 | Druckqualität 1…5 (4–5 am besten) |
| `energy` | 30000 | Heizenergie; höher = dunkler, aber wärmer (bis etwa 40000); 0 = nicht senden |
| `density` | 200 | Dichte; 0 = nicht senden |
| `speed` | 10 | Geschwindigkeit |
| `endFeed` | 48 | Vorschub am Auftragsende in Pixelzeilen (48 = 6 mm) |

```cpp
printer.settings().energy  = 36000;   // etwas dunkler
printer.settings().endFeed = 80;      // 10 mm Vorschub, damit der Text über die Abrisskante kommt
```

Änderungen wirken **ab dem nächsten Auftrag**. Willst du sie sofort, beende
den laufenden Auftrag vorher mit `flush()`.

Zu blass → `energy` erhöhen. Zu dunkel, verschmiert oder der Drucker wird
heiß → senken. Bei langen Ausdrucken den Drucker zwischendurch abkühlen
lassen.

### Temperatur

`temperature()` liefert die zuletzt vom Drucker gemeldete Kopftemperatur in
°C oder **-1**, wenn keine bekannt ist. Der MX10 meldet seine Temperatur nur
**gelegentlich und von sich aus** – mal nach dem Verbinden, mal nach einem
Druck, oft gar nicht. Abfragen lässt sie sich nicht. Meldungen, die älter als
3 Minuten sind, gelten als unbekannt.

Ist eine Temperatur bekannt, senkt die Bibliothek die Energie beim nächsten
Auftrag automatisch (abschaltbar mit `setAutoTemperature(false)`):

| Kopftemperatur | Energie |
|---|---|
| unter 50 °C | 100 % |
| 50–54 °C | 90 % |
| 55–59 °C | 80 % |
| 60–64 °C | 70 % |
| 65–69 °C | 60 % |
| ab 70 °C | 50 % (mindestens 10000) |

### Status

`state()` liefert den zuletzt gemeldeten Druckerstatus:

| Wert | Bedeutung |
|---|---|
| `CroftPrinterState::Unknown` | noch nichts gemeldet / unbekannter Code |
| `CroftPrinterState::Ok` | bereit |
| `CroftPrinterState::Busy` | druckt gerade |
| `CroftPrinterState::NoPaper` | kein Papier oder Klappe offen |
| `CroftPrinterState::Overheat` | Druckkopf überhitzt |
| `CroftPrinterState::LowBattery` | Akku schwach |

Der Status wird bei jedem Auftrag automatisch abgefragt. Mit
`requestState()` fragst du ihn zusätzlich an; die Antwort kommt nach einigen
Millisekunden:

```cpp
printer.requestState();
delay(300);
if (printer.state() == CroftPrinterState::NoPaper) Serial.println("Papier fehlt!");
```

### Debug-Ausgabe

```cpp
printer.setDebug(Serial);
```

schreibt Meldungen der Bibliothek mit dem Präfix `[Drucker]` auf die
serielle Schnittstelle: Suche, Verbindung, MTU, Energieanpassung – und jede
Meldung des Druckers als Hex, z. B.
`[Drucker] Meldung: 51 78 A3 01 03 00 00 01 88 A4 FF`. Die Meldungen des
Druckers werden in `loop()` und am Ende jedes Auftrags ausgegeben.

## 9. Beispiele

Mitgeliefert (*Datei › Beispiele › CroftLinePrinter*):

- **LinePrinterDemo** – Vorführseite mit allen Größen, Attributen und einem
  Kassenbon; die BOOT-Taste druckt eine Statuszeile (Laufzeit, Temperatur).
- **SerialToPrinter** – jede im seriellen Monitor eingegebene Zeile wird
  gedruckt. Zeilenende im Monitor auf „Neue Zeile“ stellen. Befehle:

  | Befehl | Wirkung |
  |---|---|
  | `/cpl 48` | Zeichen pro Zeile |
  | `/bold on`, `/inv on`, `/ul on`, `/big on` (bzw. `off`) | fett, invers, unterstrichen, doppelt hoch |
  | `/left`, `/center`, `/right` | Ausrichtung |
  | `/line` | Trennlinie |
  | `/feed 64` | Auftrag beenden mit 64 Pixelzeilen Vorschub |
  | `/energy 36000` | Heizenergie setzen |
  | `/status` | Temperatur und Status anzeigen |
  | `/help` | Befehlsübersicht |

### Messwerte protokollieren

Druckt alle 10 Sekunden eine Zeile mit Laufzeit und Spannung an GPIO 4.
Nach 5 Sekunden Pause schiebt der Drucker das Papier vor.

```cpp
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
```

### Kassenbon

```cpp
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
```

Akzentbuchstaben wie „É“ sind nicht im Zeichensatz und würden als `?`
gedruckt – deshalb „CAFE“.

### Balkendiagramm

```cpp
#include <CroftLinePrinter.h>

CroftLinePrinter printer;

void balken(const char* name, uint8_t prozent) {
  printer.printf("%s  %u %%\n", name, prozent);
  uint8_t zeile[CROFT_ROW_BYTES];
  memset(zeile, 0, sizeof zeile);
  int breite = prozent * CROFT_PRINT_WIDTH / 100;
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
```

## 10. Referenz

`#include <CroftLinePrinter.h>`

### Verbindung

| Funktion | Beschreibung |
|---|---|
| `void begin(const char* name = "CROFT-LinePrinter")` | Bluetooth starten. Einmal in `setup()`; weitere Aufrufe werden ignoriert. |
| `bool connect(const char* filter = "MX", uint32_t timeoutMs = 10000)` | Drucker suchen und verbinden (blockiert). `true` bei Erfolg oder wenn schon verbunden. |
| `bool connectAddress(const char* mac)` | Direkt mit `"aa:bb:cc:dd:ee:ff"` verbinden, ohne Suche. |
| `void disconnect()` | Verbindung trennen. |
| `bool isConnected() const` | Besteht eine Verbindung? |
| `String printerName() const` | Name des verbundenen Druckers (leer bei `connectAddress`). |
| `String printerAddress() const` | MAC-Adresse des verbundenen Druckers. |

### Text und Layout

| Funktion | Beschreibung |
|---|---|
| `print(…)`, `println(…)`, `printf(…)`, `write(…)` | Ausgabe wie bei `Serial` (von `Print` geerbt). `'\n'` druckt die Zeile. |
| `bool setCharsPerLine(uint8_t n)` | 4…96 Zeichen pro Zeile; wählt Schrift und Größe. `false` bei ungültigem Wert. |
| `uint8_t charsPerLine() const` | aktuelle Zeichenzahl (Standard 48) |
| `void setBold(bool)` | fett |
| `void setUnderline(bool)` | unterstrichen |
| `void setInverse(bool)` | weiß auf schwarz |
| `void setDoubleHeight(bool)` | doppelt hoch |
| `void setHeightScale(uint8_t f)` | 1…4-fache Höhe |
| `void setAlign(CroftAlign a)` | `CroftAlign::Left`, `Center`, `Right` |
| `void setLineSpacing(uint8_t px)` | Zusatzabstand unter Zeilen (Standard 2) |
| `void setTabSize(uint8_t n)` | Tabulatorweite (Standard 8) |
| `void setWordWrap(bool)` | Umbruch an Wortgrenzen (Standard `true`) |
| `void resetStyle()` | fett, invers, unterstrichen, Höhe, Ausrichtung zurücksetzen |

Alle Funktionen, die das Aussehen ändern, drucken eine angefangene Zeile vorher aus.

### Linien, Grafik, Aufträge

| Funktion | Beschreibung |
|---|---|
| `void separator(char c = '-')` | Zeile aus dem Zeichen `c` |
| `void rule(uint8_t dicke = 2)` | Pixellinie über die Textbreite |
| `void leftRight(const char* l, const char* r, char fill = ' ')` | links- und rechtsbündiger Text in einer Zeile |
| `void feed(uint16_t n)` | n Pixelzeilen vorschieben |
| `void printRow(const uint8_t zeile[48])` | eine Pixelzeile drucken (LSB = links, 1 = schwarz) |
| `void flush()` | angefangene Zeile drucken, Auftrag beenden, `endFeed` vorschieben |
| `void endJob(uint16_t n)` | wie `flush()`, aber mit n Pixelzeilen Vorschub |
| `void loop()` | in `loop()` aufrufen: beendet Aufträge nach der Auto-Flush-Pause, gibt Debug-Meldungen aus |
| `void setAutoFlush(uint32_t ms)` | Pause bis zum automatischen Auftragsende (Standard 1500) |

### Einstellungen und Status

| Funktion | Beschreibung |
|---|---|
| `CroftPrintSettings& settings()` | Druckparameter `quality`, `energy`, `density`, `speed`, `endFeed` (wirken ab dem nächsten Auftrag) |
| `void setAutoTemperature(bool)` | Energie an die Kopftemperatur anpassen (Standard `true`) |
| `int temperature() const` | letzte gemeldete Kopftemperatur in °C, -1 = unbekannt |
| `CroftPrinterState state() const` | letzter gemeldeter Status |
| `void requestState()` | Status anfragen (Antwort asynchron) |
| `void setDebug(Stream& s)` | Debug-Ausgabe, z. B. `setDebug(Serial)` |
| `const CroftTextRenderer& renderer() const` | Infos zur gewählten Schrift, z. B. `renderer().font()->name`, `scaleX()`, `scaleY()`, `cellWidth()`, `lineHeight()` |

### Für Fortgeschrittene

| Funktion | Beschreibung |
|---|---|
| `void setPacketSize(uint16_t n)` | Größe der Bluetooth-Pakete (20…244 Byte). Wird **beim Verbinden** automatisch aus der MTU bestimmt (meist 180) – nur nach `connect()` ändern. |
| `void setPacketInterval(uint16_t ms)` | Pause nach jedem Paket (Standard 20 ms). Größer, falls der Drucker Zeilen verschluckt. |

### Konstanten

| Name | Wert | Bedeutung |
|---|---|---|
| `CROFT_PRINT_WIDTH` | 384 | Druckbreite in Pixeln |
| `CROFT_ROW_BYTES` | 48 | Bytes pro Pixelzeile |
| `CROFT_MAX_LINE` | 512 | max. Zeichen einer logischen Zeile (längere werden geteilt) |

### Text in eigene Pixelzeilen umwandeln

Der Textteil steckt in der eigenständigen Klasse `CroftTextRenderer` – ohne
Bluetooth. Damit lässt sich derselbe Text z. B. auf einem Display ausgeben
oder vorab ansehen:

```cpp
#include <CroftTextRenderer.h>

CroftTextRenderer r;

void zeileFertig(const uint8_t* zeile, void* ctx) {
  // 48 Byte, LSB = links: hier auf ein Display zeichnen o. Ä.
}

void setup() {
  r.setCharsPerLine(32);
  r.setAlign(CroftAlign::Center);
  const char* text = "Hallo Welt";
  r.renderLine(text, strlen(text), zeileFertig, nullptr);   // liefert die Anzahl Pixelzeilen
}

void loop() {}
```

## 11. Fehlersuche

| Problem | Ursache und Lösung |
|---|---|
| **„kein Drucker gefunden“** | Drucker eingeschaltet? Mit dem Handy verbunden (App schließen, Bluetooth am Handy aus)? Name passt zum Filter (`connect("")` probieren)? Board mit externer Antenne (z. B. WROOM-32**U**) – Antenne angeschlossen? |
| **Serieller Monitor bleibt leer** | Baudrate 115200? Bei ESP32-C3 und Boards mit USB direkt am Chip: *USB CDC On Boot › Enabled*. |
| **„Sketch too big“** | *Partition Scheme › Huge APP (3MB No OTA)* |
| **Upload scheitert: „Wrong boot mode“** | Board springt nicht von selbst in den Download-Modus: BOOT gedrückt halten, kurz EN/RST drücken, BOOT loslassen, dann hochladen, danach EN drücken. |
| **Upload scheitert: „no sync reply / TX path seems to be down“** | Hardwareproblem: Die Leitung vom USB-Chip zum ESP32 (RX0, GPIO 3) funktioniert nicht. Bei Steckbrett-Aufbauten Verdrahtung prüfen, bei Dev-Boards anderes Board nehmen. |
| **Druck zu blass** | `settings().energy` erhöhen (bis ~40000); Papier richtig herum? Beschichtete Seite muss zum Druckkopf zeigen. |
| **Druck läuft sehr langsam** | Im Debug-Log nachsehen: Steht dort „MTU 23, Paket 20 Byte“, werden kleine Pakete verwendet. Ab Version 1.1.0 wird die größere MTU beim klassischen ESP32 nachgefordert. |
| **Zeilen fehlen oder Streifen im Bild** | `setPacketInterval(30)` oder höher (nach `connect()`). |
| **Umlaute falsch** | Quelltext als UTF-8 speichern (Standard der Arduino IDE). Zeichen außerhalb des Zeichensatzes werden als `?` gedruckt. |
| **Ein Teil einer Zeile steht allein in einer Zeile** | Attribut mitten in der Zeile geändert – Attribute vor der Zeile setzen ([Abschnitt 4](#4-so-arbeitet-die-bibliothek)). |
| **Text wird erst nach einer Pause gedruckt** | Zeile ohne `println()` ausgegeben – sie wird erst beim Auftragsende gedruckt. `println()` verwenden. |
| **Papier wird nicht vorgeschoben** | `printer.loop()` in `loop()` aufrufen oder `flush()` am Ende. |
| **`temperature()` ist -1** | normal – der MX10 meldet seine Temperatur nur gelegentlich ([Abschnitt 8](#temperatur)). |
| **Neuverbindung dauert lange** | `connect()` sucht bis zum Timeout; nach dem Einschalten braucht der Drucker einige Sekunden, bis er gefunden wird. |

## 12. Grenzen und bekannte Eigenheiten

- **Nur ein Drucker und ein `CroftLinePrinter`-Objekt** pro Programm.
- **Keine Zwischenspeicherung** bei getrennter Verbindung; Zeilen, die im
  kurzen Fenster zwischen Ausschalten und Erkennen gesendet werden, gehen
  verloren.
- **`connect()` blockiert** während der Suche (Standard bis 10 s).
- **Nicht threadsicher:** Alle Aufrufe aus demselben Task (normalerweise
  `setup()`/`loop()`).
- **Attribute gelten zeilenweise**, nicht für einzelne Wörter.
- **Zeichensatz begrenzt** auf ASCII und deutsche Sonderzeichen; keine
  Akzente (é, à …), kein Kyrillisch usw.
- **Temperatur** nur, wenn der Drucker sie meldet.
- Geräte mit Namen „MXW…“ erhalten die Druckdaten wie in der Hersteller-App
  über die Characteristic `AE03`; getestet ist nur der MX10.

## 13. Anhang: Protokoll des Druckers

Für Neugierige und zur Fehlersuche – im normalen Gebrauch nicht nötig.

**Bluetooth:** Dienst `AE30`; Characteristic `AE01` für Befehle und
Druckdaten (Schreiben ohne Antwort), `AE02` für Meldungen des Druckers
(Notify), `AE03` für Druckdaten bei Modellen „MXW…“.

**Rahmen:** `51 78 CMD 00 LEN_lo LEN_hi DATEN… CRC8 FF` – CRC-8 mit Polynom
0x07, Startwert 0, nur über die Daten.

| Befehl | Bedeutung |
|---|---|
| `A2` | Pixelzeile, 48 Byte, LSB = linkes Pixel |
| `A1` | Papiervorschub, 16 Bit (Pixelzeilen) |
| `A3` | Status abfragen |
| `A4` | Qualität `0x31`…`0x35` |
| `A6` | „Lattice“ Start/Ende eines Auftrags |
| `AF` | Energie, 16 Bit |
| `BD` | Geschwindigkeit |
| `BE` | Modus (0 = Bild) |
| `F2` | Dichte |

**Ablauf eines Auftrags:** `F2 A3 A4 A6(Start) AF BE BD` → `A2`-Zeilen →
`BD A1 A6(Ende) A3 A3`.

**Meldungen des Druckers:**

- `A3` – Status, z. B. `51 78 A3 01 03 00 S0 S1 S2 CRC FF`; S0: `00` bereit,
  `80` beschäftigt, `01`/`09` kein Papier, `04` überhitzt, `08` Akku schwach.
- `D3` – Kopftemperatur in °C im 7. Byte (`FE`/`FF` = Messfehler).
- `AE` – Flusskontrolle: `51 78 AE 01 01 00 10 70 FF` = Pause (Puffer voll),
  `51 78 AE 01 01 00 00 00 FF` = weiter. Die Bibliothek hält bei „Pause“ an,
  bis „weiter“ kommt (höchstens 15 s).

Paketgröße: MTU − 3, höchstens 180 Byte; 20 ms Pause zwischen den Paketen.
