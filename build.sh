#!/bin/bash
# Build do launcher para Windows com MinGW-w64 (rodando no Linux ou no MSYS2).
# Saida: build/DeadEye Launcher.exe  (executavel unico, sem dependencias)
set -e
cd "$(dirname "$0")"
mkdir -p build
CXX=${CXX:-x86_64-w64-mingw32-g++}; CC=${CC:-x86_64-w64-mingw32-gcc}; RC=${RC:-x86_64-w64-mingw32-windres}
(cd src && $RC app.rc -O coff -o ../build/app.res.o)
[ -f build/miniz.o ] || $CC -O2 -w -c core/miniz.c -o build/miniz.o
$CXX -std=c++17 -Os -c core/mmcore.cpp -o build/mmcore.o
$CXX -std=c++17 -Os -s -municode -mwindows -static -o "build/DeadEye Launcher.exe" src/main.cpp build/app.res.o build/mmcore.o build/miniz.o \
  -lgdi32 -lmsimg32 -lshell32 -luser32 -lole32 -luuid -ladvapi32
echo "ok: build/DeadEye Launcher.exe"
