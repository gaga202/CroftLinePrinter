#include "CroftLinePrinter.h"
#include <chrono>
#include <thread>
std::string g_sent;
static auto T0 = std::chrono::steady_clock::now();
unsigned long millis(){ return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-T0).count(); }
void delay(unsigned long){}
int main(){
  Stream ser; CroftLinePrinter p; p.setDebug(ser); p.begin();
  if(!p.connect("MX",1000)) return 1;
  g_sent.clear();
  p.setCharsPerLine(32);
  p.println("Hallo Welt äöü €");
  p.leftRight("Summe","12,50 €",'.');
  p.separator();
  p.flush();
  // Frames parsen und prüfen
  const uint8_t* d=(const uint8_t*)g_sent.data(); size_t n=g_sent.size(), i=0; int rows=0, frames=0; bool ok=true;
  auto crc=[](const uint8_t*x,size_t l){uint8_t c=0;while(l--){c^=*x++;for(int k=0;k<8;k++)c=(c&0x80)?(uint8_t)((c<<1)^7):(uint8_t)(c<<1);}return c;};
  std::string cmds;
  while(i<n){ if(d[i]!=0x51||d[i+1]!=0x78){ok=false;break;} uint8_t cmd=d[i+2]; uint16_t len=d[i+4]|(d[i+5]<<8);
    if(crc(d+i+6,len)!=d[i+6+len]||d[i+7+len]!=0xFF){ok=false;break;} if(cmd==0xA2){rows++; if(len!=48) ok=false;} else {char b[8];snprintf(b,8,"%02X ",cmd);cmds+=b;} frames++; i+=8+len; }
  printf("Bytes %zu, Frames %d, Zeilen %d, ok=%d\nBefehle (ohne A2): %s\n", n, frames, rows, ok, cmds.c_str());
  // Flusskontrolle
  uint8_t pause[]={0x51,0x78,0xAE,0x01,0x01,0x00,0x10,0x70,0xFF}; p._onNotify(pause,9);
  uint8_t temp[]={0x51,0x78,0xD3,0x00,0x01,0x00,58,0x00,0xFF}; p._onNotify(temp,9);
  printf("Temperatur %d\n", p.temperature());
  return ok?0:2;
}
