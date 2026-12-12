// ---------------------------------------------------------------------------
//  CroftLinePrinter – ESP32 nutzt einen BLE-Thermo-Minidrucker als
//  Zeilendrucker. Zwei Druckerfamilien, beim Verbinden automatisch erkannt:
//    MX  Protokoll "51 78", Service AE30 (MX10, Cat-Printer mit App iPrint …)
//    DP  ESC/POS-artig, Service FF00, Credit-Flusskontrolle (DP_L1, DP_L1S …)
//
//  * erbt von Arduino-Print:  printer.println("Hallo"), printer.printf(...)
//  * eingebettete Schriften (3x5, 6x11, 8x16), 16 bis 96 Zeichen pro Zeile
//  * UTF-8 mit deutschen Umlauten, ß, €, °, µ, §
//  * fett, invers, unterstrichen, doppelt hoch, links/zentriert/rechts
//  * Flusskontrolle des Druckers, automatische Temperaturkompensation
//
//  Benötigt: ESP32 mit Bluetooth LE (ESP32, -S3, -C3, -C6 …) und den
//  Arduino-ESP32-Core 3.x oder 4.x (nutzt dessen BLE-Bibliothek; 2.x ungetestet).
//
//  © 2026 Dennis Gluth · www.gluth.mobi · Lizenz: siehe LICENSE.txt
// ---------------------------------------------------------------------------
#pragma once
#include <Arduino.h>
#include <atomic>
#include "CroftTextRenderer.h"

/// Druckparameter (Standard = bewährte Werte für den MX10)
struct CroftPrintSettings {
  uint8_t  quality  = 5;       // 1..5 (A4), 4–5 am besten
  uint16_t energy   = 30000;   // Heizenergie (AF), 0 = nicht senden
  uint8_t  density  = 200;     // Dichte (F2), 0 = nicht senden
  uint8_t  speed    = 10;      // Geschwindigkeit (BD)
  uint16_t endFeed  = 48;      // Vorschub in Pixelzeilen am Ende eines Druckauftrags
  uint8_t  dpDensity = 2;      // nur DP-Drucker: 0 hell, 1 mittel, 2 dunkel, > 2 = nicht senden
  int8_t   dpCompress = -1;    // nur DP-Drucker: Bild im zlib-Format senden; -1 = automatisch
                               // (wie die Hersteller-App, z. B. DP_L1S ja, DP_L1 nein), 0 = nie, 1 = immer
};

/// Erkannte Druckerfamilie (gültig nach connect())
enum class CroftPrinterFamily : uint8_t { None, MX, DP };

/// Druckerstatus aus der Antwort A3
/// Druckerstatus (MX: Antwort A3, DP: Statusbyte auf 10 FF 40)
enum class CroftPrinterState : uint8_t { Unknown, Ok, NoPaper, Overheat, LowBattery, Busy, CoverOpen };

class CroftLinePrinter : public Print {
public:
  CroftLinePrinter();

  // ---- Verbindung ---------------------------------------------------------
  /// BLE initialisieren (einmal in setup()). deviceName = Name des ESP32.
  void begin(const char* deviceName = "CROFT-LinePrinter");

  /// Sucht einen Drucker und verbindet. nameFilter = Namensanfang ("MX10",
  /// "MX", "DP_L1S", "DP" …). "" = jeder Drucker, dessen Name mit "MX" oder
  /// "DP_" beginnt oder der Service AE30 anbietet. Blockiert bis timeoutMs.
  bool connect(const char* nameFilter = "", uint32_t timeoutMs = 10000);

  /// Direkt per MAC-Adresse verbinden ("aa:bb:cc:dd:ee:ff"), ohne Suche.
  bool connectAddress(const char* mac);

  /// Gegenstück zu begin(): laufenden Auftrag abschließen und trennen.
  /// Der BLE-Stack des ESP32 bleibt aktiv; connect() geht danach wieder.
  void end()                    { flush(); disconnect(); }

