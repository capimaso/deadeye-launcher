#!/bin/bash
# Build do launcher para Windows com MinGW-w64 (rodando no Linux ou no MSYS2).
# Saida: build/DeadEye Launcher.exe  (executavel unico, sem dependencias). SAIDA=outro.exe muda o arquivo, para compilar com o app aberto.
set -e
cd "$(dirname "$0")"
mkdir -p build; SAIDA=${SAIDA:-build/DeadEye Launcher.exe}
CXX=${CXX:-x86_64-w64-mingw32-g++}; CC=${CC:-x86_64-w64-mingw32-gcc}; RC=${RC:-x86_64-w64-mingw32-windres}
# as partes nao dependem uma da outra: compila ao mesmo tempo, e so de novo o que mudou
newer() { local o="$1"; shift; [ -f "$o" ] || return 0; for f in "$@"; do [ "$f" -nt "$o" ] && return 0; done; return 1; }
pids=()
(cd src && $RC app.rc -O coff -o ../build/app.res.o) & pids+=($!)
$CXX -std=c++17 -Os -municode -c src/main.cpp -o build/main.o & pids+=($!)
if newer build/miniz.o core/miniz.c core/miniz.h; then $CC -O2 -w -c core/miniz.c -o build/miniz.o & pids+=($!); fi
if newer build/mmcore.o core/mmcore.cpp core/mmcore.hpp core/miniz.h; then $CXX -std=c++17 -Os -c core/mmcore.cpp -o build/mmcore.o & pids+=($!); fi
if newer build/conta.o core/conta.cpp core/conta.hpp core/mmcore.hpp; then $CXX -std=c++17 -Os -c core/conta.cpp -o build/conta.o & pids+=($!); fi
for p in "${pids[@]}"; do wait "$p"; done
$CXX -s -municode -mwindows -static -o "$SAIDA" build/main.o build/app.res.o build/mmcore.o build/conta.o build/miniz.o \
  -lgdi32 -lmsimg32 -lshell32 -luser32 -lole32 -loleaut32 -luuid -ladvapi32 -lwinhttp -lcrypt32 -lwindowscodecs -ldwmapi
echo "ok: $SAIDA"
