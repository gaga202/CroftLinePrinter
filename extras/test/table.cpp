#include "../../src/CroftTextRenderer.h"
#include <cstdio>
int main(){ CroftTextRenderer r; const char* last=""; int ls=0; for(int c=96;c>=4;c--){ if(!r.setCharsPerLine(c)) continue; if(r.font()->name!=last||r.scaleX()!=ls){printf("%d: %s x%d\n",c,r.font()->name,r.scaleX()); last=r.font()->name; ls=r.scaleX();} } }
