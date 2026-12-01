/*
  CroftLinePrinter – Netzwerkdrucker (IPP Everywhere)
  ---------------------------------------------------
  Der ESP32 meldet sich im WLAN als IPP-Drucker. Windows 10/11, macOS,
  Linux, Android und iOS drucken damit ohne eigenen Treiber auf den
  Thermodrucker – aus jedem Programm.

  WLAN einrichten: Beim ersten Start (oder wenn das WLAN nicht erreichbar
  ist) öffnet der ESP32 das WLAN "CROFT-MX10IPP-Setup". Mit Handy oder PC
  verbinden – die Einrichtungsseite öffnet sich von selbst, sonst
  http://192.168.4.1 aufrufen. Netz wählen, Passwort eingeben, fertig.
  Ist der Drucker schon an, druckt er diese Anleitung aus.
  Später neu einrichten: innerhalb von 3 s nach dem Start die BOOT-Taste
  drücken (oder Enter im seriellen Monitor).

  Windows: Einstellungen › Bluetooth und Geräte › Drucker und Scanner ›
  Gerät hinzufügen › "CROFT MX10IPP". Erscheint er nicht: "Manuell
  hinzufügen" › "Freigegebenen Drucker über den Namen auswählen" und die
  Adresse eingeben, die der serielle Monitor zeigt (http://<IP>:631/ipp/print).

  Papier: 48 mm breit (Druckbreite des MX10), Länge 50 mm bis 2 m,
  darunter Fotoformate 2:3 und 3:4 (Standard 297 mm).
  Weißraum am Seitenende wird nicht gedruckt. Text (text/plain) wird mit
  den eingebauten Schriften gedruckt, alles andere als Bild (PWG-Raster).

  Benötigt viel Speicher (WLAN + Bluetooth): ESP32-S3 empfohlen,
  Partition Scheme "Huge APP". ESP32-C3: "USB CDC On Boot" einschalten.
  Board-Core: Arduino-ESP32 3.x oder 4.x.

  © 2026 Dennis Gluth · www.gluth.mobi
*/
#include <WiFi.h>
#include <CroftLinePrinter.h>
#include "IppServer.h"
#include "WifiSetup.h"

// Mehr Stapel für loop(): IPP-Anfragen und Rasterpuffer
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

const char* HOST_NAME = "croft-mx10ipp";        // erreichbar als croft-mx10ipp.local
const char* PRINTER_NAME = "CROFT MX10IPP";     // Anzeigename (Windows, Statusseite)
const char* SETUP_AP  = "CROFT-MX10IPP-Setup";  // WLAN für die Einrichtung

#if defined(CONFIG_IDF_TARGET_ESP32C3) || defined(CONFIG_IDF_TARGET_ESP32C6) || defined(CONFIG_IDF_TARGET_ESP32H2)
const int BOOT_BUTTON = 9;
#else
const int BOOT_BUTTON = 0;
#endif

CroftLinePrinter printer;
IppServer ipp(printer);

bool connectWifi(const String& ssid, const String& pass) {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOST_NAME);
  WiFi.begin(ssid.c_str(), pass.c_str());
  Serial.printf("Verbinde mit WLAN \"%s\" ", ssid.c_str());
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { delay(500); Serial.print('.'); }
  Serial.println();
  return WiFi.status() == WL_CONNECTED;
}

void setupPortal(uint32_t timeoutMs = 0) {
  if (printer.isConnected()) {                 // Anleitung auf Papier
    printer.resetStyle();
    printer.setCharsPerLine(32);
    printer.setBold(true);
    printer.println("WLAN einrichten");
    printer.setBold(false);
    printer.println("1. Mit dem WLAN verbinden:");
    printer.printf("   %s\n", SETUP_AP);
    printer.println("2. Seite öffnet sich, sonst:");
    printer.println("   http://192.168.4.1");
    printer.println("3. Netz wählen, Passwort");
    printer.println("   eingeben, speichern.");
    printer.flush();
  }
  runWifiSetupPortal(SETUP_AP, timeoutMs);    // kehrt nicht zurück
}

void setup() {
  Serial.begin(115200);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  delay(1500);
  Serial.println("\nCROFT MX10IPP – Netzwerkdrucker");

  printer.begin(HOST_NAME);
  if (printer.connect("MX", 10000))
    Serial.printf("Drucker verbunden: %s\n", printer.printerName().c_str());
  else
    Serial.println("Drucker nicht gefunden – wird beim ersten Auftrag erneut gesucht.");

  String ssid, pass;
  if (!loadWifi(ssid, pass)) setupPortal();

  Serial.println("BOOT-Taste oder Enter = WLAN neu einrichten (3 s) ...");
  for (uint32_t t = millis(); millis() - t < 3000; delay(10)) {
    if (digitalRead(BOOT_BUTTON) == LOW || Serial.available()) {
      while (Serial.available()) Serial.read();
      setupPortal();
    }
  }

  if (!connectWifi(ssid, pass)) {
    Serial.println("WLAN nicht erreichbar.");
    setupPortal(5 * 60 * 1000UL);              // nach 5 min ohne Eingabe neu versuchen
  }
  Serial.printf("WLAN verbunden, IP-Adresse %s\n", WiFi.localIP().toString().c_str());

  ipp.setLog(Serial);
  ipp.begin(HOST_NAME, PRINTER_NAME);
}

void loop() {
  ipp.loop();
}
