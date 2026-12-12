// CroftLinePrinter – siehe Header
#include "CroftLinePrinter.h"
#include <stdarg.h>

// Arduino-ESP32-Core 4.x hat eine neue BLE-API (BLE.h, Objekte als Werte,
// Lambdas). Core 2.x/3.x (und die nativen Tests) nutzen die alte BLEDevice-API.
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 4
  #define CROFT_BLE_V4 1
  #include <BLE.h>
#else
  #define CROFT_BLE_V4 0
  #include <BLEDevice.h>
#endif

// ---------------------------------------------------------------------------
//  Protokoll "V5G":  51 78 CMD 00 LEN_lo LEN_hi DATA… CRC8 FF
//  CRC-8 (Polynom 0x07, Startwert 0) nur über DATA
// ---------------------------------------------------------------------------
namespace {
  const uint8_t CMD_FEED     = 0xA1;
  const uint8_t CMD_ROW      = 0xA2;
  const uint8_t CMD_STATE    = 0xA3;
  const uint8_t CMD_QUALITY  = 0xA4;
  const uint8_t CMD_LATTICE  = 0xA6;
  const uint8_t CMD_ENERGY   = 0xAF;
  const uint8_t CMD_SPEED    = 0xBD;
  const uint8_t CMD_MODE     = 0xBE;
  const uint8_t CMD_DENSITY  = 0xF2;

  const uint8_t LATTICE_START[11] = { 0xAA,0x55,0x17,0x38,0x44,0x5F,0x5F,0x5F,0x44,0x38,0x2C };
  const uint8_t LATTICE_END[11]   = { 0xAA,0x55,0x17,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x17 };

  // Flusskontrolle: exakt die Meldungen, auf die die Hersteller-App reagiert
  const uint8_t P1[] = {0xAA,0x01};
  const uint8_t P2[] = {0x51,0x78,0xAE,0x01,0x01,0x00,0x10,0x70,0xFF};
  const uint8_t P3[] = {0x51,0x78,0xAE,0x01,0x00,0x10,0x70,0xFF};
  const uint8_t R1[] = {0xAA,0x00};
  const uint8_t R2[] = {0x51,0x78,0xAE,0x01,0x01,0x00,0x00,0x00,0xFF};
  const uint8_t R3[] = {0x51,0x78,0xAE,0x01,0x00,0x00,0x00,0xFF};

  bool same(const uint8_t* a, size_t na, const uint8_t* b, size_t nb) {
    return na == nb && memcmp(a, b, na) == 0;
  }

  uint8_t crc8(const uint8_t* d, size_t n) {
    uint8_t c = 0;
    while (n--) {
      c ^= *d++;
      for (uint8_t i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
    }
    return c;
  }

  // Energie bei heißem Druckkopf stufenweise senken (wie die Hersteller-App)
  uint16_t compensateEnergy(uint16_t e, int t) {
    float f = t < 50 ? 1.0f : t < 55 ? 0.9f : t < 60 ? 0.8f : t < 65 ? 0.7f : t < 70 ? 0.6f : 0.5f;
    uint32_t r = (uint32_t)(e * f + 0.5f);
    uint32_t floorE = e < 10000 ? e : 10000;
    return (uint16_t)(r < floorE ? floorE : r);
  }

  bool uuidIs(const BLEUUID& u, const char* shortHex) {
    // Vergleich über den 16-Bit-Kurzwert – robust gegen abweichende Basis-UUIDs
    // ("ae30", "0000ae30-…", "0xae30"); const_cast, weil toString() im Core 2.x/3.x nicht const ist
    String s = String(const_cast<BLEUUID&>(u).toString().c_str());
    s.toLowerCase();
    return s == shortHex || s.startsWith(String("0000") + shortHex + "-") || s.startsWith(String("0x") + shortHex);
  }

  CroftLinePrinter* g_self = nullptr;

  const uint16_t UUID_SERVICE = 0xAE30;
  const uint16_t UUID_CMD     = 0xAE01;
  const uint16_t UUID_NOTIFY  = 0xAE02;
  const uint16_t UUID_DATA    = 0xAE03;

  // DP-Drucker (DP_L1, DP_L1S …, App "Pocket Printer")
  const uint16_t DP_SERVICE   = 0xFF00;
  const uint16_t DP_RESP      = 0xFF01;   // Notify: Antworten (Status, Fertig "AA"/"OK")
  const uint16_t DP_WRITE     = 0xFF02;   // Write without response: alles
  const uint16_t DP_FLOW      = 0xFF03;   // Notify: 01 NN = Credits, 02 LO HI = Paketgröße
  const uint8_t  DP_ENABLE[4] = { 0x10, 0xFF, 0xF1, 0x03 };
  const uint8_t  DP_STOP[4]   = { 0x10, 0xFF, 0xF1, 0x45 };
  const uint8_t  DP_STATUS[3] = { 0x10, 0xFF, 0x40 };

  // DP erwartet Bit 7 = linkes Pixel, der Renderer liefert Bit 0 = links
  inline uint8_t rev8(uint8_t b) {
    b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
    b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
    return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
  }
}

// ---------------------------------------------------------------------------
//  BLE-Objekte je nach API
// ---------------------------------------------------------------------------
#if CROFT_BLE_V4

struct CroftLinePrinter::Ble {
  BLEClient client;                       // leere Handles = nicht vorhanden
  BLERemoteCharacteristic cmd, data, notify, flow;   // flow: nur DP (FF03)
  BLEAdvertisedDevice found;
  volatile bool haveFound = false;
};

#else

struct CroftLinePrinter::Ble {
  BLEClient* client = nullptr;
  BLERemoteCharacteristic* cmd = nullptr;     // AE01 Befehle
  BLERemoteCharacteristic* data = nullptr;    // Druckdaten (AE01, bei MXW-Modellen AE03)
  BLERemoteCharacteristic* notify = nullptr;  // AE02 bzw. FF01 Meldungen
  BLERemoteCharacteristic* flow = nullptr;    // nur DP: FF03 Credits
  BLEAdvertisedDevice* found = nullptr;
  volatile bool haveFound = false;