  void disconnect();
  bool isConnected() const;
  /// Name und Adresse des verbundenen Druckers
  String printerName() const    { return _name; }
  String printerAddress() const { return _address; }
  /// MX- oder DP-Protokoll (nach connect())
  CroftPrinterFamily family() const { return _family; }

  // ---- Layout -------------------------------------------------------------
  /// 4..96 Zeichen pro Zeile; Schrift wird automatisch gewählt.
  /// Typisch: 16, 24, 32, 42, 48, 64, 80, 96
  bool setCharsPerLine(uint8_t cpl)      { flushLine(); return _r.setCharsPerLine(cpl); }
  uint8_t charsPerLine() const           { return _r.charsPerLine(); }
  void setBold(bool on)                  { flushLine(); _r.setBold(on); }
  void setInverse(bool on)               { flushLine(); _r.setInverse(on); }
  void setUnderline(bool on)             { flushLine(); _r.setUnderline(on); }
  void setDoubleHeight(bool on)          { flushLine(); _r.setHeightScale(on ? 2 : 1); }
  void setHeightScale(uint8_t f)         { flushLine(); _r.setHeightScale(f); }
  void setAlign(CroftAlign a)            { flushLine(); _r.setAlign(a); }
  void setLineSpacing(uint8_t px)        { flushLine(); _r.setLineSpacing(px); }
  void setTabSize(uint8_t n)             { _r.setTabSize(n); }
  void setWordWrap(bool on)              { _r.setWordWrap(on); }
  /// Setzt alle Textattribute zurück (links, normal, nicht fett …)
  void resetStyle();

  // ---- Drucken ------------------------------------------------------------
  /// Print-Schnittstelle: Text sammeln, '\n' druckt die Zeile
  size_t write(uint8_t c) override;
  size_t write(const uint8_t* buf, size_t len) override;

  /// Trennlinie aus Zeichen über die volle Breite
  void separator(char c = '-');
  /// Durchgezogene Linie (Pixel), Dicke in Pixelzeilen
  void rule(uint8_t thickness = 2);
  /// Zwei Texte links und rechts in einer Zeile ("Summe ........ 12,50 €")
  void leftRight(const char* left, const char* right, char fill = ' ');
  /// Leere Pixelzeilen vorschieben
  void feed(uint16_t pixelRows);
  /// Eine Rohzeile drucken (48 Byte, LSB = linkes Pixel) – für eigene Grafik
  /// (für beide Druckerfamilien gleich; die Umrechnung erledigt die Bibliothek)
  void printRow(const uint8_t row[CROFT_ROW_BYTES]);

  /// Angefangene Zeile drucken, Auftrag abschließen und Papier vorschieben
  void flush() override;
  /// Wie flush(), aber mit eigenem Vorschub
  void endJob(uint16_t feedRows);

  /// In loop() aufrufen: schließt einen Auftrag nach autoFlushMs ohne Text ab
  void loop();
  /// Anderer Name für loop() – wie poll() in anderen Arduino-Bibliotheken
  void poll()                    { loop(); }
  void setAutoFlush(uint32_t ms) { _autoFlushMs = ms; }

  // ---- Einstellungen / Status --------------------------------------------
  CroftPrintSettings& settings() { return _set; }
  void setPacketSize(uint16_t n) { _packet = constrain(n, 20, 244); }
  void setPacketInterval(uint16_t ms) { _intervalMs = ms; }
  /// Energie automatisch an die Kopftemperatur anpassen (Standard: an, nur MX)
  void setAutoTemperature(bool on) { _autoTemp = on; }

  /// Letzte gemeldete Kopftemperatur in °C, -1 = unbekannt (DP meldet keine)
  int temperature() const;
  CroftPrinterState state() const { return _state; }
  /// Status beim Drucker anfragen (Antwort kommt asynchron, siehe state())
  void requestState();

