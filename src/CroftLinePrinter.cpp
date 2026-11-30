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
}

// ---------------------------------------------------------------------------
//  BLE-Objekte je nach API
// ---------------------------------------------------------------------------
#if CROFT_BLE_V4

struct CroftLinePrinter::Ble {
  BLEClient client;                       // leere Handles = nicht vorhanden
  BLERemoteCharacteristic cmd, data, notify;
  BLEAdvertisedDevice found;
  volatile bool haveFound = false;
};

#else

struct CroftLinePrinter::Ble {
  BLEClient* client = nullptr;
  BLERemoteCharacteristic* cmd = nullptr;     // AE01 Befehle
  BLERemoteCharacteristic* data = nullptr;    // Druckdaten (AE01, bei MXW-Modellen AE03)
  BLERemoteCharacteristic* notify = nullptr;  // AE02 Meldungen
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
  return hasService || name.startsWith("MX");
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

bool CroftLinePrinter::setupGatt() {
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
  // Hersteller-App: Druckdaten bei MXW-Modellen über AE03, sonst AE01
  String n = _name; n.toUpperCase();
  _ble->data = (ae03 && n.startsWith("MXW")) ? ae03 : _ble->cmd;
  if (_ble->notify && _ble->notify.canNotify())
    _ble->notify.subscribe(BLESubscription::Notify,
      [this](BLERemoteCharacteristic&, const uint8_t* d, size_t len, BLESubscription) { _onNotify(d, len); });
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

bool CroftLinePrinter::setupGatt() {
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
  // Hersteller-App: Druckdaten bei MXW-Modellen über AE03, sonst AE01
  String n = _name; n.toUpperCase();
  _ble->data = (ae03 && n.startsWith("MXW")) ? ae03 : _ble->cmd;
  if (_ble->notify && _ble->notify->canNotify()) _ble->notify->registerForNotify(notifyCb);
  return true;
}

void CroftLinePrinter::disconnect() {
  if (_ble->client && _ble->client->isConnected()) _ble->client->disconnect();
  _connected = false;
}

#endif

/// Gemeinsamer Teil nach erfolgreichem Verbindungsaufbau
bool CroftLinePrinter::afterConnect() {
#if !CROFT_BLE_V4
  delay(300);                                              // MTU-Aushandlung abwarten (4.x: connect() wartet selbst)
#endif
  if (!setupGatt()) {
    log("Service AE30 / Characteristic AE01 nicht gefunden");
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
  log("verbunden, MTU %u, Paket %u Byte", mtu, _packet);
  requestState();
  return true;
}

void CroftLinePrinter::_onDisconnect() {
  _connected = false;
  _paused = false;
  _inJob = false;
  _bufLen = 0;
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
  uint32_t t0 = millis();
  while (_paused && isConnected()) {                       // Drucker-Puffer voll
    if (millis() - t0 > 15000) { log("Flusskontrolle: Timeout"); _paused = false; break; }
    delay(5);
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
  if (_bufLen) { writePacket(_buf, _bufLen); _bufLen = 0; }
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
  if (!_inJob || !isConnected()) { _inJob = false; return; }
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
  static_cast<CroftLinePrinter*>(ctx)->sendFrame(CMD_ROW, row, CROFT_ROW_BYTES);
}

void CroftLinePrinter::printRow(const uint8_t row[CROFT_ROW_BYTES]) {
  if (!isConnected()) return;
  flushLine();
  beginJob();
  sendFrame(CMD_ROW, row, CROFT_ROW_BYTES);
  _lastActivity = millis();
}

void CroftLinePrinter::feed(uint16_t rows) {
  if (!isConnected() || !rows) return;
  flushLine();
  beginJob();
  uint8_t f[2] = { (uint8_t)(rows & 0xFF), (uint8_t)(rows >> 8) };
  sendFrame(CMD_FEED, f, 2);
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
  sendFrame(CMD_ROW, row, CROFT_ROW_BYTES);                // etwas Abstand oben
  int w = _r.charsPerLine() * _r.cellWidth();
  int x0 = (CROFT_PRINT_WIDTH - w) / 2;
  for (int x = x0; x < x0 + w; x++) row[x >> 3] |= (uint8_t)(1u << (x & 7));
  for (uint8_t i = 0; i < thickness; i++) sendFrame(CMD_ROW, row, CROFT_ROW_BYTES);
  memset(row, 0, sizeof row);
  sendFrame(CMD_ROW, row, CROFT_ROW_BYTES);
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