  // als verschachtelte Klasse mit Zugriff auf CroftLinePrinter::_ble
  class ScanCb : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice dev) override {
      if (!g_self || g_self->_ble->haveFound) return;
      bool hasSvc = dev.haveServiceUUID() && dev.isAdvertisingService(BLEUUID(UUID_SERVICE));
      if (!g_self->_matches(String(dev.getName().c_str()), hasSvc)) return;
      g_self->_ble->found = new BLEAdvertisedDevice(dev);
      g_self->_ble->haveFound = true;
      BLEDevice::getScan()->stop();
    }
  };
};

namespace {
  class ClientCb : public BLEClientCallbacks {
    void onConnect(BLEClient*) override {}
    void onDisconnect(BLEClient*) override { if (g_self) g_self->_onDisconnect(); }
  };
  void notifyCb(BLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
    if (g_self) g_self->_onNotify(data, len);
  }
  void flowCb(BLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
    if (g_self) g_self->_onFlow(data, len);
  }
}

#endif

// ---------------------------------------------------------------------------

CroftLinePrinter::CroftLinePrinter() : _ble(new Ble) { g_self = this; }

void CroftLinePrinter::log(const char* fmt, ...) {
  if (!_dbg) return;
  char b[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  _dbg->print(F("[Drucker] "));
  _dbg->println(b);
}

void CroftLinePrinter::begin(const char* deviceName) {
  if (_begun) return;
#if CROFT_BLE_V4
  BLE.begin(deviceName);
  BLE.setMTU(247);                        // größere Pakete erlauben (ausgehandelt beim Verbinden)
#else
  BLEDevice::init(deviceName);
  BLEDevice::setMTU(247);
#endif
  _begun = true;
}

bool CroftLinePrinter::isConnected() const {
#if CROFT_BLE_V4
  return _connected && _ble->client && _ble->client.isConnected();
#else
  return _connected && _ble->client && _ble->client->isConnected();
#endif
}

/// Passt ein gefundenes Gerät zum Namensfilter? (läuft im BT-Task)
bool CroftLinePrinter::_matches(const String& name, bool hasService) const {
  if (_filter.length()) {
    String n = name, f = _filter;
    n.toUpperCase(); f.toUpperCase();
    return n.startsWith(f);
  }
  return hasService || name.startsWith("MX") || name.startsWith("DP_");
}

bool CroftLinePrinter::connect(const char* nameFilter, uint32_t timeoutMs) {
  begin();
  if (isConnected()) return true;
  _filter = nameFilter ? nameFilter : "";
  _ble->haveFound = false;
  log("Suche Drucker '%s' ...", _filter.c_str());
  uint32_t t0 = millis();

#if CROFT_BLE_V4
  _ble->found = BLEAdvertisedDevice();
  BLEScan scan = BLE.getScan();
  scan.onResult([this](const BLEAdvertisedDevice& dev) {
    if (_ble->haveFound) return;
    bool hasSvc = dev.haveServiceUUID() && dev.isAdvertisingService(BLEUUID(UUID_SERVICE));
    if (!_matches(dev.getName(), hasSvc)) return;
    _ble->found = dev;                    // Handle kopieren, erst danach Flag setzen
    _ble->haveFound = true;
  });
  scan.setActiveScan(true);               // liefert auch den Gerätenamen
  scan.setInterval(100);
  scan.setWindow(99);
  scan.clearResults();
  scan.start(timeoutMs);                  // läuft im Hintergrund
  while (!_ble->haveFound && millis() - t0 < timeoutMs) delay(20);
  scan.stop();
  scan.onResult(nullptr);
  scan.clearResults();
#else
  delete _ble->found;
  _ble->found = nullptr;
  static Ble::ScanCb scanCb;
  BLEScan* scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&scanCb);
  scan->setActiveScan(true);              // liefert auch den Gerätenamen
  scan->setInterval(100);
  scan->setWindow(99);
  while (!_ble->haveFound && millis() - t0 < timeoutMs) {
    scan->start(1, false);                // blockiert max. 1 s, stop() beendet früher
    scan->clearResults();
  }
#endif

  if (!_ble->haveFound) {
    log("kein Drucker gefunden");
    return false;
  }
  return connectFound();
}

bool CroftLinePrinter::connectAddress(const char* mac) {
  begin();
  if (isConnected()) return true;
  return connectMac(mac);
}

#if CROFT_BLE_V4

bool CroftLinePrinter::connectFound() {
  if (!_ble->client) {
    _ble->client = BLE.createClient();
    _ble->client.onDisconnect([this](BLEClient&, const BLEConnInfo&, uint8_t) { _onDisconnect(); });
  }
  _name = _ble->found.getName();
  _address = _ble->found.getAddress().toString();
  log("verbinde mit %s (%s) ...", _name.c_str(), _address.c_str());
  BTStatus st = _ble->client.connect(_ble->found, 10000);
  if (!st) {
    log("Verbindung fehlgeschlagen: %s", st.toString());
    return false;
  }
  return afterConnect();
}

