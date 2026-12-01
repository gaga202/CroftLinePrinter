#include "IppServer.h"
#include "PwgRaster.h"
#include <ESPmDNS.h>
#include <mdns.h>
#include <vector>
#include <stdarg.h>

// ---------------------------------------------------------------------------
//  IPP-Kennungen
// ---------------------------------------------------------------------------
enum : uint16_t {
  OP_PRINT_JOB = 0x0002, OP_VALIDATE_JOB = 0x0004, OP_CREATE_JOB = 0x0005,
  OP_SEND_DOCUMENT = 0x0006, OP_CANCEL_JOB = 0x0008, OP_GET_JOB_ATTRIBUTES = 0x0009,
  OP_GET_JOBS = 0x000A, OP_GET_PRINTER_ATTRIBUTES = 0x000B,
};
enum : uint16_t {
  ST_OK = 0x0000, ST_BAD_REQUEST = 0x0400, ST_NOT_FOUND = 0x0406,
  ST_NOT_POSSIBLE = 0x0404, ST_FORMAT_NOT_SUPPORTED = 0x040A,
  ST_INTERNAL = 0x0500, ST_OP_NOT_SUPPORTED = 0x0501, ST_UNAVAILABLE = 0x0502,
};
enum : uint8_t {
  G_OPERATION = 0x01, G_JOB = 0x02, G_END = 0x03, G_PRINTER = 0x04,
  T_INTEGER = 0x21, T_BOOLEAN = 0x22, T_ENUM = 0x23, T_RESOLUTION = 0x32,
  T_RANGE = 0x33, T_BEGIN_COL = 0x34, T_END_COL = 0x37, T_TEXT = 0x41,
  T_NAME = 0x42, T_KEYWORD = 0x44, T_URI = 0x45, T_CHARSET = 0x47,
  T_LANGUAGE = 0x48, T_MIME = 0x49, T_MEMBER = 0x4A,
};

static const int MEDIA_W = 4800;   // 48 mm Druckbreite in 1/100 mm (384 Pixel bei 203 dpi)
// Papierformate: Breite immer 48 mm, Länge = Obergrenze einer Seite
// (Weißraum am Seitenende wird nicht gedruckt, lange Seiten kosten nichts).
static const struct { const char* name; int length; } MEDIA[] = {
  { "om_croft-note_48x50mm",      5000 },
  { "om_croft-photo-3x4_48x64mm", 6400 },  // Foto 3:4
  { "om_croft-photo-2x3_48x72mm", 7200 },  // Foto 2:3 (10x15, 9x13)
  { "om_croft-receipt_48x80mm",   8000 },
  { "om_croft-receipt_48x100mm", 10000 },
  { "om_croft-receipt_48x150mm", 15000 },
  { "om_croft-a5_48x210mm",      21000 },
  { "om_croft-a4_48x297mm",      29700 },  // Standard
  { "om_croft-list_48x500mm",    50000 },
  { "om_croft-list_48x1000mm",  100000 },
};
static const int MEDIA_DEFAULT = 7;
// freie Länge (benutzerdefiniertes Format)
static const int CUSTOM_MIN = 2500, CUSTOM_MAX = 200000;   // 25 mm .. 2 m

// ---------------------------------------------------------------------------
//  IPP-Antwort zusammensetzen
// ---------------------------------------------------------------------------
struct IppOut {
  std::vector<uint8_t> b;
  void u8(uint8_t v) { b.push_back(v); }
  void u16(uint16_t v) { u8(v >> 8); u8(v & 0xFF); }
  void u32(uint32_t v) { u16(v >> 16); u16(v & 0xFFFF); }
  void raw(const void* p, size_t n) { const uint8_t* c = (const uint8_t*)p; b.insert(b.end(), c, c + n); }

