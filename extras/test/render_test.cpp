#include "../../src/CroftTextRenderer.h"
#include <cstdio>
#include <cstring>
#include <vector>
static std::vector<std::vector<uint8_t>> rows;
static void sink(const uint8_t* r, void*) { rows.emplace_back(r, r + CROFT_ROW_BYTES); }
int main() {
  CroftTextRenderer R;
  auto line=[&](const char* s){ R.renderLine(s, strlen(s), sink, nullptr); };
  int cpls[] = {96, 80, 64, 48, 42, 32, 24, 16};
  for (int c : cpls) {
    R.setCharsPerLine(c); R.setAlign(CroftAlign::Left); R.setBold(false);
    char b[128]; snprintf(b, sizeof b, "%d Zeichen: %s %ux%u x%u/%u", c, R.font()->name, R.font()->width, R.font()->height, R.scaleX(), R.scaleY());
    line(b);
    line("Grüße aus Meppen! Äpfel, Öl, Übermut, Spaß – 12,50 € bei 21 °C §5");
  }
  R.setCharsPerLine(32);
  R.setAlign(CroftAlign::Center); R.setBold(true); line("ZENTRIERT & FETT");
  R.setBold(false); R.setAlign(CroftAlign::Right); line("rechtsbündig");
  R.setAlign(CroftAlign::Left); R.setInverse(true); line(" INVERS "); R.setInverse(false);
  R.setUnderline(true); line("unterstrichen"); R.setUnderline(false);
  R.setHeightScale(2); line("Doppelt hoch"); R.setHeightScale(1);
  R.setCharsPerLine(48); line("Tab:\tA\tB\tC"); line("");
  line("Ein langer Satz, der automatisch an Wortgrenzen umgebrochen wird, damit nichts mitten im Wort getrennt wird.");
  FILE* f = fopen("out.pbm", "wb");
  fprintf(f, "P4\n%d %zu\n", CROFT_PRINT_WIDTH, rows.size());
  for (auto& r : rows) { uint8_t m[CROFT_ROW_BYTES]; for (int i=0;i<CROFT_ROW_BYTES;i++){ uint8_t v=r[i],o=0; for(int k=0;k<8;k++) if(v&(1<<k)) o|=0x80>>k; m[i]=o;} fwrite(m,1,CROFT_ROW_BYTES,f); }
  fclose(f); printf("%zu rows\n", rows.size());
}