bool CroftLinePrinter::connectMac(const char* mac) {
  if (!_ble->client) {
    _ble->client = BLE.createClient();
    _ble->client.onDisconnect([this](BLEClient&, const BLEConnInfo&, uint8_t) { _onDisconnect(); });
  }
  _name = "";
  _address = mac;
  log("verbinde mit %s ...", mac);
  BTAddress pub(mac);                                      // öffentliche Adresse
  BTStatus st = _ble->client.connect(pub, 10000);
  if (!st) st = _ble->client.connect(BTAddress(pub.data(), BTAddress::Random), 10000);
  if (!st) {
    log("Verbindung fehlgeschlagen: %s", st.toString());
    return false;
  }
  return afterConnect();
}

bool CroftLinePrinter::setupGattMX() {
  BLERemoteService svc = _ble->client.getService(BLEUUID(UUID_SERVICE));
  if (!svc) {                                              // Fallback: alle Services durchsuchen
    for (BLERemoteService& s : _ble->client.getServices())
      if (uuidIs(s.getUUID(), "ae30")) { svc = s; break; }
  }
  if (!svc) return false;

  _ble->cmd = svc.getCharacteristic(BLEUUID(UUID_CMD));
  _ble->notify = svc.getCharacteristic(BLEUUID(UUID_NOTIFY));
  BLERemoteCharacteristic ae03 = svc.getCharacteristic(BLEUUID(UUID_DATA));
  if (!_ble->cmd || !_ble->notify) {
    for (BLERemoteCharacteristic& c : svc.getCharacteristics()) {
      BLEUUID u = c.getUUID();
      if (!_ble->cmd && uuidIs(u, "ae01")) _ble->cmd = c;
      if (!_ble->notify && uuidIs(u, "ae02")) _ble->notify = c;
      if (!ae03 && uuidIs(u, "ae03")) ae03 = c;
    }
  }
  if (!_ble->cmd) return false;
  _family = CroftPrinterFamily::MX;
  _ble->flow = BLERemoteCharacteristic();
  // Hersteller-App: Druckdaten bei MXW-Modellen über AE03, sonst AE01
  String n = _name; n.toUpperCase();
  _ble->data = (ae03 && n.startsWith("MXW")) ? ae03 : _ble->cmd;
  if (_ble->notify && _ble->notify.canNotify())
    _ble->notify.subscribe(BLESubscription::Notify,
      [this](BLERemoteCharacteristic&, const uint8_t* d, size_t len, BLESubscription) { _onNotify(d, len); });
  return true;
}

bool CroftLinePrinter::setupGattDP() {
  BLERemoteService svc = _ble->client.getService(BLEUUID(DP_SERVICE));
  if (!svc) {
    for (BLERemoteService& s : _ble->client.getServices())
      if (uuidIs(s.getUUID(), "ff00")) { svc = s; break; }
  }
  if (!svc) return false;
  _ble->cmd = svc.getCharacteristic(BLEUUID(DP_WRITE));
  _ble->notify = svc.getCharacteristic(BLEUUID(DP_RESP));
  _ble->flow = svc.getCharacteristic(BLEUUID(DP_FLOW));
  if (!_ble->cmd || !_ble->notify || !_ble->flow) {
    for (BLERemoteCharacteristic& c : svc.getCharacteristics()) {
      BLEUUID u = c.getUUID();
      if (!_ble->cmd && uuidIs(u, "ff02")) _ble->cmd = c;
      if (!_ble->notify && uuidIs(u, "ff01")) _ble->notify = c;
      if (!_ble->flow && uuidIs(u, "ff03")) _ble->flow = c;
    }
  }
  if (!_ble->cmd || !_ble->notify) return false;
  _family = CroftPrinterFamily::DP;                        // vor dem Abonnieren: Meldungen kommen sofort
  _ble->data = _ble->cmd;
  if (_ble->notify.canNotify())
    _ble->notify.subscribe(BLESubscription::Notify,
      [this](BLERemoteCharacteristic&, const uint8_t* d, size_t len, BLESubscription) { _onNotify(d, len); });
  if (_ble->flow && _ble->flow.canNotify())
    _ble->flow.subscribe(BLESubscription::Notify,
      [this](BLERemoteCharacteristic&, const uint8_t* d, size_t len, BLESubscription) { _onFlow(d, len); });
  return true;
}

void CroftLinePrinter::disconnect() {
  if (_ble->client && _ble->client.isConnected()) _ble->client.disconnect();
  _connected = false;
}

#else  // alte BLEDevice-API (Core 2.x / 3.x)

bool CroftLinePrinter::connectFound() {
  if (!_ble->client) {
    _ble->client = BLEDevice::createClient();
    static ClientCb clientCb;
    _ble->client->setClientCallbacks(&clientCb);
  }
  BLEAdvertisedDevice* dev = _ble->found;
  _name = String(dev->getName().c_str());
  _address = String(dev->getAddress().toString().c_str());
  log("verbinde mit %s (%s) ...", _name.c_str(), _address.c_str());
  if (!_ble->client->connect(dev)) {
    log("Verbindung fehlgeschlagen");
    return false;
  }
  return afterConnect();
}

