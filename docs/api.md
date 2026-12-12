# CroftLinePrinter – API-Referenz

Version 1.3.1 · Einführung und Konzepte: [readme.md](readme.md)

```arduino
#include <CroftLinePrinter.h>
```

- [Klasse CroftLinePrinter](#klasse-croftlineprinter) – Verbindung, Text, Grafik, Aufträge, Status
- [Struktur CroftPrintSettings](#struktur-croftprintsettings) – Druckparameter
- [Aufzählung CroftAlign](#aufzählung-croftalign) – Ausrichtung
- [Aufzählung CroftPrinterState](#aufzählung-croftprinterstate) – Druckerstatus
- [Aufzählung CroftPrinterFamily](#aufzählung-croftprinterfamily) – MX- oder DP-Protokoll
- [Klasse CroftTextRenderer](#klasse-crofttextrenderer) – Text in Pixelzeilen umwandeln (ohne Bluetooth)
- [Konstanten](#konstanten)

In den Beispielen heißt das Objekt `printer`:

```arduino
CroftLinePrinter printer;
```

Es darf im ganzen Programm nur **ein** `CroftLinePrinter`-Objekt geben.

---

## Klasse CroftLinePrinter

Steuert einen BLE-Thermodrucker als Zeilendrucker. Erbt von Arduino `Print`.

### Verbindung

### `printer.begin()`

Startet Bluetooth auf dem ESP32. Einmal in `setup()` aufrufen; weitere Aufrufe
werden ignoriert. `connect()` ruft `begin()` bei Bedarf selbst auf.

#### Syntax

```
printer.begin()
printer.begin(name)
```

#### Parameter

- **name:** Bluetooth-Name des ESP32 (`const char*`), Standard `"CROFT-LinePrinter"`

#### Rückgabe

Nichts

#### Beispiel

```arduino
#include <CroftLinePrinter.h>
CroftLinePrinter printer;

void setup() {
  printer.begin("Kasse-1");
  printer.connect("MX");
}

void loop() { printer.loop(); }
```

### `printer.end()`

Schließt einen laufenden Auftrag ab (wie `flush()`) und trennt die Verbindung
zum Drucker. Der Bluetooth-Stack des ESP32 bleibt aktiv; `connect()` ist danach
ohne erneutes `begin()` möglich.

#### Syntax

```
printer.end()
```

#### Parameter

Keine

#### Rückgabe

Nichts

#### Beispiel

```arduino
printer.println("Letzte Zeile");
printer.end();          // druckt, schiebt vor, trennt
```

### `printer.connect()`

Sucht einen Drucker und verbindet sich mit dem ersten passenden. Blockiert,
bis ein Drucker verbunden ist oder die Zeit abläuft.

#### Syntax

```
printer.connect()
printer.connect(filter)
printer.connect(filter, timeoutMs)
```

#### Parameter

- **filter:** Anfang des Gerätenamens (`const char*`, Groß-/Kleinschreibung egal), Standard `""`: jeder Drucker, der den Dienst `AE30` anbietet oder dessen Name mit „MX“ oder „DP_“ beginnt. Das Protokoll (MX oder DP) wird nach dem Verbinden automatisch erkannt, siehe `family()`.
- **timeoutMs:** maximale Suchzeit in Millisekunden (`uint32_t`), Standard 10000

#### Rückgabe

- `true`: verbunden (oder war schon verbunden)
- `false`: kein Drucker gefunden oder Verbindung fehlgeschlagen

#### Beispiel

```arduino
while (!printer.connect("MX10", 10000)) {
  Serial.println("Drucker nicht gefunden – neuer Versuch");
}
```

### `printer.connectAddress()`

Verbindet sich direkt mit einer bekannten MAC-Adresse, ohne Suche. Versucht
erst eine öffentliche, dann eine zufällige Adresse.

#### Syntax

```
printer.connectAddress(mac)
```

#### Parameter

- **mac:** Adresse als Text `"aa:bb:cc:dd:ee:ff"` (`const char*`)

#### Rückgabe

- `true`: verbunden
- `false`: Verbindung fehlgeschlagen

#### Beispiel

```arduino
printer.connectAddress("09:12:19:38:30:4f");
```

### `printer.disconnect()`

Trennt die Verbindung sofort. Ein laufender Auftrag wird **nicht**
abgeschlossen – dafür `end()` verwenden.

#### Syntax

```
printer.disconnect()
```

#### Parameter

Keine

#### Rückgabe

Nichts

### `printer.isConnected()`

Prüft, ob eine Verbindung zum Drucker besteht. Ohne Verbindung werden alle
Ausgaben verworfen.

#### Syntax

```
printer.isConnected()
```

#### Parameter

Keine

#### Rückgabe

- `true`: verbunden
- `false`: nicht verbunden

#### Beispiel

```arduino
void loop() {
  printer.loop();
  if (!printer.isConnected()) {
    printer.connect("MX", 10000);
    return;
  }
  // drucken …
}
```

### `printer.printerName()`

Liefert den Bluetooth-Namen des verbundenen Druckers.

#### Syntax

```
printer.printerName()
```

#### Parameter

Keine

#### Rückgabe

Name als `String`; leer nach `connectAddress()`

### `printer.printerAddress()`

Liefert die MAC-Adresse des verbundenen Druckers.

#### Syntax

```
printer.printerAddress()
```

#### Parameter

Keine

#### Rückgabe

Adresse als `String`, z. B. `"09:12:19:38:30:4f"`

#### Beispiel

```arduino
Serial.printf("Verbunden mit %s (%s)\n",
              printer.printerName().c_str(), printer.printerAddress().c_str());
```

### `printer.family()`

Liefert das Protokoll des verbundenen Druckers.

#### Syntax

```
printer.family()
```

#### Parameter

Keine

#### Rückgabe

`CroftPrinterFamily::MX` (Dienst `AE30`), `CroftPrinterFamily::DP` (Dienst `FF00`) oder `CroftPrinterFamily::None` (noch nicht verbunden)

#### Beispiel

```arduino
if (printer.family() == CroftPrinterFamily::DP) printer.settings().dpDensity = 1;
```

### Text ausgeben

### `printer.print()` / `printer.println()` / `printer.printf()` / `printer.write()`

Geerbt von Arduino `Print` – funktionieren wie bei `Serial`. Text wird
gesammelt; ein Zeilenende `'\n'` (z. B. durch `println()`) druckt die Zeile.
Zu lange Zeilen werden umgebrochen. `'\r'` wird ignoriert, `'\t'` springt zum
nächsten Tabulator. Text wird als UTF-8 gelesen (ungültige Bytes als Latin-1).

#### Syntax

```
printer.print(wert)
printer.print(wert, format)
printer.println()
printer.println(wert)
printer.printf(format, …)
printer.write(byte)
printer.write(puffer, länge)
```

#### Parameter

- **wert:** Text, Zahl, `String` usw. – alles, was `Print` kennt
- **format:** bei Zahlen `DEC`, `HEX`, `OCT`, `BIN` oder die Zahl der Nachkommastellen; bei `printf` ein Formatstring

#### Rückgabe

Anzahl der verarbeiteten Bytes (`size_t`)

#### Beispiel

```arduino
printer.println("Grüße, 12,50 € bei 21 °C");
printer.println(3.14159, 2);
printer.printf("%-10s %6.2f €\n", "Kaffee", 2.5);
```

### Layout

Alle Funktionen, die das Aussehen ändern, drucken eine angefangene Zeile
vorher aus. Attribute gelten immer für ganze Zeilen.

### `printer.setCharsPerLine()`

Legt fest, wie viele Zeichen in eine Zeile passen. Schrift und Vergrößerung
werden automatisch gewählt (Tabelle in [readme.md](readme.md#zeichen-pro-zeile-und-schriftgröße)).

#### Syntax

```
printer.setCharsPerLine(n)
```

#### Parameter

- **n:** Zeichen pro Zeile (`uint8_t`), 4…96; Standard 48

#### Rückgabe

- `true`: übernommen
- `false`: ungültiger Wert, alte Einstellung bleibt

#### Beispiel

```arduino
printer.setCharsPerLine(16);
printer.println("GROSS");
printer.setCharsPerLine(48);
```

### `printer.charsPerLine()`

Liefert die eingestellte Zeichenzahl pro Zeile.

#### Syntax

```
printer.charsPerLine()
```

#### Parameter

Keine

#### Rückgabe

Zeichen pro Zeile (`uint8_t`)

### `printer.setBold()`

Schaltet Fettdruck ein oder aus (jedes Pixel wird um eines nach rechts verbreitert).

#### Syntax

```
printer.setBold(an)
```

#### Parameter

- **an:** `true` = fett, `false` = normal

#### Rückgabe

Nichts

#### Beispiel

```arduino
printer.setBold(true);
printer.println("Wichtig");
printer.setBold(false);
```

### `printer.setUnderline()`

Schaltet Unterstreichen ein oder aus. Die Linie reicht über die Breite des Textes.

#### Syntax

```
printer.setUnderline(an)
```

#### Parameter

- **an:** `true` = unterstrichen, `false` = normal

#### Rückgabe

Nichts

### `printer.setInverse()`

Druckt weiß auf schwarz. Der schwarze Balken reicht über die Breite des
Textes – für etwas Rand Leerzeichen davor und dahinter setzen.

Inverse Zeilen nur kurz halten: Ist der Balken breiter als etwa 36 mm
(`CROFT_SAFE_BLACK_DOTS`, drei Viertel der Breite), druckt der Drucker ihn grau
(siehe [Grenzen](readme.md#12-grenzen-und-bekannte-eigenheiten)).

#### Syntax

```
printer.setInverse(an)
```

#### Parameter

- **an:** `true` = invers, `false` = normal

#### Rückgabe

Nichts

#### Beispiel

```arduino
printer.setInverse(true);
printer.println(" ACHTUNG ");
printer.setInverse(false);
```

### `printer.setDoubleHeight()`

Druckt doppelt hoch bei gleicher Breite. Entspricht `setHeightScale(2)` bzw. `setHeightScale(1)`.

#### Syntax

```
printer.setDoubleHeight(an)
```

#### Parameter

- **an:** `true` = doppelt hoch, `false` = normal

#### Rückgabe

Nichts

### `printer.setHeightScale()`

Vergrößert die Schrift nur in der Höhe.

#### Syntax

```
printer.setHeightScale(faktor)
```

#### Parameter

- **faktor:** 1…4 (`uint8_t`); Werte darüber werden auf 4 begrenzt

#### Rückgabe

Nichts

### `printer.setAlign()`

Legt die Ausrichtung fest. Umgebrochene Zeilen werden einzeln ausgerichtet.

#### Syntax

```
printer.setAlign(ausrichtung)
```

#### Parameter

- **ausrichtung:** `CroftAlign::Left`, `CroftAlign::Center` oder `CroftAlign::Right`

#### Rückgabe

Nichts

#### Beispiel

```arduino
printer.setAlign(CroftAlign::Center);
printer.println("Vielen Dank!");
printer.setAlign(CroftAlign::Left);
```

### `printer.setLineSpacing()`

Legt den zusätzlichen Abstand unter jeder Zeile fest. Bei großen Schriften
wird er proportional vergrößert.

#### Syntax

```
printer.setLineSpacing(pixel)
```

#### Parameter

- **pixel:** Abstand in Pixelzeilen (`uint8_t`), Standard 2

#### Rückgabe

Nichts

### `printer.setTabSize()`

Legt den Abstand der Tabulatoren fest.

#### Syntax

```
printer.setTabSize(n)
```

#### Parameter

- **n:** Tabulatorweite in Zeichen (`uint8_t`), Standard 8; 0 wird als 1 behandelt

#### Rückgabe

Nichts

### `printer.setWordWrap()`

Legt fest, wie zu lange Zeilen umgebrochen werden.

#### Syntax

```
printer.setWordWrap(an)
```

#### Parameter

- **an:** `true` = an Wortgrenzen (Standard; Leerzeichen am Zeilenanfang fallen weg), `false` = hart nach n Zeichen

#### Rückgabe

Nichts

### `printer.resetStyle()`

Setzt fett, invers, unterstrichen, Höhe und Ausrichtung zurück. Zeichenzahl,
Zeilenabstand, Tabulator und Umbruch bleiben unverändert.

#### Syntax

```
printer.resetStyle()
```

#### Parameter

Keine

#### Rückgabe

Nichts

### Linien, Vorschub und Grafik

### `printer.separator()`

Druckt eine Zeile aus einem Zeichen über die volle Zeichenzahl.

#### Syntax

```
printer.separator()
printer.separator(zeichen)
```

#### Parameter

- **zeichen:** ASCII-Zeichen (`char`), Standard `'-'`

#### Rückgabe

Nichts

#### Beispiel

```arduino
printer.separator('=');
```

### `printer.rule()`

Zeichnet eine durchgezogene Pixellinie über die Textbreite, mit je einer
leeren Pixelzeile darüber und darunter. Die Linie ist höchstens
`CROFT_SAFE_BLACK_DOTS` (288) Punkte breit und mittig – breitere Linien druckt
der Drucker nur grau.

#### Syntax

```
printer.rule()
printer.rule(dicke)
```

#### Parameter

- **dicke:** Liniendicke in Pixelzeilen (`uint8_t`), Standard 2

#### Rückgabe

Nichts

### `printer.leftRight()`

Setzt einen Text links und einen rechts in dieselbe Zeile und füllt
dazwischen auf. Passen beide nicht in eine Zeile, kommt der linke Text in
eine Zeile und der rechte rechtsbündig in die nächste.

#### Syntax

```
printer.leftRight(links, rechts)
printer.leftRight(links, rechts, füllzeichen)
```

#### Parameter

- **links:** linker Text (`const char*`)
- **rechts:** rechter Text (`const char*`)
- **füllzeichen:** ASCII-Zeichen zum Auffüllen (`char`), Standard `' '`

#### Rückgabe

Nichts

#### Beispiel

```arduino
printer.leftRight("2x Kaffee", "5,00 €", '.');   // 2x Kaffee .......... 5,00 €
```

### `printer.feed()`

Schiebt das Papier vor. 8 Pixelzeilen ≈ 1 mm.

#### Syntax

```
printer.feed(zeilen)
```

#### Parameter

- **zeilen:** Anzahl Pixelzeilen (`uint16_t`)

#### Rückgabe

Nichts

### `printer.printRow()`

Druckt eine Pixelzeile für eigene Grafik. Bit 0 des ersten Bytes ist das
Pixel ganz links (LSB zuerst), ein gesetztes Bit ist schwarz. Bilder im
XBM-Format haben dieselbe Bitfolge.

Höchstens etwa 300 schwarze Punkte pro Zeile (`CROFT_DENSE_ROW_DOTS`), besser
288 (`CROFT_SAFE_BLACK_DOTS`): Zeilen mit mehr Schwarz kommen grau. Ein Raster
(Schachbrett) statt einer vollen Fläche hilft nicht, es wird noch heller.
Mit `setDebug()` meldet die Bibliothek am Auftragsende, wie viele Zeilen
über der Grenze lagen.

#### Syntax

```
printer.printRow(zeile)
```

#### Parameter

- **zeile:** 48 Byte (`const uint8_t[CROFT_ROW_BYTES]`) = 384 Pixel

#### Rückgabe

Nichts

#### Beispiel

```arduino
uint8_t zeile[CROFT_ROW_BYTES];
memset(zeile, 0, sizeof zeile);
for (int x = 0; x < 192; x++) zeile[x >> 3] |= (uint8_t)(1u << (x & 7));   // linke Hälfte schwarz
for (int i = 0; i < 16; i++) printer.printRow(zeile);
```

### Aufträge

### `printer.flush()`

Druckt eine angefangene Zeile, beendet den Auftrag und schiebt das Papier um
`settings().endFeed` Pixelzeilen vor.

#### Syntax

```
printer.flush()
```

#### Parameter

Keine

#### Rückgabe

Nichts

### `printer.endJob()`

Wie `flush()`, aber mit eigenem Vorschub.

#### Syntax

```
printer.endJob(zeilen)
```

#### Parameter

- **zeilen:** Vorschub in Pixelzeilen (`uint16_t`)

#### Rückgabe

Nichts

### `printer.loop()` / `printer.poll()`

In `loop()` des Sketches aufrufen. Beendet einen Auftrag, wenn seit der
letzten Ausgabe die Auto-Flush-Zeit vergangen ist, und gibt bei
`setDebug()` die Meldungen des Druckers aus. `poll()` ist ein anderer Name
für dieselbe Funktion.

#### Syntax

```
printer.loop()
printer.poll()
```

#### Parameter

Keine

#### Rückgabe

Nichts

#### Beispiel

```arduino
void loop() {
  printer.poll();
}
```

### `printer.setAutoFlush()`

Legt fest, nach welcher Pause `loop()` einen Auftrag automatisch beendet.

#### Syntax

```
printer.setAutoFlush(ms)
```

#### Parameter

- **ms:** Pause in Millisekunden (`uint32_t`), Standard 1500

#### Rückgabe

Nichts

### Einstellungen und Status

### `printer.settings()`

Zugriff auf die Druckparameter (siehe [CroftPrintSettings](#struktur-croftprintsettings)).
Änderungen wirken ab dem nächsten Auftrag.

#### Syntax

```
printer.settings()
```

#### Parameter

Keine

#### Rückgabe

Referenz auf `CroftPrintSettings`

#### Beispiel

```arduino
printer.settings().energy  = 36000;   // dunkler
printer.settings().endFeed = 80;      // 10 mm Vorschub am Ende
```

### `printer.setAutoTemperature()`

Schaltet die automatische Energieabsenkung bei heißem Druckkopf ein oder aus
(Tabelle in [readme.md](readme.md#temperatur)).

#### Syntax

```
printer.setAutoTemperature(an)
```

#### Parameter

- **an:** `true` = anpassen (Standard), `false` = immer `settings().energy` verwenden

#### Rückgabe

Nichts

### `printer.temperature()`

Liefert die zuletzt vom Drucker gemeldete Kopftemperatur. Der MX10 meldet
sie nur gelegentlich von sich aus; abfragen lässt sie sich nicht. Meldungen
älter als 3 Minuten gelten als unbekannt. DP-Drucker melden keine Temperatur.

#### Syntax

```
printer.temperature()
```

#### Parameter

Keine

#### Rückgabe

Temperatur in °C (`int`), -1 = unbekannt

#### Beispiel

```arduino
int t = printer.temperature();
if (t >= 0) printer.printf("Kopf %d °C\n", t);
```

### `printer.state()`

Liefert den zuletzt gemeldeten Druckerstatus. Er wird bei jedem Auftrag
automatisch abgefragt.

#### Syntax

```
printer.state()
```

#### Parameter

Keine

#### Rückgabe

[`CroftPrinterState`](#aufzählung-croftprinterstate)

### `printer.requestState()`

Fragt den Status beim Drucker an. Die Antwort kommt nach einigen
Millisekunden und ist dann über `state()` abrufbar.

#### Syntax

```
printer.requestState()
```

#### Parameter

Keine

#### Rückgabe

Nichts

#### Beispiel

```arduino
printer.requestState();
delay(300);
if (printer.state() == CroftPrinterState::NoPaper) Serial.println("Papier fehlt!");
```

### `printer.setDebug()`

Schreibt Meldungen der Bibliothek (Präfix `[Drucker]`) und jede Meldung des
Druckers als Hex auf einen Stream. Am Ende eines Auftrags steht dort auch,
wie viele Pixelzeilen mehr als `CROFT_DENSE_ROW_DOTS` schwarze Punkte hatten
und deshalb grau kommen.

#### Syntax

```
printer.setDebug(stream)
```

#### Parameter

- **stream:** z. B. `Serial` (`Stream&`)

#### Rückgabe

Nichts

#### Beispiel

```arduino
Serial.begin(115200);
printer.setDebug(Serial);
```

### `printer.renderer()`

Zugriff auf den internen [CroftTextRenderer](#klasse-crofttextrenderer), z. B.
um die gewählte Schrift abzufragen.

#### Syntax

```
printer.renderer()
```

#### Parameter

Keine

#### Rückgabe

`const CroftTextRenderer&`

#### Beispiel

```arduino
Serial.printf("Schrift %s, %ux\n",
              printer.renderer().font()->name, printer.renderer().scaleX());
```

### `printer.setPacketSize()`

Legt die Größe der Bluetooth-Pakete fest. Wird beim Verbinden automatisch
aus der ausgehandelten MTU bestimmt (meist 180) – nur **nach** `connect()`
ändern.

#### Syntax

```
printer.setPacketSize(bytes)
```

#### Parameter

- **bytes:** 20…244 (`uint16_t`)

#### Rückgabe

Nichts

### `printer.setPacketInterval()`

Legt die Pause nach jedem Bluetooth-Paket fest. Größer wählen, falls der
Drucker Zeilen verschluckt.

#### Syntax

```
printer.setPacketInterval(ms)
```

#### Parameter

- **ms:** Pause in Millisekunden (`uint16_t`), Standard 20

#### Rückgabe

Nichts

---

## Struktur CroftPrintSettings

Druckparameter, die zu Beginn jedes Auftrags an den Drucker gehen. Zugriff
über `printer.settings()`. Standard = bewährte Werte für den MX10.

| Feld | Typ | Standard | Bedeutung |
|---|---|---|---|
| `quality` | `uint8_t` | 5 | Druckqualität 1…5 |
| `energy` | `uint16_t` | 30000 | Heizenergie (höher = dunkler, bis etwa 40000); 0 = nicht senden. Macht große schwarze Flächen nicht dunkler |
| `density` | `uint8_t` | 200 | Dichte; 0 = nicht senden |
| `speed` | `uint8_t` | 10 | Geschwindigkeit |
| `endFeed` | `uint16_t` | 48 | Vorschub am Auftragsende in Pixelzeilen (48 = 6 mm) |
| `dpDensity` | `uint8_t` | 2 | nur DP-Drucker: Dichte 0 hell, 1 mittel, 2 dunkel; > 2 = nicht senden |
| `dpCompress` | `int8_t` | -1 | nur DP-Drucker: Bilder im zlib-Format (`1F 10`); -1 automatisch nach Modell, 0 nie (`GS v 0`), 1 immer |

`quality`, `energy`, `density` und `speed` gelten nur für MX-Drucker.

---

## Aufzählung CroftAlign

| Wert | Bedeutung |
|---|---|
| `CroftAlign::Left` | linksbündig (Standard) |
| `CroftAlign::Center` | zentriert |
| `CroftAlign::Right` | rechtsbündig |

---

## Aufzählung CroftPrinterState

| Wert | Bedeutung |
|---|---|
| `CroftPrinterState::Unknown` | noch nichts gemeldet oder unbekannter Code |
| `CroftPrinterState::Ok` | bereit |
| `CroftPrinterState::NoPaper` | kein Papier oder Klappe offen |
| `CroftPrinterState::Overheat` | Druckkopf überhitzt |
| `CroftPrinterState::LowBattery` | Akku schwach |
| `CroftPrinterState::Busy` | druckt gerade |
| `CroftPrinterState::CoverOpen` | Deckel offen (nur DP-Drucker) |

---

## Aufzählung CroftPrinterFamily

| Wert | Bedeutung |
|---|---|
| `CroftPrinterFamily::None` | nicht verbunden |
| `CroftPrinterFamily::MX` | Protokoll „51 78“, Dienst `AE30` (MX10, Cat-Printer) |
| `CroftPrinterFamily::DP` | ESC/POS-artig, Dienst `FF00` (DP_L1, DP_L1S) |

---

## Klasse CroftTextRenderer

```arduino
#include <CroftTextRenderer.h>
```

Wandelt Textzeilen in Pixelzeilen um – ohne Bluetooth und ohne Arduino-Abhängigkeit.
Jede fertige Pixelzeile (48 Byte, LSB = links) wird an eine eigene Funktion
übergeben. `CroftLinePrinter` nutzt intern ein solches Objekt; eigenständig
eignet es sich z. B. für Displays oder eine Vorschau.

Die Funktionen `setCharsPerLine()`, `charsPerLine()`, `setHeightScale()`,
`setBold()`, `setInverse()`, `setUnderline()`, `setAlign()`,
`setLineSpacing()`, `setTabSize()` und `setWordWrap()` verhalten sich wie die
gleichnamigen Funktionen von `CroftLinePrinter`.

### `renderer.renderLine()`

Wandelt eine logische Zeile in Pixelzeilen um und bricht sie bei Bedarf um.

#### Syntax

```
renderer.renderLine(text, länge, ziel, kontext)
```

#### Parameter

- **text:** Zeile als UTF-8 (`const char*`), ohne `'\n'`
- **länge:** Länge in Bytes (`size_t`)
- **ziel:** Funktion `void ziel(const uint8_t* zeile, void* kontext)`, wird für jede Pixelzeile aufgerufen
- **kontext:** beliebiger Zeiger, wird an `ziel` durchgereicht (`void*`)

#### Rückgabe

Anzahl der erzeugten Pixelzeilen (`uint32_t`)

#### Beispiel

```arduino
#include <CroftTextRenderer.h>

CroftTextRenderer r;

void zeileFertig(const uint8_t* zeile, void* kontext) {
  // 48 Byte, LSB = links – z. B. auf ein Display zeichnen
}

void setup() {
  r.setCharsPerLine(32);
  r.setAlign(CroftAlign::Center);
  const char* text = "Hallo Welt";
  r.renderLine(text, strlen(text), zeileFertig, nullptr);
}

void loop() {}
```

### `renderer.font()`

Liefert die gewählte Schrift.

#### Rückgabe

`const CroftFont*` mit den Feldern `width`, `height`, `yMul`, `data` und `name` (`"3x5"`, `"6x11"` oder `"8x16"`)

### `renderer.cellWidth()` / `scaleX()` / `scaleY()` / `lineHeight()`

Maße der aktuellen Einstellung.

#### Rückgabe

- `cellWidth()`: Breite einer Zeichenzelle in Pixeln (`uint8_t`)
- `scaleX()`: horizontale Vergrößerung (`uint8_t`)
- `scaleY()`: vertikale Vergrößerung einschließlich `setHeightScale()` (`uint8_t`)
- `lineHeight()`: Höhe einer gedruckten Zeile einschließlich Zeilenabstand in Pixelzeilen (`uint16_t`)

### `renderer.bold()` / `renderer.align()`

Liefern die aktuelle Einstellung für Fettdruck (`bool`) bzw. Ausrichtung (`CroftAlign`).

### `CroftTextRenderer::glyphIndex()`

Statische Funktion: ordnet einem Unicode-Zeichen die Glyphe im eingebauten
Zeichensatz zu (Ersetzungen siehe [readme.md](readme.md#zeichensatz)).

#### Syntax

```
CroftTextRenderer::glyphIndex(codepoint)
```

#### Parameter

- **codepoint:** Unicode-Codepunkt (`uint32_t`)

#### Rückgabe

Glyphen-Index 0…105 (`uint8_t`); unbekannte Zeichen liefern den Index von `'?'`

---

## Konstanten

| Name | Wert | Bedeutung |
|---|---|---|
| `CROFT_PRINT_WIDTH` | 384 | Druckbreite in Pixeln (48 mm) |
| `CROFT_ROW_BYTES` | 48 | Bytes pro Pixelzeile |
| `CROFT_SAFE_BLACK_DOTS` | 288 | so viele schwarze Punkte pro Zeile (36 mm) drucken noch tiefschwarz |
| `CROFT_DENSE_ROW_DOTS` | 300 | ab hier kommt eine Zeile grau (gemessen am MX10) |
| `CROFT_MAX_LINE` | 512 | max. Zeichen einer logischen Zeile; längere werden geteilt |
| `CROFT_GLYPH_COUNT` | 106 | Anzahl Glyphen im Zeichensatz |
