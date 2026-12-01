// WLAN-Einrichtung über einen eigenen Zugangspunkt (Captive Portal).
#pragma once
#include <Arduino.h>

/// Gespeicherte Zugangsdaten lesen; false = keine vorhanden
bool loadWifi(String& ssid, String& pass);

/// Öffnet das WLAN apName mit einer Einrichtungsseite (http://192.168.4.1).
/// Kehrt nicht zurück: nach dem Speichern startet der ESP32 neu, ebenso nach
/// timeoutMs ohne Eingabe (0 = unbegrenzt warten).
void runWifiSetupPortal(const char* apName, uint32_t timeoutMs = 0);
