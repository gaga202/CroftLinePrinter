#include "WifiSetup.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>

static const char* NS = "croftipp";   // Namensraum im Flash (NVS)

bool loadWifi(String& ssid, String& pass) {
  Preferences p;
  p.begin(NS, true);
  ssid = p.getString("ssid", "");
  pass = p.getString("pass", "");
  p.end();
  return !ssid.isEmpty();
}

static String esc(const String& s) {
  String o;
  for (char c : s) {
    if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;";
    else if (c == '&') o += "&amp;"; else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

void runWifiSetupPortal(const char* apName, uint32_t timeoutMs) {
  const uint32_t start = millis();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP_STA);

  // Netze in der Umgebung suchen (stärkste zuerst, ohne Doppelte)
  int n = WiFi.scanNetworks();
  String options;
  for (int pass = 0; pass < n; pass++) {
    int best = -1;
    for (int i = 0; i < n; i++) {
      if (WiFi.SSID(i).isEmpty() || options.indexOf(">" + esc(WiFi.SSID(i)) + "<") >= 0) continue;
      if (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best)) best = i;
    }
    if (best < 0) break;
    String s = esc(WiFi.SSID(best));
    options += "<option value=\"" + s + "\">" + s + "</option>";
  }
  WiFi.scanDelete();

  WiFi.softAP(apName);
  IPAddress ip = WiFi.softAPIP();
  DNSServer dns;
  dns.start(53, "*", ip);                 // jede Adresse -> Einrichtungsseite
  WebServer web(80);
  uint32_t savedAt = 0;

  const String page =
    "<!DOCTYPE html><html><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>CROFT LinePrinter</title><style>"
    "body{font-family:sans-serif;max-width:24em;margin:2em auto;padding:0 1em}"
    "label{display:block;margin-top:1em}select,input,button{width:100%;padding:.5em;font-size:1em;box-sizing:border-box}"
    "button{margin-top:1.5em}</style></head><body>"
    "<h2>CROFT LinePrinter</h2><p>WLAN für den Netzwerkdrucker einrichten.</p>"
    "<form method=post action=/save>"
    "<label>WLAN<select name=ssid>" + options + "<option value=''>anderes …</option></select></label>"
    "<label>oder Name von Hand<input name=other autocapitalize=none></label>"
    "<label>Passwort<input name=pass type=password></label>"
    "<button>Speichern und neu starten</button></form></body></html>";

  web.on("/", HTTP_GET, [&]() { web.send(200, "text/html; charset=utf-8", page); });
  web.on("/save", HTTP_POST, [&]() {
    String ssid = web.arg("other");
    ssid.trim();
    if (ssid.isEmpty()) ssid = web.arg("ssid");
    if (ssid.isEmpty()) {
      web.send(400, "text/html; charset=utf-8", "<p>Kein WLAN gewählt. <a href=/>Zurück</a></p>");
      return;
    }
    Preferences p;
    p.begin(NS, false);
    p.putString("ssid", ssid);
    p.putString("pass", web.arg("pass"));
    p.end();
    web.send(200, "text/html; charset=utf-8",
             "<meta charset=utf-8><body style='font-family:sans-serif'><h2>Gespeichert</h2>"
             "<p>Der Drucker startet neu und verbindet sich mit „" + esc(ssid) + "“.</p></body>");
    savedAt = millis();
  });
  web.onNotFound([&]() {                   // Captive Portal: alles auf die Startseite
    web.sendHeader("Location", "http://" + ip.toString() + "/", true);
    web.send(302, "text/plain", "");
  });
  web.begin();
  Serial.printf("WLAN-Einrichtung: mit \"%s\" verbinden, dann http://%s/ öffnen\n",
                apName, ip.toString().c_str());

  while (true) {
    dns.processNextRequest();
    web.handleClient();
    if (savedAt && millis() - savedAt > 2000) ESP.restart();
    if (!savedAt && timeoutMs && millis() - start > timeoutMs) ESP.restart();   // erneut versuchen
    delay(2);
  }
}
