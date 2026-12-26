#!/bin/bash
# Testes do nucleo (Linux): jogo falso, pacotes inofensivos, app data isolado. Precisa de g++, python3, bsdtar e MinGW (para os .asi de teste).
set -e
cd "$(dirname "$0")"
(cd fx && x86_64-w64-mingw32-dlltool -d sh.def -l libsh.a && x86_64-w64-mingw32-gcc -shared -nostartfiles -o withsh.asi a.c -L. -lsh -Wl,-e,DllMain && x86_64-w64-mingw32-gcc -shared -nostartfiles -o plain.asi b.c -Wl,-e,DllMain)
python3 make_fixtures.py /tmp/mmfx
gcc -O2 -w -c ../core/miniz.c -o /tmp/miniz_l.o
g++ -std=c++17 -O1 -o /tmp/test_core test_core.cpp ../core/mmcore.cpp /tmp/miniz_l.o
/tmp/test_core /tmp/mmfx
