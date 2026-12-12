// Treiber-Test mit simuliertem DP-Drucker (Service FF00, Credits auf FF03):
// prüft die Befehlsfolge, setzt die Bildblöcke wieder zu einem Bild zusammen
// (sent_dp.pbm) und kontrolliert, dass die Credits eingehalten werden.
// Durchlauf 1: automatisch (DP_L1S -> zlib-Bildblöcke 1F 10, entpackt und per Adler-32 geprüft; mit zlib zusätzlich gegengeprüft)
// Durchlauf 2: dpCompress = 0 (unkomprimiert, GS v 0)
#include "CroftLinePrinter.h"
#include "BLEDevice.h"     // Mock: g_mockDP, Paketzähler
#include <chrono>
#include <vector>
#if __has_include(<zlib.h>)
#include <zlib.h>
#define HAVE_ZLIB 1
#endif
std::string g_sent;
static auto T0 = std::chrono::steady_clock::now();
unsigned long millis(){ return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-T0).count(); }
void delay(unsigned long){}
// zlib-Datenstrom mit "stored"-Blöcken (so sendet die Bibliothek) ohne zlib entpacken
// und die Adler-32-Prüfsumme kontrollieren. Andere Blocktypen -> false.
static bool inflateStored(const uint8_t* z, size_t n, std::vector<uint8_t>& out){
  out.clear();
  if (n < 6 || (z[0] & 0x0F) != 8 || ((z[0] << 8 | z[1]) % 31) != 0) return false;
  size_t i = 2;
  while (true) {
    if (i + 5 > n) return false;
    uint8_t hdr = z[i];
    if (((hdr >> 1) & 3) != 0) return false;          // nur "stored"
    uint16_t len = z[i+1] | z[i+2] << 8, nlen = z[i+3] | z[i+4] << 8;
    if ((uint16_t)~len != nlen || i + 5 + len > n) return false;
    out.insert(out.end(), z + i + 5, z + i + 5 + len);
    i += 5 + len;
    if (hdr & 1) break;                                 // letzter Block
  }
  if (i + 4 != n) return false;
  uint32_t a = 1, b = 0;
  for (uint8_t c : out) { a = (a + c) % 65521; b = (b + a) % 65521; }
  uint32_t want = (uint32_t)z[i] << 24 | z[i+1] << 16 | z[i+2] << 8 | z[i+3];
  return want == (b << 16 | a);
}
static bool run(CroftLinePrinter& p, int compress){
  bool ok=true;
  g_sent.clear(); g_mockPackets = 0; g_mockMaxPacket = 0;
  p.settings().dpCompress = compress;
  p.setCharsPerLine(32);
  p.println("Hallo DP_L1S äöü €");
  p.setBold(true); p.leftRight("Summe","12,50 €",'.'); p.setBold(false);
  p.rule();
  p.setCharsPerLine(80);
  p.println("80 Zeichen: Der schnelle braune Fuchs springt über den faulen Hund.");
  p.flush();

  // Strom zerlegen: 10 FF 40 | 10 FF 10 00 n | 10 FF F1 03 | 00 x12 | 1D 76 30 00 wL wH hL hH data | 1B 4A n | 10 FF F1 45
  const uint8_t* d=(const uint8_t*)g_sent.data(); size_t n=g_sent.size(), i=0; 
  std::vector<std::vector<uint8_t>> rows; std::string cmds; int blocks=0, zblocks=0, feed=0;
  while(i<n){
    if(d[i]==0x10&&d[i+1]==0xFF&&d[i+2]==0x40){ cmds+="STATUS "; i+=3; }
    else if(d[i]==0x10&&d[i+1]==0xFF&&d[i+2]==0x10){ cmds+="DICHTE "; i+=5; }
    else if(d[i]==0x10&&d[i+1]==0xFF&&d[i+2]==0xF1&&d[i+3]==0x03){ cmds+="AKTIVIEREN "; i+=4; }
    else if(d[i]==0x10&&d[i+1]==0xFF&&d[i+2]==0xF1&&d[i+3]==0x45){ cmds+="ENDE "; i+=4; }
    else if(d[i]==0x00){ size_t k=i; while(k<n&&d[k]==0) k++; if(k-i!=12) ok=false; cmds+="WECKEN "; i=k; }
    else if(d[i]==0x1D&&d[i+1]==0x76&&d[i+2]==0x30){
      int w=d[i+4]|d[i+5]<<8, h=d[i+6]|d[i+7]<<8;
      if(w!=48) ok=false;
      for(int y=0;y<h;y++) rows.emplace_back(d+i+8+y*w, d+i+8+(y+1)*w);
      i+=8+w*h; blocks++;
    }
    else if(d[i]==0x1F&&d[i+1]==0x10){                       // 1F 10 wH wL hH hL | Länge BE | zlib
      int w=d[i+2]<<8|d[i+3], h=d[i+4]<<8|d[i+5];
      uint32_t L=(uint32_t)d[i+6]<<24|d[i+7]<<16|d[i+8]<<8|d[i+9];
      if(w!=48) ok=false;
      if(d[i+10]!=0x28 || ((d[i+10]<<8|d[i+11])%31)!=0) ok=false;   // Fenster 2^10, Header-Prüfung
      std::vector<uint8_t> out;
      bool good = inflateStored(d+i+10, L, out) && out.size()==(size_t)w*h;
#ifdef HAVE_ZLIB
      std::vector<uint8_t> chk((size_t)w*h); uLongf ol=chk.size();         // Gegenprobe mit zlib
      if (uncompress(chk.data(),&ol,d+i+10,L)!=Z_OK || ol!=chk.size() || chk!=out) good=false;
#endif
      if(!good){ printf("zlib-Block defekt\n"); ok=false; break; }
      for(int y=0;y<h;y++) rows.emplace_back(out.begin()+y*w, out.begin()+(y+1)*w);
      i+=10+L; zblocks++;
    }
    else if(d[i]==0x1B&&d[i+1]==0x4A){ feed+=d[i+2]; for(int k=0;k<d[i+2];k++) rows.emplace_back(48,0); i+=3; }
    else { printf("unbekanntes Byte %02X bei %zu\n", d[i], i); ok=false; break; }
  }
  printf("%s: Bytes %zu, Pakete %zu (max. %zu Byte), GS-v-0-Blöcke %d, zlib-Blöcke %d, Pixelzeilen %zu, Vorschub %d\n",
         compress<0?"automatisch":"unkomprimiert", n, g_mockPackets, g_mockMaxPacket, blocks, zblocks, rows.size(), feed);
  if (compress<0 && (zblocks==0 || blocks!=0)) ok=false;      // DP_L1S: nur zlib
  if (compress==0 && (blocks==0 || zblocks!=0)) ok=false;
  printf("Befehle: %s\n", cmds.c_str());
  if (g_mockMaxPacket > 180) ok = false;                     // Paketgröße des Druckers (0xB4) eingehalten?
  FILE* f=fopen(compress<0?"sent_dp.pbm":"sent_dp_raw.pbm","wb"); fprintf(f,"P4\n384 %zu\n",rows.size());
  for(auto&r:rows) fwrite(r.data(),1,48,f);                  // DP: Bit 7 = links = PBM-Format
  fclose(f);
  return ok;
}

int main(){
  g_mockDP = true;
  Stream ser; CroftLinePrinter p; p.setDebug(ser); p.begin();
  if(!p.connect("", 1000)) { printf("connect fehlgeschlagen\n"); return 1; }
  if(p.family() != CroftPrinterFamily::DP) { printf("Familie falsch\n"); return 1; }
  bool ok = run(p, -1) & run(p, 0);
  // Status: kein Papier
  uint8_t st = 0x04; p._onNotify(&st, 1);
  if (p.state() != CroftPrinterState::NoPaper) ok = false;
  printf("ok=%d\n", ok);
  return ok?0:2;
}
