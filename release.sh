#!/bin/bash
# Lanca uma versao no GitHub, com o exe, um zip com as licencas, os SHA-256 e a descricao tirada do CHANGELOG.md.
#   1. mude a versao em src/version.h e escreva a secao "## X.Y.Z" no CHANGELOG.md (em ingles)
#   2. commit e push na main
#   3. ./release.sh             cria um RASCUNHO: so o dono ve
#      ./release.sh --publicar  publica o rascunho dessa versao
#      ./release.sh --so-pacote so monta os arquivos em build/release, sem falar com o GitHub
set -e
cd "$(dirname "$0")"
V=$(sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' src/version.h); TAG="v$V"; OUT="build/release/$TAG"
PY=$(command -v python3 || command -v python); if ! "$PY" -c "" 2>/dev/null; then PY=python; fi
if [ "$1" = "--publicar" ]; then gh release edit "$TAG" --draft=false; gh release view "$TAG" --json url -q .url; exit; fi

[ "$(sed -n 's/^#define APP_VERSION_N //p' src/version.h | tr -d '\r')" = "$(echo "$V" | tr . ,),0" ] || { echo "ERRO: APP_VERSION_N nao combina com $V"; exit 1; }
mkdir -p "$OUT"
awk -v v="## $V" '{sub(/\r$/,"")} $0==v{on=1;next} /^## /{on=0} on' CHANGELOG.md > "$OUT/notas.md"
grep -q '[a-z]' "$OUT/notas.md" || { echo "ERRO: falta a secao \"## $V\" no CHANGELOG.md"; exit 1; }
if [ "$1" != "--so-pacote" ]; then
  [ -z "$(git status --porcelain)" ] || { echo "ERRO: ha mudancas sem commit"; exit 1; }
  [ "$(git branch --show-current)" = main ] || { echo "ERRO: lance a partir da main"; exit 1; }
  git fetch -q origin main; [ "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" ] || { echo "ERRO: a main daqui e a do GitHub estao diferentes"; exit 1; }
  if gh release view "$TAG" >/dev/null 2>&1; then echo "ERRO: a release $TAG ja existe"; exit 1; fi
fi

# testes e build ao mesmo tempo; qualquer falha para tudo
"$PY" -X utf8 tests/check_lang.py
bash tests/run.sh > build/release/testes.log 2>&1 & T=$!
./build.sh
wait $T || { tail -20 build/release/testes.log; echo "ERRO: os testes falharam"; exit 1; }
tail -1 build/release/testes.log

"$PY" -X utf8 - "$OUT" <<'PY'
import hashlib, os, shutil, sys, zipfile
out = sys.argv[1]; exe = out + "/DeadEye-Launcher.exe"; zp = out + "/DeadEye-Launcher.zip"
shutil.copyfile("build/DeadEye Launcher.exe", exe)
with zipfile.ZipFile(zp, "w", zipfile.ZIP_DEFLATED) as z:
    z.write(exe, "DeadEye Launcher.exe"); z.write("LICENSE", "LICENSE.txt"); z.write("CHANGELOG.md", "CHANGELOG.md")
    z.write("core/LICENSE-miniz.txt", "licenses/miniz.txt")
    z.write("fonts/LICENSE-special-elite.txt", "licenses/special-elite.txt")
    z.write("art/README.md", "licenses/art.txt")
sums = "".join(f"{hashlib.sha256(open(p, 'rb').read()).hexdigest()}  {os.path.basename(p)}\n" for p in (exe, zp))
open(out + "/SHA256SUMS.txt", "w", newline="\n").write(sums); print(sums, end="")
PY
cat >> "$OUT/notas.md" <<N

### Download

| File | What it is |
| --- | --- |
| \`DeadEye-Launcher.exe\` | The app. Download it and run it, no installer |
| \`DeadEye-Launcher.zip\` | The same app, with the licenses and the changelog |
| \`SHA256SUMS.txt\` | Checksums to verify the files |

This project is [built with AI](https://github.com/capimaso/deadeye-launcher#built-with-ai).
N
if [ "$1" = "--so-pacote" ]; then ls -la "$OUT"; exit; fi
gh release create "$TAG" --draft --target "$(git rev-parse HEAD)" --title "DeadEye Launcher $V" --notes-file "$OUT/notas.md" \
  "$OUT/DeadEye-Launcher.exe" "$OUT/DeadEye-Launcher.zip" "$OUT/SHA256SUMS.txt"
echo "Rascunho criado. Confira no GitHub e publique com: ./release.sh --publicar"
