// Kleiner IPP-Server (IPP Everywhere): Windows, macOS, Linux, Android und iOS
// drucken damit ohne eigenen Treiber auf den Thermodrucker.
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <CroftLinePrinter.h>

class IppServer {
public:
  explicit IppServer(CroftLinePrinter& p) : _p(p), _server(631) {}

  /// Startet Server und mDNS. hostName ohne ".local", name = Anzeigename.
  void begin(const char* hostName, const char* name = "CROFT LinePrinter");
  /// In loop() aufrufen
  void loop();

  void setPrinterFilter(const char* f) { _filter = f; }
  void setLog(Stream& s) { _log = &s; }

private:
  struct Job {
    uint32_t id = 0;
    uint8_t state = 0;            // 3 wartend, 5 druckt, 7 abgebrochen, 8 fehlgeschlagen, 9 fertig
    String name;
    String reason = "none";
    uint32_t created = 0, completed = 0, pages = 0;
  };

  void handleClient(WiFiClient& c);
  bool ensurePrinter();
  void log(const char* fmt, ...);

  CroftLinePrinter& _p;
  WiFiServer _server;
  String _host, _name, _uuid, _filter = "MX";
  Stream* _log = nullptr;
  Job _job;
  uint32_t _nextJob = 1;
  uint32_t _lastTry = 0;
  bool _busy = false;

  friend class IppHandler;
};
