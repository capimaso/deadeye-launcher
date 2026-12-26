#!/bin/bash
# Testes do nucleo: jogo falso, pacotes inofensivos, app data isolado. Nunca toca no jogo de verdade.
# Linux: precisa de g++, python3, bsdtar e MinGW (para os .asi de teste).
# Windows (Git Bash ou MSYS2): precisa so do MinGW e do Python; usa o tar.exe do Windows.
set -e
cd "$(dirname "$0")"
case "$(uname -s)" in
  MINGW*|MSYS*)
    WCC=gcc; DLLTOOL=dlltool; PY=${PY:-python}
    export BSDTAR="${BSDTAR:-$(cygpath -m "$SYSTEMROOT")/System32/tar.exe}"
    TMPD="$(cygpath -m "${TMPDIR:-/tmp}")"
    # disco diferente do TEMP, quando o repositorio estiver em outro: testa a copia entre discos de verdade
    export MM_OUTRO_DISCO="${MM_OUTRO_DISCO:-$(cygpath -m "$PWD/../build/mmtest-outro")}"
    STATIC=-static ;;
  *) WCC=x86_64-w64-mingw32-gcc; DLLTOOL=x86_64-w64-mingw32-dlltool; PY=${PY:-python3}; TMPD=/tmp; STATIC= ;;
esac
(cd fx && $DLLTOOL -d sh.def -l libsh.a && $WCC -shared -nostartfiles -o withsh.asi a.c -L. -lsh -Wl,-e,DllMain && $WCC -shared -nostartfiles -o plain.asi b.c -Wl,-e,DllMain)
$PY make_fixtures.py "$TMPD/mmfx"
# compila as partes ao mesmo tempo
gcc -O2 -w -c ../core/miniz.c -o "$TMPD/miniz_l.o" & A=$!
g++ -std=c++17 -O1 -c ../core/mmcore.cpp -o "$TMPD/mmcore_l.o" & B=$!
g++ -std=c++17 -O1 -c test_core.cpp -o "$TMPD/test_core.o" & C=$!
g++ -std=c++17 -O1 -c test_conta.cpp -o "$TMPD/test_conta.o" & D=$!
g++ -std=c++17 -O1 -c ../core/conta.cpp -o "$TMPD/conta_l.o" & E=$!
for p in $A $B $C $D $E; do wait $p; done
g++ $STATIC -o "$TMPD/test_conta" "$TMPD/test_conta.o" "$TMPD/conta_l.o" "$TMPD/mmcore_l.o" "$TMPD/miniz_l.o"
g++ $STATIC -o "$TMPD/test_core" "$TMPD/test_core.o" "$TMPD/mmcore_l.o" "$TMPD/miniz_l.o"
"$TMPD/test_conta"
"$TMPD/test_core" "$TMPD/mmfx"
