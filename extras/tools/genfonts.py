"""Erzeugt src/fonts/CroftFonts.h (3x5 aus font3x5.py, 6x11/8x16 aus DejaVu Sans Mono). Benötigt Pillow."""
import sys
sys.path.insert(0, __import__('os').path.dirname(__file__))
from font3x5 import G
from PIL import Image, ImageDraw, ImageFont
EXTRA=['Ä','Ö','Ü','ä','ö','ü','ß','€','°','µ','§']
CHARS=[chr(c) for c in range(32,127)]+EXTRA
DV='/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf'   # Pfad zu DejaVuSansMono.ttf anpassen
def dv(size,cw,ch,yoff):
    f=ImageFont.truetype(DV,size); out=[]
    for c in CHARS:
        im=Image.new('1',(cw,ch),0); d=ImageDraw.Draw(im); d.fontmode="1"
        d.text(((cw-f.getlength(c))/2,yoff),c,font=f,fill=1)
        px=im.load(); rows=[]
        for y in range(ch):
            b=0
            for x in range(cw):
                if px[x,y]: b|=0x80>>x
            rows.append(b)
        out.append(rows)
    return out
def f35():
    out=[]
    for c in CHARS:
        rows=[]
        for r in G[c].split():
            b=0
            for x,ch in enumerate(r):
                if ch=='#': b|=0x80>>x
            rows.append(b)
        out.append(rows)
    return out
fonts=[('font3x5',3,5,2,f35(),'eigene 3x5-Pixelschrift (CROFT-Works)'),
       ('font6x11',6,11,1,dv(10,6,11,-1),'abgeleitet von DejaVu Sans Mono, 10 px'),
       ('font8x16',8,16,1,dv(13,8,16,0),'abgeleitet von DejaVu Sans Mono, 13 px')]
def cname(c):
    return {'\\':'Backslash'}.get(c,c)
L=['// Automatisch erzeugt – nicht von Hand ändern.',
   '// Eingebettete Pixelschriften für CroftLinePrinter.',
   '// Zeichensatz: ASCII 32..126, danach Ä Ö Ü ä ö ü ß € ° µ §',
   '// Je Glyphe eine Zeile pro Byte, Bit 7 = linkes Pixel.',
   '//',
   '// font6x11/font8x16 sind Bitmaps, abgeleitet von DejaVu Sans Mono',
   '// (Bitstream-Vera-Lizenz, siehe FONTS.txt). font3x5 ist eine eigene Schrift.',
   '// Nur in CroftTextRenderer.cpp einbinden (Daten liegen sonst mehrfach im Flash).',
   '#pragma once','#include "../CroftFont.h"','',
   
   '']
for name,w,h,ym,gl,desc in fonts:
    L.append(f'// {name}: {w}x{h}, {desc}')
    L.append(f'static const uint8_t {name}_data[{len(CHARS)*h}] = {{')
    for c,rows in zip(CHARS,gl):
        L.append('  '+', '.join('0x%02X'%b for b in rows)+f',  // {cname(c) if c!=" " else "Leerzeichen"}')
    L.append('};')
    L.append(f'static const CroftFont {name} = {{ {w}, {h}, {ym}, {name}_data, "{name[4:]}" }};')
    L.append('')

open(__import__('os').path.join(__import__('os').path.dirname(__file__), '..', '..', 'src', 'fonts', 'CroftFonts.h'),'w',encoding='utf-8').write('\n'.join(L)+'\n')
print(len(CHARS))
