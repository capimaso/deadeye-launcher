#!/usr/bin/env python3
# Telas da conta de ponta a ponta: abre o exe de verdade no modo --shot, digita nos campos e conversa com o servidor falso deste PC.
# Nao usa a internet, nem o jogo, nem os dados do app instalado. Uso: python tests/test_telas_conta.py  (depois do build.sh; so no Windows)
import os, re, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from nuvem_falsa import Cloud, CODE
EXE = os.environ.get("DEADEYE_EXE") or os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build", "DeadEye Launcher.exe")
TMP = tempfile.mkdtemp(prefix="deadeye-conta-")
FECHADA, INICIO, CRIAR, CODIGO, NOVO, ENTRAR, ESQUECI, NOVA, PERFIL, APELIDO, TROCAR, APAGAR = range(12)
ok, bad, runs = 0, [], 0

def check(c, msg):
    global ok
    if c: ok += 1
    else: bad.append(msg); print("  FALHOU:", msg)

def run(cloud, pc, steps, url=None):   # devolve o estado depois de cada passo
    global runs; runs += 1; d = os.path.join(TMP, pc); os.makedirs(d, exist_ok=True); shot = os.path.join(TMP, f"{pc}-{runs}.bmp")
    a = [EXE, "--shot", shot, "--appdata", d, "--lang", "pt", "--scale", "1", "--nuvem", url or cloud.url]
    for s in steps: a += ["--conta", s]
    subprocess.run(a, timeout=60); out = []
    for l in open(shot + ".conta.txt", encoding="utf-8").read().splitlines():
        f = l.split("|"); v = dict(x.split("=", 1) for x in f[1:7]); out.append({**v, "tela": int(v["tela"]), "passo": f[0], "msg": f[7]})
    return out
def saved(pc): p = os.path.join(TMP, pc, "conta.dat"); return open(p, "rb").read() if os.path.exists(p) else None
def bmp(path, w, h, rgb):   # imagem simples, sem depender de biblioteca
    row = b"".join(bytes(rgb(x / w)[::-1]) for x in range(w)); row += b"\0" * (-len(row) % 4)
    open(path, "wb").write(struct.pack("<2sIHHIIiiHHIIiiII", b"BM", 54 + len(row) * h, 0, 0, 54, 40, w, h, 1, 24, 0, len(row) * h, 0, 0, 0, 0) + row * h); return path
def jpeg_size(b): m = re.search(rb"\xff[\xc0-\xc2]..\x08(..)(..)", b, re.S); return struct.unpack(">HH", m.group(1) + m.group(2))[::-1] if m else None
D, E = (lambda t: "digita:" + t), "tecla:ENTER"
LOGIN = lambda mail, pw: ["abrir", "clica:1", D(mail), E, D(pw), E]

def criar():
    c = Cloud(); c.add("outro@exemplo.com", "senha1234", "Dutch"); foto = bmp(os.path.join(TMP, "larga.bmp"), 900, 300, lambda x: (200, 40, 30) if .34 < x < .66 else (0, 0, 255))
    s = run(c, "novo", ["abrir:primeira", "clica:0", D("arthur@exemplo.com"), E, D("curta"), E, D("maisletras"), E, D("00000000"), E, "tecla:APAGA", "tecla:INICIO"] + ["clica:0"] + ["tecla:APAGA"] * 8 + [D(CODE[:4] + " " + CODE[4:]), E,
        D("Dutch"), "tecla:BAIXO", "tecla:BAIXO", E, "tecla:CIMA", "tecla:CIMA", D("Dutch_"), D("joão!9"), "foto:" + foto, "tecla:BAIXO", "tecla:BAIXO", E])
    at = lambda i: s[i]
    check(at(0)["tela"] == INICIO and at(1)["tela"] == CRIAR, "abre a escolha e vai para criar conta"); check(at(5)["tela"] == CRIAR and at(5)["ruim"] == "1", "senha curta é recusada na tela")
    check(at(7)["tela"] == CODIGO, "com a senha certa pede o código"); check(at(9)["tela"] == CODIGO and at(9)["ruim"] == "1", "código errado avisa")
    k = next(i for i, x in enumerate(s) if x["tela"] == NOVO); check(s[k]["entrou"] == "1" and s[k]["passo"] == E, "código colado com espaço entra e pede o apelido"); check(saved("novo") is not None, "guarda a sessão")
    dup = [x for x in s if x["tela"] == NOVO and x["ruim"] == "1"]; check(dup and "uso" in dup[0]["msg"], "apelido repetido avisa")
    u = c.users.get("arthur@exemplo.com"); prof = c.profiles.get(u["id"], {}); check(s[-1]["tela"] == FECHADA and s[-1]["apelido"] == "Dutch_joo9", f"salva o perfil sem os caracteres proibidos: {s[-1]}")
    check(u["ok"] and u["pw"] == "curtamaisletras" and u["lang"] == "pt", f"conta certa no servidor: {u}"); img = c.files.get(u["id"] + "/avatar.jpg", b""); check(jpeg_size(img) == (256, 256) and prof.get("avatar_path") == u["id"] + "/avatar.jpg", "foto quadrada de 256")
    raw = saved("novo") or b""; tok = next(iter(c.sessions), "-"); check(raw and tok.encode() not in raw and b"arthur@" not in raw and b"curta" not in raw, "arquivo da sessão é cifrado")
    s = run(c, "novo", ["abrir"]); check(s[0]["tela"] == PERFIL and s[0]["apelido"] == "Dutch_joo9" and s[0]["foto"] == "1", "abre de novo já conectado, com a foto"); check(tok not in c.sessions, "o token antigo foi trocado")

