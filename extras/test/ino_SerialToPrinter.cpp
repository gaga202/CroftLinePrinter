// Kompiliert das Beispiel SerialToPrinter gegen die Mock-Header und führt setup() + 3x loop() aus.
#include "Arduino.h"
#include "ino_extra.h"
std::string g_sent;
HS Serial;
unsigned long millis() { return 0; }
void delay(unsigned long) {}
#define CONFIG_IDF_TARGET_ESP32C3 0
#include "../../examples/SerialToPrinter/SerialToPrinter.ino"
int main() {
  setup();
  for (int i = 0; i < 3; i++) loop();
  FILE* f = fopen("sent_SerialToPrinter.bin", "wb");
  fwrite(g_sent.data(), 1, g_sent.size(), f);
  fclose(f);
  printf("\n%zu Bytes an den Drucker gesendet -> sent_SerialToPrinter.bin\n", g_sent.size());
  return 0;
}