bool CroftLinePrinter::connectMac(const char* mac) {
  if (!_ble->client) {
    _ble->client = BLEDevice::createClient();
    static ClientCb clientCb;
    _ble->client->setClientCallbacks(&clientCb);
  }
  _name = "";
  _address = mac;
  log("verbinde mit %s ...", mac);
  BLEAddress addr(mac);
  bool ok = _ble->client->connect(addr);                   // öffentliche Adresse
#ifdef BLE_ADDR_RANDOM                                     // NimBLE-Backend (Core 3.x, z. B. S3/C3)
  if (!ok) ok = _ble->client->connect(addr, BLE_ADDR_RANDOM);
#else                                                      // Bluedroid
  if (!ok) ok = _ble->client->connect(addr, BLE_ADDR_TYPE_RANDOM);
#endif
  if (!ok) {
    log("Verbindung fehlgeschlagen");
    return false;
  }
  return afterConnect();
}

bool CroftLinePrinter::setupGattMX() {
  BLEClient* cl = _ble->client;
  BLERemoteService* svc = cl->getService(BLEUUID(UUID_SERVICE));
  if (!svc) {                                              // Fallback: alle Services durchsuchen
    auto* all = cl->getServices();
    if (all) for (auto& kv : *all)
      if (uuidIs(kv.second->getUUID(), "ae30")) { svc = kv.second; break; }
  }
  if (!svc) return false;

  _ble->cmd = svc->getCharacteristic(BLEUUID(UUID_CMD));
  _ble->notify = svc->getCharacteristic(BLEUUID(UUID_NOTIFY));
  BLERemoteCharacteristic* ae03 = svc->getCharacteristic(BLEUUID(UUID_DATA));
  if (!_ble->cmd || !_ble->notify) {
    auto* chars = svc->getCharacteristics();
    if (chars) for (auto& kv : *chars) {
      const BLEUUID& u = kv.second->getUUID();
      if (!_ble->cmd && uuidIs(u, "ae01")) _ble->cmd = kv.second;
      if (!_ble->notify && uuidIs(u, "ae02")) _ble->notify = kv.second;
      if (!ae03 && uuidIs(u, "ae03")) ae03 = kv.second;
    }
  }
  if (!_ble->cmd) return false;
  _family = CroftPrinterFamily::MX;
  _ble->flow = nullptr;
  // Hersteller-App: Druckdaten bei MXW-Modellen über AE03, sonst AE01
  String n = _name; n.toUpperCase();
  _ble->data = (ae03 && n.startsWith("MXW")) ? ae03 : _ble->cmd;
  if (_ble->notify && _ble->notify->canNotify()) _ble->notify->registerForNotify(notifyCb);
  return true;
}

bool CroftLinePrinter::setupGattDP() {
  BLEClient* cl = _ble->client;
  BLERemoteService* svc = cl->getService(BLEUUID(DP_SERVICE));
  if (!svc) {
    auto* all = cl->getServices();
    if (all) for (auto& kv : *all)
      if (uuidIs(kv.second->getUUID(), "ff00")) { svc = kv.second; break; }
  }
  if (!svc) return false;
  _ble->cmd = svc->getCharacteristic(BLEUUID(DP_WRITE));
  _ble->notify = svc->getCharacteristic(BLEUUID(DP_RESP));
  _ble->flow = svc->getCharacteristic(BLEUUID(DP_FLOW));
  auto* chars = svc->getCharacteristics();
  if (chars && (!_ble->cmd || !_ble->notify || !_ble->flow)) {
    for (auto& kv : *chars) {
      const BLEUUID& u = kv.second->getUUID();
      if (!_ble->cmd && uuidIs(u, "ff02")) _ble->cmd = kv.second;
      if (!_ble->notify && uuidIs(u, "ff01")) _ble->notify = kv.second;
      if (!_ble->flow && uuidIs(u, "ff03")) _ble->flow = kv.second;
    }
    // wie die Hersteller-App: notfalls die erste Characteristic mit "Write without response"
    if (!_ble->cmd)
      for (auto& kv : *chars)
        if (kv.second->canWriteNoResponse()) { _ble->cmd = kv.second; break; }
  }
  if (!_ble->cmd || !_ble->notify) return false;
  _family = CroftPrinterFamily::DP;                        // vor dem Abonnieren: Meldungen kommen sofort
  _ble->data = _ble->cmd;
  if (_ble->notify->canNotify()) _ble->notify->registerForNotify(notifyCb);
  if (_ble->flow && _ble->flow->canNotify()) _ble->flow->registerForNotify(flowCb);
  return true;
}

void CroftLinePrinter::disconnect() {
  if (_ble->client && _ble->client->isConnected()) _ble->client->disconnect();
  _connected = false;
}

#endif

/// Erst MX (AE30), dann DP (FF00) versuchen
bool CroftLinePrinter::setupGatt() {
  _family = CroftPrinterFamily::None;
  _credits = 0;
  _creditMode = false;
  _dpMtu = 0;
  _dpRowCount = 0;
  _dpCreditCap = 0;
  _dpDrop = false;
  _dpStalled = false;
  if (setupGattMX()) return true;
  return setupGattDP();
}

