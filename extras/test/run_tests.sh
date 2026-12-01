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
$CXX $FLAGS -o build/render_test render_test.cpp $SRC/CroftTextRenderer.cpp
$CXX $FLAGS -o build/table table.cpp $SRC/CroftTextRenderer.cpp
$CXX $FLAGS -Imock -I$SRC -o build/driver_test driver_test.cpp $SRC/CroftLinePrinter.cpp $SRC/CroftTextRenderer.cpp
for ex in LinePrinterDemo SerialToPrinter; do
  $CXX $FLAGS -Imock -I$SRC -o build/ino_$ex ino_$ex.cpp $SRC/CroftLinePrinter.cpp $SRC/CroftTextRenderer.cpp
done
echo "== Schriftwahl je Zeichenzahl";        ./build/table
echo "== Renderer";                           ./build/render_test
echo "== Treiber (Frames, CRC, Befehlsfolge)"; ./build/driver_test
for ex in LinePrinterDemo SerialToPrinter; do echo "== Beispiel $ex"; ./build/ino_$ex | tail -2; done
if python3 -c "import PIL" 2>/dev/null; then
  python3 pbm2png.py
  python3 sent2png.py sent_LinePrinterDemo.bin
fi
echo "Alle Tests OK"
