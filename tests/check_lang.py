#!/usr/bin/env python3
# Confere src/lang.txt contra o codigo: frase que falta, frase que sobrou, traducao vazia, {} e quebras de linha diferentes.
# --lista mostra as frases do codigo que ainda nao estao no arquivo.
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANGS = ["en", "es", "fr", "de"]
STR = r'"(?:[^"\\]|\\.)*"'
def rd(p): return open(os.path.join(ROOT, p), encoding="utf-8").read()
def unc(s): return re.sub(r"\\(.)", lambda m: {"n": "\n", "r": "\r", "t": "\t"}.get(m.group(1), m.group(1)), s)
def esc(s): return s.replace("\\", "\\\\").replace("\n", "\\n").replace("\r", "\\r")

def table():
    ui, core, cur, dst, errs = {}, {}, None, None, []
    dst = ui
    for n, line in enumerate(rd("src/lang.txt").split("\n"), 1):
        line = line.rstrip("\r")
        if not line or line[0] == "#": continue
        if line == "[nucleo]": dst = core; continue
        if line.startswith("= "):
            k = unc(line[2:]); cur = dst.setdefault(k, {})
            if cur: errs.append(f"linha {n}: frase repetida: {line[2:60]}")
            continue
        if line[:2] in LANGS and line[2:3] == " " and cur is not None: cur[line[:2]] = unc(line[3:]); continue
        errs.append(f"linha {n}: nao entendi: {line[:60]}")
    return ui, core, errs

def ui_keys():
    keys = {}
    for f in ("main.cpp", "manager.inc", "jogar.inc", "tabs.inc", "idioma.inc", "nuvem.inc", "conta.inc", "amigos.inc", "convites.inc", "telas.inc"):  # lang.inc so tem a mecanica
        s = rd("src/" + f)
        for m in re.finditer(r'\b(?:T|F)\(L(' + STR + ')', s): keys[unc(m.group(1)[1:-1])] = f
        for m in re.finditer(r'\bTL\(l, (?:\w+ \? )?L(' + STR + r')(?: : L(' + STR + '))?', s):
            for g in m.groups():
                if g: keys[unc(g[1:-1])] = f
        for m in re.finditer(r'\bF\(on \? L(' + STR + r') : L(' + STR + ')', s):
            for g in m.groups(): keys[unc(g[1:-1])] = f
    return keys

# frases do catalogo que todo mundo ve (as outras sao da lista pessoal e podem ficar em portugues)
def catalog():
    s = rd("src/main.cpp"); a = s.index("CURATED[] = {"); body = s[a:s.index("\n};", a)]; must, may = {}, {}
    for line in body.split("\n")[1:]:
        q = [unc(x[1:-1]) for x in re.findall("L(" + STR + ")", line)]
        shown = "K_REMOVEALL" in line or ("K_FOLDER" in line and '"!mods"' not in line)
        for x in q: (must if shown else may)[x] = "CURATED"
    return must, may

# mensagens do nucleo: junta  "texto" + expressao + "texto"  em  texto{}texto
def core_keys():
    s = re.sub(r"(?m)//[^\"\n]*$", "", rd("core/mmcore.cpp")); keys = {}
    start = re.compile(r'(?:\b(?:err|why|error|reason|msg|\*why)\s*=(?!=)|\bno\(|\bfail\(|runtime_error\(|(?:lines|ignored|out|failed|ign)\.push_back\(|\bline \+=|insert\(r\.lines\.begin\(\),|p\.kind =|return )')
    for m in start.finditer(s):
        i = m.end(); depth = 0; parts = [""]; expr = False; tern = [parts]; ok = True
        res = []; cur = ""; pend = False
        def endexpr():
            nonlocal cur, pend
            if pend: cur += "{}"; pend = False
        while i < len(s):
            c = s[i]
            if c == '"' and depth == 0:
                q = re.compile(STR).match(s, i); endexpr(); cur += unc(q.group(0)[1:-1]); i = q.end(); continue
            if c == '"': i = re.compile(STR).match(s, i).end(); continue
            if c == "'": i = re.compile(r"'(?:[^'\\]|\\.)+'").match(s, i).end(); pend = pend or depth == 0; continue
            if c in "([{":
                if s[:i].endswith("std::string") and depth == 0: i += 1; pend = False; depth = 0; res.append("PAREN"); continue
                depth += 1; pend = True; i += 1; continue
            if c in ")]}":
                if depth == 0:
                    if res and res[-1] == "PAREN": res.pop(); i += 1; continue
                    break
                depth -= 1; i += 1; continue
            if depth == 0 and c == ";": break
            if depth == 0 and c == "?" : ok = "t"; cur = ""; pend = False; i += 1; continue
            if depth == 0 and c == ":" and s[i:i+2] != "::" and s[i-1] != ":":
                endexpr(); keys[cur] = 1; cur = ""; i += 1; continue
            if depth == 0 and c == "," and ok == "t": break
            if depth == 0 and c == "+": endexpr(); i += 1; continue
            if depth == 0 and not c.isspace(): pend = True
            if s[i:i+11] == "std::string" and depth == 0: i += 11; pend = False; continue
            i += 1
        endexpr(); keys[cur] = 1
    fix = {"  [carregador já existe: não será trocado]": "{}  [carregador já existe: não será trocado]",
           "carregador/plugin não gerenciado: ": "carregador/plugin não gerenciado: {}",
           "Uma operação de {} foi terminada.": "Uma operação de ligar foi terminada."}   # montadas de um jeito que a leitura acima nao junta
    keys = {fix.get(k, k): 1 for k in keys}
    words = re.compile(r"[a-zà-úA-ZÀ-Ú]{3,}")
    return {k for k in keys if words.search(k.replace("{}", "")) and (" " in k.strip() or k in ("Componente",))}

def main():
    ui, core, errs = table(); need = ui_keys(); must, may = catalog(); need.update(must)
    lack = [k for k in need if k not in ui and k.strip()]; ck = core_keys(); lackc = sorted(k for k in ck if k not in core)
    if "--lista" in sys.argv:
        for k in lack: print("=", esc(k))
        print("[nucleo]")
        for k in lackc: print("=", esc(k))
        return
    errs += [f"falta traduzir ({need[k]}): {esc(k)[:90]}" for k in lack] + [f"falta traduzir (nucleo): {esc(k)[:90]}" for k in lackc]
    errs += [f"sobrou no arquivo: {esc(k)[:90]}" for k in ui if k not in need and k not in may]
    for name, t in (("", ui), ("nucleo: ", core)):
        for k, v in t.items():
            for l in LANGS:
                x = v.get(l)
                if not x: errs.append(f"{name}sem {l}: {esc(k)[:80]}"); continue
                holes = lambda z: len(re.findall(r"\{\d?\}", z))
                if holes(x) != holes(k): errs.append(f"{name}{l}: numero de {{}} diferente: {esc(k)[:80]}")
                if x.count("\n") != k.count("\n"): errs.append(f"{name}{l}: quebras de linha diferentes: {esc(k)[:80]}")
                if (len(x) - len(x.lstrip())) != (len(k) - len(k.lstrip())): errs.append(f"{name}{l}: espacos no comeco diferentes: {esc(k)[:80]}")
    for e in errs: print("  FALHOU:", e)
    print(f"idiomas: {len(ui)} frases da janela + {len(core)} do nucleo, {len(errs)} falha(s)"); sys.exit(bool(errs))
main()