/// Gemeinsamer Teil nach erfolgreichem Verbindungsaufbau
bool CroftLinePrinter::afterConnect() {
#if !CROFT_BLE_V4
  delay(300);                                              // MTU-Aushandlung abwarten (4.x: connect() wartet selbst)
#endif
  if (!setupGatt()) {
    log("kein unterstützter Drucker: weder Service AE30 (MX) noch FF00 (DP) gefunden");
#if CROFT_BLE_V4
    _ble->client.disconnect();
#else
    _ble->client->disconnect();
#endif
    return false;
  }
#if CROFT_BLE_V4
  uint16_t mtu = _ble->client.getMTU();
#else
  // Bluedroid (klassischer ESP32) trägt die ausgehandelte MTU erst ein, wenn die
  // Antwort des Druckers da ist – das kann nach der Dienstsuche noch ausstehen.
  uint16_t mtu = _ble->client->getMTU();
  if (mtu <= 23) {                                         // automatische Anfrage beim Verbinden gescheitert
    bool ok = _ble->client->setMTU(247);                   // erneut anfordern
    delay(1000);                                           // Antwort (ESP_GATTC_CFG_MTU_EVT) abwarten
    mtu = _ble->client->getMTU();
    log("MTU erneut angefordert (%s): %u", ok ? "gesendet" : "Fehler", mtu);
  }
#endif
  _packet = (mtu > 23) ? (uint16_t)(mtu - 3 < 180 ? mtu - 3 : 180) : 20;
  _connected = true;
  _paused = false;
  _inJob = false;
  if (_family == CroftPrinterFamily::DP) {
    // Der Drucker meldet nach dem Abonnieren von FF03 Credits und Paketgröße
    uint32_t t0 = millis();
    while (!_creditMode && millis() - t0 < 2000) delay(10);
    if (_dpMtu >= 20 && _dpMtu < _packet) _packet = _dpMtu;
    if (_creditMode) log("DP-Drucker: %d Credits, Paketgröße %u", _credits.load(), _dpMtu);
    else log("DP-Drucker: keine Credit-Meldung – sende ohne Credit-Flusskontrolle");
  }
  log("verbunden (%s), MTU %u, Paket %u Byte",
      _family == CroftPrinterFamily::DP ? "DP-Protokoll" : "MX-Protokoll", mtu, _packet);
  requestState();
  return true;
}

void CroftLinePrinter::_onDisconnect() {
  _connected = false;
  _paused = false;
  _inJob = false;
  _bufLen = 0;
  _dpRowCount = 0;
  _creditMode = false;
  _credits = 0;
}

void CroftLinePrinter::_onFlow(const uint8_t* d, size_t n) {
  if (n == 2 && d[0] == 0x01) {                            // 01 NN: NN neue Credits
    // nie mehr ansammeln, als der Drucker je auf einmal vergeben hat (Schutz vor
    // doppelt gemeldeten Freigaben, sonst läuft der Puffer des Druckers über)
    if (d[1] > _dpCreditCap) _dpCreditCap = d[1];
    int old = _credits.load();
    while (!_credits.compare_exchange_weak(old, min(old + (int)d[1], _dpCreditCap))) {}
    _creditMode = true;
  } else if (n == 3 && d[0] == 0x02) {                     // 02 LO HI: Paketgröße des Druckers
    _dpMtu = (uint16_t)(d[1] | (d[2] << 8));
  }
}

void CroftLinePrinter::dumpNotes() {
  while (_noteTail != _noteHead) {
    uint8_t i = _noteTail;
    char hex[NOTE_MAX * 3 + 1];
    size_t p = 0;
    for (uint8_t k = 0; k < _noteLen[i]; k++) p += snprintf(hex + p, sizeof hex - p, "%02X ", _note[i][k]);
    hex[p] = 0;
    log("Meldung: %s", hex);
    _noteTail = (uint8_t)((i + 1) % NOTE_SLOTS);
  }
  if (_noteLost) { log("(%u Meldungen nicht protokolliert)", _noteLost); _noteLost = 0; }
}

void CroftLinePrinter::_onNotify(const uint8_t* d, size_t n) {
  if (_dbg) {                                              // nur puffern – Ausgabe in dumpNotes()
    uint8_t h = _noteHead, next = (uint8_t)((h + 1) % NOTE_SLOTS);
    if (next != _noteTail) {
      uint8_t len = n < NOTE_MAX ? (uint8_t)n : NOTE_MAX;
      memcpy(_note[h], d, len);
      _noteLen[h] = len;
      _noteHead = next;
    } else {
      _noteLost = (uint16_t)(_noteLost + 1);
    }
  }
  if (_family == CroftPrinterFamily::DP) {
    // 1 Byte Status (Bit 7 nie gesetzt); AA bzw. "OK" = Auftrag fertig
    if (n == 1 && !(d[0] & 0x80)) {
      uint8_t b = d[0];
      if (b & 0x04)      _state = CroftPrinterState::NoPaper;
      else if (b & 0x02) _state = CroftPrinterState::CoverOpen;
      else if (b & 0x50) _state = CroftPrinterState::Overheat;
      else if (b & 0x08) _state = CroftPrinterState::LowBattery;
      else if (b & 0x01) _state = CroftPrinterState::Busy;
      else               _state = CroftPrinterState::Ok;
    }
    return;
  }
  if (same(d, n, P1, sizeof P1) || same(d, n, P2, sizeof P2) || same(d, n, P3, sizeof P3)) { _paused = true;  return; }
  if (same(d, n, R1, sizeof R1) || same(d, n, R2, sizeof R2) || same(d, n, R3, sizeof R3)) { _paused = false; return; }
  if (n >= 8 && d[0] == 0x51 && d[1] == 0x78) {
    if (d[2] == CMD_STATE) {
      switch (d[6]) {
        case 0x00: _state = CroftPrinterState::Ok; break;
        case 0x01: case 0x09: _state = CroftPrinterState::NoPaper; break;
        case 0x04: case 0xD2: _state = CroftPrinterState::Overheat; break;
        case 0x08: _state = CroftPrinterState::LowBattery; break;
        case 0x80: _state = CroftPrinterState::Busy; break;
        default:   _state = CroftPrinterState::Unknown;
      }
    } else if (d[2] == 0xD3 && d[6] < 0xFE) {             // Kopftemperatur
      _temp = d[6];
      _tempMs = millis();
    }
  }
}