def perfil():
    c = Cloud(); c.add("ana@exemplo.com", "senha1234", "Ana"); c.add("b@exemplo.com", "senha1234", "Bia")
    s = run(c, "p1", LOGIN("ana@exemplo.com", "errada123")); check(s[-1]["tela"] == ENTRAR and s[-1]["ruim"] == "1" and s[-1]["entrou"] == "0" and saved("p1") is None, "senha errada não entra")
    s = run(c, "p1", LOGIN("ana@exemplo.com", "senha1234")); check(s[-1]["tela"] == PERFIL and s[-1]["apelido"] == "Ana", "entra e mostra o perfil"); run(c, "p2", LOGIN("ana@exemplo.com", "senha1234"))
    s = run(c, "p1", ["abrir", "clica:0", D("BIA"), E, "clica:0", "tecla:ESC", "clica:0", D("Ana_Nova"), E]); check(s[3]["tela"] == APELIDO and s[3]["ruim"] == "1", "apelido de outra pessoa, mesmo com maiúsculas"); check(s[-1]["tela"] == PERFIL and s[-1]["apelido"] == "Ana_Nova", f"troca o apelido: {s[-1]}")
    s = run(c, "p1", ["abrir", "clica:2", D("errada123"), E, D("outra5678"), E]); check(s[-1]["tela"] == TROCAR and s[-1]["ruim"] == "1" and c.users["ana@exemplo.com"]["pw"] == "senha1234", "senha atual errada não troca")
    s = run(c, "p1", ["abrir", "clica:2", D("senha1234"), E, D("outra5678"), E]); check(s[-1]["tela"] == PERFIL and s[-1]["ruim"] == "0" and c.users["ana@exemplo.com"]["pw"] == "outra5678", "troca a senha")
    s = run(c, "p2", ["abrir"]); check(s[0]["tela"] == INICIO and s[0]["entrou"] == "0" and saved("p2") is None, "o outro PC sai da conta"); check(run(c, "p1", ["abrir"])[0]["tela"] == PERFIL, "este PC continua")
    s = run(c, "p1", ["abrir", "clica:3"]); check(s[-1]["tela"] == INICIO and s[-1]["entrou"] == "0" and saved("p1") is None and not c.sessions, "sair apaga a sessão aqui e no servidor")

def esqueci():
    c = Cloud(); c.add("ana@exemplo.com", "senha1234", "Ana")
    s = run(c, "e1", ["abrir", "clica:1", D("ana@exemplo.com"), "clica:4", E, D(CODE), E, D("curta"), E, D("12"), "tecla:APAGA", "tecla:APAGA", "tecla:APAGA"] + ["tecla:APAGA"] * 5 + [D("senha1234"), E] + ["clica:0"] + ["tecla:APAGA"] * 9 + [D("novinha99"), E])
    check(s[4]["tela"] == NOVA, "pede o código"); check(s[8]["tela"] == NOVA and s[8]["ruim"] == "1" and s[8]["entrou"] == "0", "senha curta não gasta o código")
    i = next(k for k, x in enumerate(s) if x["passo"] == D("senha1234")) + 1; check(s[i]["tela"] == NOVA and "igual" in s[i]["msg"], f"senha repetida avisa: {s[i]}"); check(s[-1]["tela"] == PERFIL and c.users["ana@exemplo.com"]["pw"] == "novinha99", f"depois aceita sem pedir outro código: {s[-1]}")
    c.add("ze@exemplo.com", "senha-antiga", "Ze"); s = run(c, "e4", ["abrir", "clica:1", D("ze@exemplo.com"), "clica:4", E, D(CODE), E, D("senha-antiga"), E, "tecla:ESC"]); check(s[-1]["entrou"] == "0" and s[-1]["tela"] == ENTRAR and saved("e4") is None, f"ESC antes de trocar a senha não entra: {s[-1]}")
    c.add("meio@exemplo.com", "senha1234", ok=False); s = run(c, "e2", LOGIN("meio@exemplo.com", "senha1234") + [D(CODE), E]); check(s[5]["tela"] == CODIGO and s[-1]["tela"] == NOVO and s[-1]["entrou"] == "1", "quem não confirmou recebe outro código")
    s = run(c, "e3", ["abrir", "clica:0", D("ana@exemplo.com"), E, D("qualquer1"), E]); check(s[-1]["tela"] == CRIAR and "já tem conta" in s[-1]["msg"], "e-mail que já tem conta avisa")

