#!/usr/bin/env python3
"""Wandelt aufgezeichnete Druckerdaten (sent_*.bin) in ein PNG – simulierter Ausdruck.
Prüft dabei jeden Frame (Kopf 51 78, CRC-8, Endbyte FF). Benötigt Pillow."""
import sys
from PIL import Image

def crc8(b):
    c = 0
    for x in b:
        c ^= x
        for _ in range(8):
            c = ((c << 1) ^ 7) & 0xFF if c & 0x80 else (c << 1) & 0xFF
    return c

src = sys.argv[1] if len(sys.argv) > 1 else 'sent_LinePrinterDemo.bin'
dst = sys.argv[2] if len(sys.argv) > 2 else src.rsplit('.', 1)[0] + '.png'
d = open(src, 'rb').read()
i, rows, cmds = 0, [], []
while i < len(d):
    assert d[i] == 0x51 and d[i+1] == 0x78, f'Kopf falsch bei {i}'
    cmd, L = d[i+2], d[i+4] | d[i+5] << 8
    data = d[i+6:i+6+L]
    assert crc8(data) == d[i+6+L] and d[i+7+L] == 0xFF, f'CRC/Ende falsch bei {i}'
    if cmd == 0xA2:
        rows.append(data)
    else:
        cmds.append(f'{cmd:02X}')
        if cmd == 0xA1:
            rows += [bytes(48)] * (data[0] | data[1] << 8)
    i += 8 + L
im = Image.new('L', (384, max(1, len(rows))), 255)
px = im.load()
for y, r in enumerate(rows):
    for x in range(384):
        if r[x >> 3] >> (x & 7) & 1:
            px[x, y] = 0
im.resize((768, im.height * 2), Image.NEAREST).save(dst)
print(f'{len(rows)} Pixelzeilen, Befehle: {" ".join(cmds)} -> {dst}')