int CroftLinePrinter::temperature() const {
  if (_temp < 0 || millis() - _tempMs > 180000UL) return -1;  // älter als 3 min = unbekannt
  return _temp;
}

// ---------------------------------------------------------------------------
//  Senden
// ---------------------------------------------------------------------------

void CroftLinePrinter::writePacket(const uint8_t* data, size_t len) {
  if (!isConnected() || !_ble->data) return;
  if (_family == CroftPrinterFamily::DP && (_dpDrop || _dpStalled)) return;
  uint32_t t0 = millis();
  while (_paused && isConnected()) {                       // Drucker-Puffer voll
    if (millis() - t0 > 15000) { log("Flusskontrolle: Timeout"); _paused = false; break; }
    delay(5);
  }
  if (_creditMode) {                                       // DP: jedes Paket kostet einen Credit
    while (_credits.load() <= 0 && isConnected()) {
      if (millis() - t0 > 30000) {
        // Der Drucker nimmt nichts mehr an (z. B. Papier mitten im Bild ausgegangen).
        // Weitersenden würde als Bilddaten gedruckt -> bis zum Neuverbinden nichts mehr senden.
        log("DP: keine Credits (Timeout) – Drucker hängt; bitte aus-/einschalten und neu verbinden");
        _dpStalled = true;
        _state = CroftPrinterState::Busy;
        return;
      }
      delay(2);
    }
    _credits--;
  }
#if CROFT_BLE_V4
  _ble->data.writeValue(data, len, false);                 // write without response
#else
  _ble->data->writeValue(const_cast<uint8_t*>(data), len, false);
#endif
  if (_intervalMs) delay(_intervalMs);
}

void CroftLinePrinter::sendBytes(const uint8_t* data, size_t len) {
  while (len) {
    size_t n = min((size_t)(_packet - _bufLen), len);
    memcpy(_buf + _bufLen, data, n);
    _bufLen += n; data += n; len -= n;
    if (_bufLen >= _packet) { writePacket(_buf, _bufLen); _bufLen = 0; }
  }
}

void CroftLinePrinter::flushPackets() {
  dpFlushRows();
  if (_bufLen) { writePacket(_buf, _bufLen); _bufLen = 0; }
}

// Eine Pixelzeile (48 Byte, Bit 0 = linkes Pixel) an den Drucker
void CroftLinePrinter::emitRow(const uint8_t* row) {
  if (_dbg) {                                              // zu dunkle Zeilen zählen (nur mit Debug)
    int dots = 0;
    for (uint8_t i = 0; i < CROFT_ROW_BYTES; i++) dots += __builtin_popcount(row[i]);
    if (dots > CROFT_DENSE_ROW_DOTS && _denseRows < 0xFFFF) _denseRows++;
  }
  if (_family != CroftPrinterFamily::DP) {
    sendFrame(CMD_ROW, row, CROFT_ROW_BYTES);
    return;
  }
  // DP: Zeilen sammeln und als Rasterblock "GS v 0" senden
  if (!_dpRows) {
    _dpRows = (uint8_t*)malloc(DP_MAX_ROWS * CROFT_ROW_BYTES);
    if (!_dpRows) return;
  }
  uint8_t* dst = _dpRows + (size_t)_dpRowCount * CROFT_ROW_BYTES;
  for (uint8_t i = 0; i < CROFT_ROW_BYTES; i++) dst[i] = rev8(row[i]);
  if (++_dpRowCount >= (dpUseZlib() ? DP_MAX_ROWS : DP_RAW_ROWS)) dpFlushRows();
}

static uint32_t adler32(const uint8_t* p, size_t n) {
  uint32_t a = 1, b = 0;
  while (n--) { a = (a + *p++) % 65521; b = (b + a) % 65521; }
  return (b << 16) | a;
}

bool CroftLinePrinter::dpUseZlib() const {
  if (_set.dpCompress >= 0) return _set.dpCompress != 0;
  // automatisch wie die Hersteller-App (Modelle mit setCompress(true), Auszug)
  String n = _name; n.toUpperCase();
  return n.startsWith("DP_L1S") || n.startsWith("DP_L81H") || n.startsWith("DP_Y50_") ||
         n.startsWith("DP_A3") || n.startsWith("DP_A4") || n.startsWith("DP_D80") ||
         n.startsWith("DP_A80H") || n.startsWith("DP_A81H");
}

void CroftLinePrinter::dpFlushRows() {
  if (_family != CroftPrinterFamily::DP || _dpRowCount == 0) return;
  uint8_t n = _dpRowCount;
  _dpRowCount = 0;
  size_t len = (size_t)n * CROFT_ROW_BYTES;                // max. 128 * 48 = 6144 Byte
  if (!dpUseZlib()) {
    const uint8_t head[8] = { 0x1D, 0x76, 0x30, 0x00, CROFT_ROW_BYTES, 0x00, n, 0x00 };
    sendBytes(head, sizeof head);
    sendBytes(_dpRows, len);
    return;
  }
  // Bild im zlib-Format, wie es die App für DP_L1S & Co. sendet:
  //   1F 10 wH wL hH hL | Länge (4 Byte, Big Endian) | zlib-Strom
  // Der zlib-Strom enthält einen einzigen "stored"-Block (Daten unverändert) –
  // jeder zlib-Decoder versteht das, und der ESP32 braucht dafür weder Rechenzeit
  // noch zusätzlichen Speicher.
  uint32_t zlen = 2 + 5 + (uint32_t)len + 4;
  const uint8_t head[10] = { 0x1F, 0x10, 0x00, CROFT_ROW_BYTES, 0x00, n,
                             (uint8_t)(zlen >> 24), (uint8_t)(zlen >> 16), (uint8_t)(zlen >> 8), (uint8_t)zlen };
  sendBytes(head, sizeof head);
  const uint8_t zhead[2] = { 0x28, 0x15 };                 // CMF: Deflate, Fenster 2^10 (wie die App); FLG: Prüfung
  sendBytes(zhead, sizeof zhead);
  const uint8_t blk[5] = { 0x01,                           // letzter Block, Typ "stored"
                           (uint8_t)(len & 0xFF), (uint8_t)(len >> 8),
                           (uint8_t)(~len & 0xFF), (uint8_t)((~len >> 8) & 0xFF) };
  sendBytes(blk, sizeof blk);
  sendBytes(_dpRows, len);
  uint32_t ad = adler32(_dpRows, len);
  const uint8_t tail[4] = { (uint8_t)(ad >> 24), (uint8_t)(ad >> 16), (uint8_t)(ad >> 8), (uint8_t)ad };
  sendBytes(tail, sizeof tail);
}