  void attr(uint8_t tag, const char* name, const void* v, uint16_t n) {
    u8(tag);
    uint16_t l = (uint16_t)strlen(name);
    u16(l); raw(name, l);
    u16(n); if (n) raw(v, n);
  }
  void str(uint8_t tag, const char* name, const char* v) { attr(tag, name, v, (uint16_t)strlen(v)); }
  void str(uint8_t tag, const char* name, const String& v) { attr(tag, name, v.c_str(), (uint16_t)v.length()); }
  void strs(uint8_t tag, const char* name, std::initializer_list<const char*> l) {
    const char* n = name;
    for (const char* s : l) { str(tag, n, s); n = ""; }   // weitere Werte ohne Namen
  }
  void integer(const char* name, int32_t v, uint8_t tag = T_INTEGER) {
    uint8_t d[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    attr(tag, name, d, 4);
  }
  void enm(const char* name, int32_t v) { integer(name, v, T_ENUM); }
  void enums(const char* name, std::initializer_list<int32_t> l) {
    const char* n = name;
    for (int32_t v : l) { enm(n, v); n = ""; }
  }
  void boolean(const char* name, bool v) { uint8_t d = v ? 1 : 0; attr(T_BOOLEAN, name, &d, 1); }
  void range(const char* name, int32_t lo, int32_t hi) {
    uint8_t d[8] = { (uint8_t)(lo >> 24), (uint8_t)(lo >> 16), (uint8_t)(lo >> 8), (uint8_t)lo,
                     (uint8_t)(hi >> 24), (uint8_t)(hi >> 16), (uint8_t)(hi >> 8), (uint8_t)hi };
    attr(T_RANGE, name, d, 8);
  }
  void resolution(const char* name, int32_t dpi) {
    uint8_t d[9] = { 0, 0, (uint8_t)(dpi >> 8), (uint8_t)dpi, 0, 0, (uint8_t)(dpi >> 8), (uint8_t)dpi, 3 };
    attr(T_RESOLUTION, name, d, 9);
  }
  void beginCol(const char* name) { attr(T_BEGIN_COL, name, nullptr, 0); }
  void member(const char* m) { attr(T_MEMBER, "", m, (uint16_t)strlen(m)); }
  void endCol() { attr(T_END_COL, "", nullptr, 0); }

  void mediaCol(const char* name, int length) {
    beginCol(name);
    member("media-size");
    beginCol("");
    member("x-dimension"); integer("", MEDIA_W);
    member("y-dimension"); integer("", length);
    endCol();
    member("media-top-margin");    integer("", 0);
    member("media-bottom-margin"); integer("", 0);
    member("media-left-margin");   integer("", 0);
    member("media-right-margin");  integer("", 0);
    endCol();
  }
};

// ---------------------------------------------------------------------------
//  Gepuffertes Lesen vom Netz (Kopfzeilen, Content-Length oder chunked)
// ---------------------------------------------------------------------------
class NetIn : public ByteSource {
public:
  using ByteSource::read;
  explicit NetIn(WiFiClient& c) : _c(c) {}

  int raw() {
    if (_pos < _len) return _buf[_pos++];
    uint32_t t = millis();
    while (true) {
      int a = _c.available();
      if (a > 0) {
        int n = _c.read(_buf, a < (int)sizeof _buf ? a : (int)sizeof _buf);
        if (n > 0) { _len = (size_t)n; _pos = 0; return _buf[_pos++]; }
      }
      if (!_c.connected()) return -1;
      if (millis() - t > 30000) return -1;   // 30 s ohne Daten
      delay(1);
    }
  }

  bool line(String& s, size_t max = 2048) {
    s = "";
    while (s.length() < max) {
      int c = raw();
      if (c < 0) return false;
      if (c == '\n') { if (s.endsWith("\r")) s.remove(s.length() - 1); return true; }
      s += (char)c;
    }
    return false;
  }

  /// Körper: len >= 0 Content-Length, -1 bis Verbindungsende
  void beginBody(bool chunked, int32_t len) {
    _chunked = chunked; _left = chunked ? 0 : len; _eof = (!chunked && len == 0);
  }

  int read() override {
    if (_eof) return -1;
    if (_chunked) {
      if (_left == 0) {
        String s;
        if (!line(s)) { _eof = true; return -1; }
        long n = strtol(s.c_str(), nullptr, 16);
        if (n <= 0) { while (line(s) && s.length()) {} _eof = true; return -1; }
        _left = n;
      }
      int b = raw();
      if (b < 0) { _eof = true; return -1; }
      if (--_left == 0) { raw(); raw(); }    // CRLF nach dem Block
      return b;
    }
    if (_left == 0) { _eof = true; return -1; }
    int b = raw();
    if (b < 0) { _eof = true; return -1; }
    if (_left > 0) _left--;
    return b;
  }

