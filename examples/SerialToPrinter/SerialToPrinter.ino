/*
  CroftLinePrinter – Serieller Monitor als Fernschreiber
  ------------------------------------------------------
  Jede Zeile, die im seriellen Monitor (115200 Baud, Zeilenende "Neue Zeile")
  eingegeben wird, landet sofort auf dem Thermodrucker. Ideal als Protokoll-
  oder Logdrucker für eigene Projekte.

  Befehle (beginnen mit /):
    /cpl 48        Zeichen pro Zeile (16, 24, 32, 42, 48, 64, 80, 96 …)
    /bold on|off   fett            /inv on|off    invers
    /ul on|off     unterstrichen   /big on|off    doppelt hoch
    /left /center /right           Ausrichtung
    /line          Trennlinie      /feed [n]      Papiervorschub (Pixelzeilen)
    /energy 30000  Heizenergie     /status        Temperatur und Status
    /help          diese Hilfe

  © 2026 Dennis Gluth · www.gluth.mobi
*/
#include <CroftLinePrinter.h>

CroftLinePrinter printer;
String input;

bool onOff(const String& arg) { return arg != "off" && arg != "0" && arg != "aus"; }

void help() {
  Serial.println(F("Text eingeben = drucken. Befehle: /cpl n, /bold, /inv, /ul, /big (on|off),"));
  Serial.println(F("/left, /center, /right, /line, /feed [n], /energy n, /status, /help"));
}

void command(String cmd) {
  cmd.trim();
  int sp = cmd.indexOf(' ');
  String name = sp < 0 ? cmd : cmd.substring(0, sp);
  String arg  = sp < 0 ? "" : cmd.substring(sp + 1);
  arg.trim();
  name.toLowerCase();

  if (name == "/cpl") {
    if (printer.setCharsPerLine(arg.toInt()))
      Serial.printf("%u Zeichen pro Zeile, Schrift %s x%u\n", printer.charsPerLine(),
                    printer.renderer().font()->name, printer.renderer().scaleX());
    else Serial.println(F("Ungültig (4..96)"));
  }
  else if (name == "/bold")   printer.setBold(onOff(arg));
  else if (name == "/inv")    printer.setInverse(onOff(arg));
  else if (name == "/ul")     printer.setUnderline(onOff(arg));
  else if (name == "/big")    printer.setDoubleHeight(onOff(arg));
  else if (name == "/left")   printer.setAlign(CroftAlign::Left);
  else if (name == "/center") printer.setAlign(CroftAlign::Center);
  else if (name == "/right")  printer.setAlign(CroftAlign::Right);
  else if (name == "/line")   printer.separator('-');
  else if (name == "/feed")   printer.endJob(arg.length() ? arg.toInt() : 64);
  else if (name == "/energy") { printer.settings().energy = arg.toInt(); printer.flush(); }
  else if (name == "/status") {
    printer.requestState();
    delay(300);
    Serial.printf("Temperatur: %d °C, Status: %d\n", printer.temperature(), (int)printer.state());
  }
  else help();
}

void setup() {
  Serial.begin(115200);
  delay(500);
  printer.setDebug(Serial);
  printer.begin("CROFT-Serial");
  printer.setAutoFlush(3000);   // nach 3 s Pause Papier vorschieben
  while (!printer.connect("MX", 10000)) Serial.println(F("Drucker nicht gefunden – neuer Versuch"));
  help();
}

void loop() {
  printer.loop();
  if (!printer.isConnected()) { printer.connect("MX", 10000); return; }

  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (input.startsWith("/")) command(input);
      else printer.println(input);
      input = "";
    } else {
      input += c;
    }
  }
}