void CroftLinePrinter::dpFeed(uint16_t rows) {
  dpFlushRows();
  while (rows) {                                           // ESC J n, n max. 255
    uint8_t n = rows > 255 ? 255 : (uint8_t)rows;
    const uint8_t f[3] = { 0x1B, 0x4A, n };
    sendBytes(f, 3);
    rows -= n;
  }
}

void CroftLinePrinter::sendFrame(uint8_t cmd, const uint8_t* data, uint16_t len) {
  uint8_t head[6] = { 0x51, 0x78, cmd, 0x00, (uint8_t)(len & 0xFF), (uint8_t)(len >> 8) };
  uint8_t tail[2] = { crc8(data, len), 0xFF };
  sendBytes(head, 6);
  sendBytes(data, len);
  sendBytes(tail, 2);
}

void CroftLinePrinter::requestState() {
  if (!isConnected()) return;
  if (_family == CroftPrinterFamily::DP) {
    writePacket(DP_STATUS, sizeof DP_STATUS);              // Antwort: 1 Byte auf FF01
    return;
  }
  uint8_t z = 0;
  uint8_t f[9] = { 0x51, 0x78, CMD_STATE, 0, 1, 0, z, crc8(&z, 1), 0xFF };
#if CROFT_BLE_V4
  _ble->cmd.writeValue(f, sizeof f, false);
#else
  _ble->cmd->writeValue(f, sizeof f, false);
#endif
}

void CroftLinePrinter::beginJob() {
  if (_inJob || !isConnected()) return;
  if (_family == CroftPrinterFamily::DP) {
    if (_dpStalled) {
      log("DP: Drucker hängt noch vom letzten Auftrag – bitte aus-/einschalten und neu verbinden");
      return;
    }
    // Papier da, Deckel zu? Status abfragen (Antwort: 1 Byte auf FF01)
    _dpDrop = false;
    _state = CroftPrinterState::Unknown;
    requestState();
    for (uint32_t t0 = millis(); _state == CroftPrinterState::Unknown && millis() - t0 < 600; ) delay(5);
    if (_state == CroftPrinterState::NoPaper || _state == CroftPrinterState::CoverOpen) {
      log(_state == CroftPrinterState::NoPaper ? "DP: kein Papier – Druck verworfen"
                                               : "DP: Deckel offen – Druck verworfen");
      _dpDrop = true;                                      // alles bis zum Auftragsende verwerfen
      _inJob = true;
      return;
    }
    // wie die Hersteller-App: (Dichte), aktivieren, mit 12 Nullbytes aufwecken
    if (_set.dpDensity <= 2) {
      const uint8_t dens[5] = { 0x10, 0xFF, 0x10, 0x00, _set.dpDensity };
      sendBytes(dens, sizeof dens);
    }
    sendBytes(DP_ENABLE, sizeof DP_ENABLE);
    static const uint8_t wake[12] = { 0 };
    sendBytes(wake, sizeof wake);
    _inJob = true;
    return;
  }
  uint16_t energy = _set.energy;
  int t = temperature();
  if (_autoTemp && t >= 0 && energy) {
    uint16_t e2 = compensateEnergy(energy, t);
    if (e2 != energy) log("Kopf %d °C: Energie %u -> %u", t, energy, e2);
    energy = e2;
  }
  // Reihenfolge wie die Hersteller-App
  if (_set.density) { uint8_t d[2] = { 0x01, _set.density }; sendFrame(CMD_DENSITY, d, 2); }
  uint8_t zero = 0;
  sendFrame(CMD_STATE, &zero, 1);
  uint8_t q = (uint8_t)(0x30 + constrain(_set.quality, 1, 5));
  sendFrame(CMD_QUALITY, &q, 1);
  sendFrame(CMD_LATTICE, LATTICE_START, sizeof LATTICE_START);
  if (energy) { uint8_t e[2] = { (uint8_t)(energy & 0xFF), (uint8_t)(energy >> 8) }; sendFrame(CMD_ENERGY, e, 2); }
  sendFrame(CMD_MODE, &zero, 1);                           // Bildmodus
  sendFrame(CMD_SPEED, &_set.speed, 1);
  _inJob = true;
}

