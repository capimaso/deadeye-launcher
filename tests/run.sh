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
gcc -O2 -w -c ../core/miniz.c -o "$TMPD/miniz_l.o"
g++ -std=c++17 -O1 $STATIC -o "$TMPD/test_core" test_core.cpp ../core/mmcore.cpp "$TMPD/miniz_l.o"
"$TMPD/test_core" "$TMPD/mmfx"