  /// Debug-Ausgabe, z. B. printer.setDebug(Serial)
  void setDebug(Stream& s) { _dbg = &s; }

  /// Zugriff auf den Renderer (Schriftinfo etc.)
  const CroftTextRenderer& renderer() const { return _r; }

  // intern (Callbacks)
  void _onNotify(const uint8_t* data, size_t len);
  void _onFlow(const uint8_t* data, size_t len);     // DP: Credits/Paketgröße (FF03)
  void _onDisconnect();
  bool _matches(const String& name, bool hasService) const;

private:
  // BLE-Objekte liegen in der .cpp – je nach Core alte (BLEDevice, 2.x/3.x)
  // oder neue BLE-API (BLE.h, 4.x). So bleibt der Header unabhängig davon.
  struct Ble;
  Ble* _ble;

  CroftTextRenderer _r;
  CroftPrintSettings _set;
  String _filter, _name, _address;
  bool _begun = false;
  volatile bool _connected = false;
  volatile bool _paused = false;
  volatile int _temp = -1;
  volatile uint32_t _tempMs = 0;
  volatile CroftPrinterState _state = CroftPrinterState::Unknown;
  bool _inJob = false;
  CroftPrinterFamily _family = CroftPrinterFamily::None;
  // DP-Drucker: Credits (jedes Paket kostet einen), Paketgröße, Zeilenpuffer
  std::atomic<int> _credits{0};
  volatile bool _creditMode = false;
  volatile uint16_t _dpMtu = 0;
  static const uint8_t DP_MAX_ROWS = 128;  // Puffer: Pixelzeilen je Bildblock (zlib)
  static const uint8_t DP_RAW_ROWS = 32;   // Pixelzeilen je Rasterblock (GS v 0, unkomprimiert)
  int _dpCreditCap = 0;                    // größte Credit-Zuteilung = Puffer des Druckers
  volatile bool _dpDrop = false;           // aktueller Auftrag wird verworfen (kein Papier …)
  volatile bool _dpStalled = false;        // Drucker hängt mitten im Bild -> bis zum Neuverbinden nichts senden
  bool dpUseZlib() const;
  uint8_t* _dpRows = nullptr;
  uint8_t _dpRowCount = 0;
  uint16_t _denseRows = 0;                 // Debug: Zeilen im Auftrag, die grau kommen
  bool _autoTemp = true;
  uint32_t _lastActivity = 0;
  uint32_t _autoFlushMs = 1500;
  uint16_t _packet = 20;
  uint16_t _intervalMs = 20;
  Stream* _dbg = nullptr;

  // Debug: Meldungen des Druckers (BT-Task) puffern, später in loop() ausgeben
  static const uint8_t NOTE_SLOTS = 16, NOTE_MAX = 20;
  uint8_t _note[NOTE_SLOTS][NOTE_MAX];
  uint8_t _noteLen[NOTE_SLOTS];
  volatile uint8_t _noteHead = 0, _noteTail = 0;
  volatile uint16_t _noteLost = 0;
  void dumpNotes();

  char _line[CROFT_MAX_LINE * 2];
  size_t _lineLen = 0;

  uint8_t _buf[244];
  size_t _bufLen = 0;

  bool connectFound();
  bool connectMac(const char* mac);
  bool afterConnect();
  bool setupGatt();
  bool setupGattMX();
  bool setupGattDP();
  void emitRow(const uint8_t* row);        // eine Pixelzeile (LSB = links) an den Drucker
  void dpFlushRows();
  void dpFeed(uint16_t rows);
  void flushLine();
  void beginJob();
  void sendFrame(uint8_t cmd, const uint8_t* data, uint16_t len);
  void sendBytes(const uint8_t* data, size_t len);
  void flushPackets();
  void writePacket(const uint8_t* data, size_t len);
  static void rowSink(const uint8_t* row, void* ctx);
  void log(const char* fmt, ...);
};