void CroftLinePrinter::endJob(uint16_t feedRows) {
  flushLine();
  if (_denseRows) {
    log("%u Pixelzeilen mit mehr als %d schwarzen Punkten – kommen grau (Grenze des Druckers, "
        "schwarze Flächen höchstens %d Punkte breit)", _denseRows, CROFT_DENSE_ROW_DOTS, CROFT_SAFE_BLACK_DOTS);
    _denseRows = 0;
  }
  if (!_inJob || !isConnected()) { _inJob = false; return; }
  if (_family == CroftPrinterFamily::DP) {
    dpFeed(feedRows);
    sendBytes(DP_STOP, sizeof DP_STOP);                    // Drucker antwortet nach dem Druck mit AA/"OK"
    flushPackets();
    _inJob = false;
    dumpNotes();
    return;
  }
  sendFrame(CMD_SPEED, &_set.speed, 1);
  if (feedRows) { uint8_t f[2] = { (uint8_t)(feedRows & 0xFF), (uint8_t)(feedRows >> 8) }; sendFrame(CMD_FEED, f, 2); }
  sendFrame(CMD_LATTICE, LATTICE_END, sizeof LATTICE_END);
  uint8_t zero = 0;
  sendFrame(CMD_STATE, &zero, 1);
  sendFrame(CMD_STATE, &zero, 1);
  flushPackets();
  _inJob = false;
  dumpNotes();
}

void CroftLinePrinter::flush() { endJob(_set.endFeed); }

void CroftLinePrinter::loop() {
  dumpNotes();
  if (!_inJob && _lineLen == 0) return;
  if (millis() - _lastActivity < _autoFlushMs) return;
  endJob(_set.endFeed);
}

void CroftLinePrinter::rowSink(const uint8_t* row, void* ctx) {
  static_cast<CroftLinePrinter*>(ctx)->emitRow(row);
}

void CroftLinePrinter::printRow(const uint8_t row[CROFT_ROW_BYTES]) {
  if (!isConnected()) return;
  flushLine();
  beginJob();
  emitRow(row);
  _lastActivity = millis();
}

void CroftLinePrinter::feed(uint16_t rows) {
  if (!isConnected() || !rows) return;
  flushLine();
  beginJob();
  if (_family == CroftPrinterFamily::DP) {
    dpFeed(rows);
  } else {
    uint8_t f[2] = { (uint8_t)(rows & 0xFF), (uint8_t)(rows >> 8) };
    sendFrame(CMD_FEED, f, 2);
  }
  flushPackets();
  _lastActivity = millis();
}

// ---------------------------------------------------------------------------
//  Text
// ---------------------------------------------------------------------------

void CroftLinePrinter::flushLine() {
  if (_lineLen == 0) return;
  size_t n = _lineLen;
  _lineLen = 0;
  if (!isConnected()) return;
  beginJob();
  _r.renderLine(_line, n, rowSink, this);
  flushPackets();                                          // Zeile sofort drucken
  _lastActivity = millis();
}

size_t CroftLinePrinter::write(uint8_t c) {
  _lastActivity = millis();
  if (c == '\r') return 1;
  if (c == '\n') {
    if (_lineLen == 0) {                                   // Leerzeile
      if (isConnected()) {
        beginJob();
        _r.renderLine("", 0, rowSink, this);
        flushPackets();
      }
      return 1;
    }
    flushLine();
    return 1;
  }
  if (_lineLen >= sizeof(_line)) flushLine();
  _line[_lineLen++] = (char)c;
  return 1;
}

size_t CroftLinePrinter::write(const uint8_t* buf, size_t len) {
  for (size_t i = 0; i < len; i++) write(buf[i]);
  return len;
}

void CroftLinePrinter::resetStyle() {
  flushLine();
  _r.setBold(false);
  _r.setInverse(false);
  _r.setUnderline(false);
  _r.setHeightScale(1);
  _r.setAlign(CroftAlign::Left);
}

void CroftLinePrinter::separator(char c) {
  flushLine();
  char b[97];
  uint8_t n = _r.charsPerLine();
  if (n > 96) n = 96;
  memset(b, c, n);
  b[n] = 0;
  println(b);
}

void CroftLinePrinter::rule(uint8_t thickness) {
  if (!isConnected()) return;
  flushLine();
  beginJob();
  uint8_t row[CROFT_ROW_BYTES];
  memset(row, 0, sizeof row);
  emitRow(row);                                            // etwas Abstand oben
  int w = _r.charsPerLine() * _r.cellWidth();
  if (w > CROFT_SAFE_BLACK_DOTS) w = CROFT_SAFE_BLACK_DOTS;  // breiter druckt der Drucker nur grau
  int x0 = (CROFT_PRINT_WIDTH - w) / 2;
  for (int x = x0; x < x0 + w; x++) row[x >> 3] |= (uint8_t)(1u << (x & 7));
  for (uint8_t i = 0; i < thickness; i++) emitRow(row);
  memset(row, 0, sizeof row);
  emitRow(row);
  flushPackets();
  _lastActivity = millis();
}

static size_t utf8Len(const char* s) {
  size_t n = 0;
  for (; *s; s++) if (((uint8_t)*s & 0xC0) != 0x80) n++;
  return n;
}

void CroftLinePrinter::leftRight(const char* left, const char* right, char fill) {
  flushLine();
  size_t nl = utf8Len(left), nr = utf8Len(right), cpl = _r.charsPerLine();
  if (nl + nr + 2 > cpl) {                                 // passt nicht: zwei Zeilen
    println(left);
    CroftAlign a = _r.align();
    _r.setAlign(CroftAlign::Right);
    println(right);
    _r.setAlign(a);
    return;
  }
  print(left);
  print(' ');
  for (size_t i = nl + 1; i < cpl - nr - 1; i++) print(fill);
  print(' ');
  println(right);
}