def queda():
    c = Cloud(); c.add("ana@exemplo.com", "senha1234", "Ana"); run(c, "q1", LOGIN("ana@exemplo.com", "senha1234")); before = saved("q1")
    s = run(c, "q1", ["abrir", "clica:0", D("Outro"), E], url="http://127.0.0.1:9"); check(s[0]["tela"] == PERFIL and s[0]["apelido"] == "Ana" and saved("q1") == before, "sem internet continua conectado"); check(s[-1]["ruim"] == "1" and "conexão" in s[-1]["msg"], "e avisa quando precisa dela")
    c.sessions.clear(); s = run(c, "q1", ["abrir"]); check(s[0]["tela"] == INICIO and saved("q1") is None, "sessão encerrada no servidor")
    open(os.path.join(TMP, "q1", "conta.dat"), "wb").write(b"lixo"); check(run(c, "q1", ["abrir"])[0]["tela"] == INICIO, "arquivo estragado não trava")
    s = run(c, "q2", ["inicio"]); check(s[0]["tela"] == INICIO, "sem conta, o app abre na tela de login"); check(run(c, "q4", LOGIN("ana@exemplo.com", "senha1234") + ["tecla:ESC", "inicio"])[-1]["tela"] == FECHADA, "com conta, abre direto no app")
    n = len(c.log); s = run(c, "q2", ["inicio", "clica:2"]); check(s[-1]["tela"] == FECHADA and len(c.log) == n, "sem conta, nenhum pedido sai"); check(run(c, "q2", ["inicio"])[0]["tela"] == FECHADA, "quem escolheu continuar sem conta não é perguntado de novo")
    s = run(c, "q3", LOGIN("ana@exemplo.com", "senha1234"), url="http://exemplo.com:80"); check(s[-1]["entrou"] == "0" and len(c.log) == n, "endereço de teste fora deste PC é recusado")

def senha_nao_salva():   # outra pessoa cadastrou o e-mail antes, com a senha dela; a troca falha na hora de confirmar
    c = Cloud(); u = "vitima@exemplo.com"; c.add(u, "senha-do-outro", ok=False); c.fail_password = 2
    s = run(c, "s1", ["abrir", "clica:0", D(u), E, D("minhasenha"), E, D(CODE), E]); check(s[-1]["tela"] == ESQUECI and s[-1]["entrou"] == "0" and s[-1]["ruim"] == "1" and saved("s1") is None, f"sem salvar a senha não entra: {s[-1]}")
    s = run(c, "s2", ["abrir", "clica:1", D(u), "clica:4", E, D(CODE), E, D("minhasenha"), E]); check(c.users[u]["pw"] == "minhasenha" and s[-1]["entrou"] == "1", "esqueci a senha resolve")
    c.add("b@exemplo.com", "senha-do-outro", ok=False); c.fail_password = 1; s = run(c, "s3", ["abrir", "clica:0", D("b@exemplo.com"), E, D("minhasenha"), E, D(CODE), E]); check(s[-1]["tela"] == NOVO and c.users["b@exemplo.com"]["pw"] == "minhasenha", "falha passageira: tenta de novo e entra")

def apagar():
    c = Cloud(); uid = c.add("ana@exemplo.com", "senha1234", "Ana"); foto = bmp(os.path.join(TMP, "alta.bmp"), 200, 500, lambda x: (90, 90, 90))
    s = run(c, "a1", LOGIN("ana@exemplo.com", "senha1234") + ["foto:" + foto, "foto:" + EXE]); check(s[-2]["foto"] == "1" and s[-2]["ruim"] == "0" and uid + "/avatar.jpg" in c.files, "troca a foto pelo perfil"); check(s[-1]["ruim"] == "1", "arquivo que não é imagem avisa")
    s = run(c, "a1", ["abrir", "clica:4", D("errada123"), E]); check(s[-1]["tela"] == APAGAR and "ana@exemplo.com" in c.users and c.files, "senha errada não apaga")
    s = run(c, "a1", ["abrir", "clica:4", D("senha1234"), E]); check(s[-1]["tela"] == INICIO and not c.users and not c.profiles and not c.files and saved("a1") is None and not os.path.exists(os.path.join(TMP, "a1", "foto.jpg")), "apaga conta, perfil e foto, aqui e no servidor")

with ThreadPoolExecutor(6) as ex:   # cada grupo tem o seu servidor e as suas pastas
    for f in [ex.submit(g) for g in (criar, perfil, esqueci, queda, senha_nao_salva, apagar)]:
        try: f.result()
        except Exception as e: bad.append(repr(e)); print("  FALHOU:", type(e).__name__, e)
print(f"telas da conta: {ok} ok, {len(bad)} falha(s)"); sys.exit(bool(bad))
