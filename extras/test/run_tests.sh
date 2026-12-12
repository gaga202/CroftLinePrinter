#!/usr/bin/env bash
# Native Tests (ohne ESP32): Renderer, Treiber mit Mock-BLE, beide Beispiele.
# Läuft mit g++ unter Linux, macOS, Git-Bash/MSYS2 (MinGW) unter Windows.
set -e
cd "$(dirname "$0")"
SRC=../../src
# g++ nicht im PATH? WinLibs aus winget (BrechtSanders.WinLibs.*) suchen
if ! command -v "${CXX:-g++}" >/dev/null 2>&1 && [ -n "$LOCALAPPDATA" ]; then
  for d in "$(cygpath -u "$LOCALAPPDATA" 2>/dev/null)"/Microsoft/WinGet/Packages/BrechtSanders.WinLibs*/mingw64/bin; do
    [ -x "$d/g++.exe" ] && PATH="$d:$PATH" && break
  done
fi
CXX=${CXX:-g++}
FLAGS="-std=c++17 -Wall -Wextra -Wno-unused-parameter -O1"
mkdir -p build
# zlib nur zur Gegenprobe im DP-Test (optional; ohne zlib prüft der Test selbst)
ZLIB=""; echo "#include <zlib.h>" | $CXX -x c++ -fsyntax-only - 2>/dev/null && ZLIB="-lz"
$CXX $FLAGS -o build/render_test render_test.cpp $SRC/CroftTextRenderer.cpp
$CXX $FLAGS -o build/table table.cpp $SRC/CroftTextRenderer.cpp
$CXX $FLAGS -Imock -I$SRC -o build/driver_test driver_test.cpp $SRC/CroftLinePrinter.cpp $SRC/CroftTextRenderer.cpp
$CXX $FLAGS -Imock -I$SRC -o build/driver_test_dp driver_test_dp.cpp $SRC/CroftLinePrinter.cpp $SRC/CroftTextRenderer.cpp $ZLIB
for ex in LinePrinterDemo SerialToPrinter; do
  $CXX $FLAGS -Imock -I$SRC -o build/ino_$ex ino_$ex.cpp $SRC/CroftLinePrinter.cpp $SRC/CroftTextRenderer.cpp
done
echo "== Schriftwahl je Zeichenzahl";        ./build/table
echo "== Renderer";                           ./build/render_test
echo "== Treiber (Frames, CRC, Befehlsfolge)"; ./build/driver_test
echo "== Treiber DP-Drucker (zlib- und Rasterblöcke, Credits)"; ./build/driver_test_dp | tail -6
for ex in LinePrinterDemo SerialToPrinter; do echo "== Beispiel $ex"; ./build/ino_$ex | tail -2; done
if python3 -c "import PIL" 2>/dev/null; then
  python3 pbm2png.py
  python3 sent2png.py sent_LinePrinterDemo.bin
  python3 -c "from PIL import Image; im=Image.open('sent_dp.pbm').convert('L'); im.resize((im.width*2,im.height*2)).save('sent_dp.png'); print('sent_dp.png', im.size)"
fi
echo "Alle Tests OK"