  void drain(uint32_t maxMs = 20000) {
    uint32_t t = millis();
    while (read() >= 0 && millis() - t < maxMs) {}
  }

private:
  WiFiClient& _c;
  uint8_t _buf[1460];
  size_t _pos = 0, _len = 0;
  bool _chunked = false, _eof = false;
  int32_t _left = 0;
};

/// Liefert zuerst einige schon gelesene Bytes, dann den Rest der Quelle
class PrefixSource : public ByteSource {
public:
  using ByteSource::read;
  PrefixSource(const uint8_t* p, size_t n, ByteSource& rest) : _p(p), _n(n), _rest(rest) {}
  int read() override { return _i < _n ? _p[_i++] : _rest.read(); }
private:
  const uint8_t* _p; size_t _n, _i = 0; ByteSource& _rest;
};

// ---------------------------------------------------------------------------
//  IPP-Anfrage lesen (nur was gebraucht wird; Rest wird übersprungen)
// ---------------------------------------------------------------------------
struct IppReq {
  uint8_t major = 2, minor = 0;
  uint16_t op = 0;
  uint32_t id = 0;
  String format, jobName, user;
  int32_t jobId = -1;
};

static bool readU16(ByteSource& in, uint16_t& v) {
  int a = in.read(), b = in.read();
  if (a < 0 || b < 0) return false;
  v = (uint16_t)(a << 8 | b); return true;
}

static bool parseIpp(ByteSource& in, IppReq& r) {
  uint8_t h[8];
  if (in.read(h, 8) != 8) return false;
  r.major = h[0]; r.minor = h[1];
  r.op = (uint16_t)(h[2] << 8 | h[3]);
  r.id = (uint32_t)h[4] << 24 | (uint32_t)h[5] << 16 | (uint32_t)h[6] << 8 | h[7];
  uint8_t group = 0;
  String name;
  while (true) {
    int tag = in.read();
    if (tag < 0) return false;
    if (tag == G_END) return true;
    if (tag < 0x10) { group = (uint8_t)tag; continue; }
    uint16_t nl, vl;
    if (!readU16(in, nl)) return false;
    if (nl) {
      name = "";
      for (uint16_t i = 0; i < nl; i++) { int c = in.read(); if (c < 0) return false; if (name.length() < 64) name += (char)c; }
    }
    if (!readU16(in, vl)) return false;
    String val;
    uint8_t num[4] = { 0, 0, 0, 0 };
    for (uint16_t i = 0; i < vl; i++) {
      int c = in.read(); if (c < 0) return false;
      if (val.length() < 128) val += (char)c;
      if (i < 4) num[i] = (uint8_t)c;
    }
    if (group != G_OPERATION || nl == 0) continue;
    if (name == "document-format") r.format = val;
    else if (name == "job-name") r.jobName = val;
    else if (name == "requesting-user-name") r.user = val;
    else if (name == "job-id" && vl == 4)
      r.jobId = (int32_t)((uint32_t)num[0] << 24 | (uint32_t)num[1] << 16 | (uint32_t)num[2] << 8 | num[3]);
  }
}

static const char* opName(uint16_t op) {
  switch (op) {
    case OP_PRINT_JOB: return "Print-Job";
    case OP_VALIDATE_JOB: return "Validate-Job";
    case OP_CREATE_JOB: return "Create-Job";
    case OP_SEND_DOCUMENT: return "Send-Document";
    case OP_CANCEL_JOB: return "Cancel-Job";
    case OP_GET_JOB_ATTRIBUTES: return "Get-Job-Attributes";
    case OP_GET_JOBS: return "Get-Jobs";
    case OP_GET_PRINTER_ATTRIBUTES: return "Get-Printer-Attributes";
    default: return "?";
  }
}

// ---------------------------------------------------------------------------
//  IppServer
// ---------------------------------------------------------------------------
void IppServer::log(const char* fmt, ...) {
  if (!_log) return;
  char b[160];
  va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
  _log->println(b);
}

void IppServer::begin(const char* hostName, const char* name) {
  _host = hostName;
  _name = name;
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char u[64];
  snprintf(u, sizeof u, "urn:uuid:43524f46-5450-4950-8000-%02x%02x%02x%02x%02x%02x",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  _uuid = u;

  _server.begin();
  if (MDNS.begin(hostName)) {
    MDNS.setInstanceName(name);
    MDNS.addService("ipp", "tcp", 631);
    MDNS.addServiceTxt("ipp", "tcp", "txtvers", "1");
    MDNS.addServiceTxt("ipp", "tcp", "qtotal", "1");
    MDNS.addServiceTxt("ipp", "tcp", "rp", "ipp/print");
    MDNS.addServiceTxt("ipp", "tcp", "ty", name);
    MDNS.addServiceTxt("ipp", "tcp", "product", ("(" + _name + ")").c_str());
    MDNS.addServiceTxt("ipp", "tcp", "pdl", "application/octet-stream,image/pwg-raster,text/plain");
    MDNS.addServiceTxt("ipp", "tcp", "Color", "F");
    MDNS.addServiceTxt("ipp", "tcp", "Duplex", "F");
    MDNS.addServiceTxt("ipp", "tcp", "kind", "receipt,roll");
    MDNS.addServiceTxt("ipp", "tcp", "UUID", _uuid.c_str() + 9);
    MDNS.addServiceTxt("ipp", "tcp", "note", "");
    MDNS.addServiceTxt("ipp", "tcp", "adminurl", ("http://" + _host + ".local:631/").c_str());
    // IPP Everywhere: Untertyp _print._sub._ipp._tcp
    mdns_service_subtype_add_for_host(nullptr, "_ipp", "_tcp", nullptr, "_print");
  }
  log("IPP: ipp://%s.local:631/ipp/print  bzw.  http://%s:631/ipp/print",
      hostName, WiFi.localIP().toString().c_str());
}

bool IppServer::ensurePrinter() {
  if (_p.isConnected()) return true;
  log("IPP: verbinde Drucker ...");
  return _p.connect(_filter.c_str(), 8000);
}

void IppServer::loop() {
  _p.loop();
  WiFiClient c = _server.accept();
  if (c) {
    handleClient(c);
    c.stop();
  } else if (!_p.isConnected() && millis() - _lastTry > 30000) {
    _lastTry = millis();                    // im Leerlauf ab und zu neu verbinden
    _p.connect(_filter.c_str(), 5000);
  }
}

static void sendHttp(WiFiClient& c, const char* status, const char* type, const uint8_t* body, size_t len) {
  c.printf("HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
           status, type, (unsigned)len);
  size_t off = 0;
  while (off < len) {
    size_t n = c.write(body + off, len - off);
    if (n == 0) break;
    off += n;
  }
}

void IppServer::handleClient(WiFiClient& c) {
  NetIn in(c);
  String req;
  if (!in.line(req)) return;
  int sp1 = req.indexOf(' '), sp2 = req.indexOf(' ', sp1 + 1);
  String method = req.substring(0, sp1);
  String path = req.substring(sp1 + 1, sp2);

  bool chunked = false, expect = false;
  int32_t len = -1;
  String h;
  while (in.line(h) && h.length()) {
    int colon = h.indexOf(':');
    if (colon < 0) continue;
    String key = h.substring(0, colon); key.toLowerCase();
    String val = h.substring(colon + 1); val.trim();
    if (key == "content-length") len = val.toInt();
    else if (key == "transfer-encoding") { val.toLowerCase(); chunked = val.indexOf("chunked") >= 0; }
    else if (key == "expect") { val.toLowerCase(); expect = val.indexOf("100-continue") >= 0; }
  }

  String ip = WiFi.localIP().toString();
  String printerUri = "ipp://" + ip + ":631/ipp/print";

  if (method == "GET") {                     // kleine Statusseite
    String html = "<!DOCTYPE html><html><head><meta charset=utf-8><title>" + _name +
      "</title></head><body style='font-family:sans-serif'><h1>" + _name + "</h1>"
      "<p>Drucker: " + (_p.isConnected() ? "verbunden (" + _p.printerName() + ")" : String("nicht verbunden")) + "</p>"
      "<p>IPP-Adresse: <code>" + printerUri + "</code></p>";
    if (_job.id) html += "<p>Letzter Auftrag: #" + String(_job.id) + " " + _job.name + " – " +
      (_job.state == 9 ? "fertig" : _job.state == 8 ? "fehlgeschlagen" : "läuft") + "</p>";
    html += "</body></html>";
    sendHttp(c, "200 OK", "text/html; charset=utf-8", (const uint8_t*)html.c_str(), html.length());
    return;
  }
  if (method != "POST") {
    sendHttp(c, "405 Method Not Allowed", "text/plain", (const uint8_t*)"", 0);
    return;
  }
  if (expect) c.print("HTTP/1.1 100 Continue\r\n\r\n");
  in.beginBody(chunked, len);

  IppReq r;
  if (!parseIpp(in, r)) {
    log("IPP: Anfrage fehlerhaft");
    sendHttp(c, "400 Bad Request", "text/plain", (const uint8_t*)"", 0);
    return;
  }
  log("IPP: %s (%s) %s", opName(r.op), path.c_str(), r.format.c_str());

  uint16_t status = ST_OK;
  const char* message = nullptr;
  bool withPrinter = false, withJob = false;

  auto formatOk = [](const String& f) {
    return f.isEmpty() || f == "application/octet-stream" || f == "image/pwg-raster" || f == "text/plain" ||
           f.startsWith("text/plain;");
  };

  auto printDocument = [&](const String& format) {
    _job.state = 5;
    _busy = true;
    if (!ensurePrinter()) {
      _job.state = 8; _job.reason = "printer-stopped";
      status = ST_UNAVAILABLE; message = "Drucker nicht erreichbar";
      in.drain();
      _busy = false;
      return;
    }
    uint8_t head[4] = { 0, 0, 0, 0 };
    size_t n = in.read(head, 4);
    PrefixSource src(head, n, in);
    bool pwg = format == "image/pwg-raster" ||
               ((format.isEmpty() || format == "application/octet-stream") && n == 4 && memcmp(head, "RaS2", 4) == 0);
    bool ok;
    if (pwg) {
      PwgResult res = printPwgRaster(src, _p);
      ok = res.ok;
      _job.pages = res.pages;
      if (!ok) { log("IPP: Raster-Fehler: %s", res.error); message = res.error; }
    } else {                                 // reiner Text (UTF-8) mit den eingebauten Schriften
      _p.resetStyle();
      _p.setCharsPerLine(32);
      uint8_t buf[256];
      size_t k;
      while ((k = src.read(buf, sizeof buf)) > 0) _p.write(buf, k);
      ok = _p.isConnected();
      _job.pages = 1;
    }
    _p.flush();
    in.drain();
    _job.state = ok ? 9 : 8;
    _job.reason = ok ? "job-completed-successfully" : "aborted-by-system";
    _job.completed = millis() / 1000 + 1;
    _busy = false;
    log("IPP: Auftrag #%u %s, %u Seite(n)", (unsigned)_job.id, ok ? "fertig" : "fehlgeschlagen", (unsigned)_job.pages);
  };

  auto newJob = [&](const String& name) {
    _job = Job();
    _job.id = _nextJob++;
    _job.name = name.isEmpty() ? String("Auftrag") : name;
    _job.state = 3;
    _job.created = millis() / 1000 + 1;
  };

  switch (r.op) {
    case OP_GET_PRINTER_ATTRIBUTES:
      withPrinter = true;
      break;
    case OP_VALIDATE_JOB:
      if (!formatOk(r.format)) status = ST_FORMAT_NOT_SUPPORTED;
      break;
    case OP_PRINT_JOB:
      if (!formatOk(r.format)) { status = ST_FORMAT_NOT_SUPPORTED; in.drain(); break; }
      newJob(r.jobName);
      printDocument(r.format);
      withJob = true;
      break;
    case OP_CREATE_JOB:
      newJob(r.jobName);
      withJob = true;
      break;
    case OP_SEND_DOCUMENT:
      if (r.jobId != (int32_t)_job.id || _job.state != 3) { status = ST_NOT_FOUND; in.drain(); break; }
      if (!formatOk(r.format)) { status = ST_FORMAT_NOT_SUPPORTED; in.drain(); break; }
      printDocument(r.format);
      withJob = true;
      break;
    case OP_CANCEL_JOB:
      if (r.jobId != (int32_t)_job.id) status = ST_NOT_FOUND;
      else if (_job.state == 3) { _job.state = 7; _job.reason = "job-canceled-by-user"; }
      else if (_job.state >= 7) status = ST_NOT_POSSIBLE;
      break;
    case OP_GET_JOB_ATTRIBUTES:
      if (r.jobId != (int32_t)_job.id || !_job.id) status = ST_NOT_FOUND;
      else withJob = true;
      break;
    case OP_GET_JOBS:
      withJob = _job.id != 0;
      break;
    default:
      status = ST_OP_NOT_SUPPORTED;
      in.drain();
      break;
  }

  // ---- Antwort -------------------------------------------------------------
  IppOut o;
  o.u8(r.major ? r.major : 2); o.u8(r.major ? r.minor : 0);
  o.u16(status);
  o.u32(r.id);
  o.u8(G_OPERATION);
  o.str(T_CHARSET, "attributes-charset", "utf-8");
  o.str(T_LANGUAGE, "attributes-natural-language", "en");
  if (message) o.str(T_TEXT, "status-message", message);

  if (withJob) {
    o.u8(G_JOB);
    o.integer("job-id", (int32_t)_job.id);
    o.str(T_URI, "job-uri", printerUri + "/" + String(_job.id));
    o.str(T_URI, "job-printer-uri", printerUri);
    o.enm("job-state", _job.state);
    o.str(T_KEYWORD, "job-state-reasons", _job.reason);
    o.str(T_NAME, "job-name", _job.name);
    o.str(T_NAME, "job-originating-user-name", r.user.isEmpty() ? String("anonymous") : r.user);
    o.integer("time-at-creation", (int32_t)_job.created);
    if (_job.completed) o.integer("time-at-completed", (int32_t)_job.completed);
    o.integer("job-impressions-completed", (int32_t)_job.pages);
  }

  if (withPrinter) {
    o.u8(G_PRINTER);
    o.str(T_URI, "printer-uri-supported", printerUri);
    o.str(T_KEYWORD, "uri-security-supported", "none");
    o.str(T_KEYWORD, "uri-authentication-supported", "none");
    o.str(T_NAME, "printer-name", _name);
    o.str(T_TEXT, "printer-info", _name);
    o.str(T_TEXT, "printer-make-and-model", _name);
    o.str(T_TEXT, "printer-location", "");
    o.str(T_URI, "printer-more-info", "http://" + ip + ":631/");
    o.str(T_URI, "printer-uuid", _uuid);
    o.str(T_TEXT, "printer-device-id", "MFG:CROFT;MDL:MX10IPP;CMD:PWGRaster;");
    o.enm("printer-state", _busy ? 4 : 3);
    o.str(T_KEYWORD, "printer-state-reasons", "none");
    o.str(T_TEXT, "printer-state-message", _p.isConnected() ? "bereit" : "Drucker wird beim Druck verbunden");
    o.boolean("printer-is-accepting-jobs", true);
    o.integer("queued-job-count", 0);
    o.integer("printer-up-time", (int32_t)(millis() / 1000 + 1));
    o.integer("printer-config-change-time", 1);
    o.str(T_CHARSET, "charset-configured", "utf-8");
    o.str(T_CHARSET, "charset-supported", "utf-8");
    o.str(T_LANGUAGE, "natural-language-configured", "en");
    o.str(T_LANGUAGE, "generated-natural-language-supported", "en");
    o.strs(T_KEYWORD, "ipp-versions-supported", { "1.1", "2.0" });
    o.strs(T_KEYWORD, "ipp-features-supported", { "ipp-everywhere" });
    o.enums("operations-supported", { OP_PRINT_JOB, OP_VALIDATE_JOB, OP_CREATE_JOB, OP_SEND_DOCUMENT,
                                      OP_CANCEL_JOB, OP_GET_JOB_ATTRIBUTES, OP_GET_JOBS,
                                      OP_GET_PRINTER_ATTRIBUTES });
    o.str(T_KEYWORD, "pdl-override-supported", "attempted");
    o.str(T_MIME, "document-format-default", "application/octet-stream");
    o.strs(T_MIME, "document-format-supported", { "application/octet-stream", "image/pwg-raster", "text/plain" });
    o.str(T_KEYWORD, "compression-supported", "none");
    o.boolean("color-supported", false);
    o.str(T_KEYWORD, "print-color-mode-default", "monochrome");
    o.strs(T_KEYWORD, "print-color-mode-supported", { "monochrome" });
    o.range("copies-supported", 1, 1);
    o.integer("copies-default", 1);
    o.str(T_KEYWORD, "sides-default", "one-sided");
    o.strs(T_KEYWORD, "sides-supported", { "one-sided" });
    o.enm("orientation-requested-default", 3);
    o.enums("orientation-requested-supported", { 3, 4 });
    o.enm("print-quality-default", 4);
    o.enums("print-quality-supported", { 4 });
    o.resolution("printer-resolution-default", 203);
    o.resolution("printer-resolution-supported", 203);
    o.resolution("pwg-raster-document-resolution-supported", 203);
    o.strs(T_KEYWORD, "pwg-raster-document-type-supported", { "black_1", "sgray_8" });
    o.str(T_KEYWORD, "pwg-raster-document-sheet-back", "normal");
    o.str(T_KEYWORD, "print-scaling-default", "auto");
    o.strs(T_KEYWORD, "print-scaling-supported", { "auto", "fit", "none" });
    o.str(T_KEYWORD, "print-content-optimize-default", "auto");
    o.strs(T_KEYWORD, "print-content-optimize-supported", { "auto" });
    o.strs(T_KEYWORD, "printer-kind", { "receipt", "roll" });
    o.str(T_KEYWORD, "output-bin-default", "face-up");
    o.strs(T_KEYWORD, "output-bin-supported", { "face-up" });
    o.strs(T_KEYWORD, "which-jobs-supported", { "completed", "not-completed" });
    o.boolean("job-ids-supported", true);
    o.strs(T_KEYWORD, "job-creation-attributes-supported",
           { "copies", "media", "media-col", "orientation-requested", "print-color-mode",
             "print-quality", "printer-resolution", "sides", "print-scaling" });

    o.str(T_KEYWORD, "media-default", MEDIA[MEDIA_DEFAULT].name);
    o.str(T_KEYWORD, "media-ready", MEDIA[MEDIA_DEFAULT].name);
    {
      const char* n = "media-supported";
      for (auto& m : MEDIA) { o.str(T_KEYWORD, n, m.name); n = ""; }
      o.str(T_KEYWORD, "", "custom_min_48x25mm");
      o.str(T_KEYWORD, "", "custom_max_48x2000mm");
    }
    {                                        // feste Breite, Länge frei oder fest
      const char* n = "media-size-supported";
      o.beginCol(n);
      o.member("x-dimension"); o.integer("", MEDIA_W);
      o.member("y-dimension"); o.range("", CUSTOM_MIN, CUSTOM_MAX);
      o.endCol();
      for (auto& m : MEDIA) {
        o.beginCol("");
        o.member("x-dimension"); o.integer("", MEDIA_W);
        o.member("y-dimension"); o.integer("", m.length);
        o.endCol();
      }
    }
    o.strs(T_KEYWORD, "media-col-supported",
           { "media-size", "media-top-margin", "media-bottom-margin", "media-left-margin", "media-right-margin" });
    o.mediaCol("media-col-default", MEDIA[MEDIA_DEFAULT].length);
    o.mediaCol("media-col-ready", MEDIA[MEDIA_DEFAULT].length);
    { const char* n = "media-col-database"; for (auto& m : MEDIA) { o.mediaCol(n, m.length); n = ""; } }
    o.integer("media-top-margin-supported", 0);
    o.integer("media-bottom-margin-supported", 0);
    o.integer("media-left-margin-supported", 0);
    o.integer("media-right-margin-supported", 0);
  }
  o.u8(G_END);

  sendHttp(c, "200 OK", "application/ipp", o.b.data(), o.b.size());
}
