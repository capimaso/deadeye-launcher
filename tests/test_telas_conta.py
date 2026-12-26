#!/usr/bin/env python3
# Telas da conta de ponta a ponta: abre o exe de verdade no modo --shot, digita nos campos e conversa com o servidor falso deste PC.
# Nao usa a internet, nem o jogo, nem os dados do app instalado. Uso: python tests/test_telas_conta.py  (depois do build.sh; so no Windows)
import glob, os, re, struct, subprocess, sys, tempfile, zlib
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

def run(cloud, pc, steps, url=None, extra=()):   # devolve o estado depois de cada passo
    global runs; runs += 1; d = os.path.join(TMP, pc); os.makedirs(d, exist_ok=True); shot = os.path.join(TMP, f"{pc}-{runs}.bmp")
    a = [EXE, "--shot", shot, "--appdata", d, "--lang", "pt", "--scale", "1", "--nuvem", url or cloud.url, *extra]
    for s in steps: a += ["--conta", s]
    subprocess.run(a, timeout=60); out = []
    for l in open(shot + ".conta.txt", encoding="utf-8").read().splitlines():
        f = l.split("|"); v = dict(x.split("=", 1) for x in f[1:7]); out.append({**v, "tela": int(v["tela"]), "passo": f[0], "msg": f[7], **dict(x.split("=", 1) for x in f[8:])})
    return out
def saved(pc): p = os.path.join(TMP, pc, "conta.dat"); return open(p, "rb").read() if os.path.exists(p) else None
def bmp(path, w, h, rgb):   # imagem simples, sem depender de biblioteca
    row = b"".join(bytes(rgb(x / w)[::-1]) for x in range(w)); row += b"\0" * (-len(row) % 4)
    open(path, "wb").write(struct.pack("<2sIHHIIiiHHIIiiII", b"BM", 54 + len(row) * h, 0, 0, 54, 40, w, h, 1, 24, 0, len(row) * h, 0, 0, 0, 0) + row * h); return path
def pixels(path):   # (x, y) -> (r, g, b) de uma foto da janela
    b = open(path, "rb").read(); off, w, h, bits = struct.unpack("<I", b[10:14])[0], *struct.unpack("<ii", b[18:26]), struct.unpack("<H", b[28:30])[0]; n = bits // 8; row = (w * n + 3) // 4 * 4
    return lambda x, y: b[(p := off + (y if h < 0 else h - 1 - y) * row + x * n):p + 3][::-1]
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

def logo():   # o olho antes do nome, na cor da letra, com o X no vermelho da pincelada
    run(Cloud(), "g1", ["aba:sessao"]); at = pixels(glob.glob(os.path.join(TMP, "g1-*.bmp"))[0]); box = [at(x, y) for x in range(46, 112) for y in range(36, 84)]
    cream = sum(max(abs(a - b) for a, b in zip(p, (236, 230, 218))) < 6 for p in box); red = sum(p[0] > 150 and p[1] < 40 for p in box); check(cream > 400 and red > 120, f"olho ao lado do nome: {cream} claros, {red} vermelhos")

def estado():   # estado dos mods na aba MODS: vermelho sem mods, verde com mods, amarelo guardados
    g = os.path.join(TMP, "Jogo"); os.makedirs(os.path.join(g, "x64")); [open(os.path.join(g, n), "wb").write(b"\0" * z) for n, z in (("RDR2.exe", 2 << 20), ("a.rpf", 1), ("b.rpf", 1))]; d = os.path.join(TMP, "st"); os.makedirs(d)
    s = run(Cloud(), "st", ["aba:mods"]); check(s[0]["estado"] == "", f"sem a pasta do jogo não diz nada: {s[0]['estado']}"); open(os.path.join(d, "config.txt"), "w", encoding="utf-8").write("jogo\t" + g + "\n")
    def see(want, rgb, *core):
        for f in glob.glob(os.path.join(TMP, "st-*.bmp")): os.remove(f)
        s = run(Cloud(), "st", ["aba:mods"], extra=core); at = pixels(glob.glob(os.path.join(TMP, "st-*.bmp"))[0]); n = sum(max(abs(a - b) for a, b in zip(at(x, y), rgb)) < 8 for x in range(500, 680) for y in range(120, 152)); m = sum(at(x, y)[0] > 200 for x in range(960, 1180) for y in range(26, 48))
        check(s[0]["estado"] == want and n > 60 and m == 0, f"{want}: {s[0]['estado']}, {n} pontos da cor, {m} no topo")
    see("MODS NÃO INSTALADOS", (220, 52, 44)); open(os.path.join(g, "solto.asi"), "wb").write(b"x"); see("MODS INSTALADOS", (128, 176, 92)); see("MODS GUARDADOS", (206, 176, 108), "--core", "salvar"); see("MODS INSTALADOS", (128, 176, 92), "--core", "restaurar")

def janela():   # copiar e colar nas caixas de texto, perfil acima das abas e pastas em AJUSTES
    c = Cloud(); c.add("ana@exemplo.com", "senha1234", "Ana")
    s = run(c, "j1", ["aba:sessao", "senha", "colar:  Meu-Codigo 77\r\n", "ctrl:C", "colar:Sessão privada no Red Dead Online\r\nCódigo: abc123\r\n\r\nAba SESSÃO: digite", "tecla:APAGA"])
    check(s[2]["campo"] == "meucodigo77" and s[3]["copiado"] == "meucodigo77", f"cola só o que o código aceita, e copia: {s[2]['campo']}"); check(s[4]["campo"] == "abc123", f"colar o convite inteiro pega só o código: {s[4]['campo']}"); check(s[5]["campo"] == "abc12", "apagar continua funcionando")
    s = run(c, "j1", ["aba:sessao", "anotar", "colar:John Marston"]); check(s[2]["campo"] == "John Marston", "cola no nome do convidado")
    s = run(c, "j1", ["aba:ajustes", "perfil"]); check("Conta" not in s[0]["itens"] and "Alterar pasta do jogo" in s[0]["itens"] and "Pasta de mods" in s[0]["itens"], f"pastas em AJUSTES, conta fora: {s[0]['itens']}"); check(s[1]["tela"] == INICIO, "o perfil acima das abas abre a tela de entrar")
    s = run(c, "j1", LOGIN("ana@exemplo.com", "senha1234") + ["tecla:ESC", "perfil"]); check(s[-2]["tela"] == FECHADA and s[-1]["tela"] == PERFIL, "com conta, o perfil acima das abas abre o perfil")

def amigos():   # abas AMIGOS e PEDIDOS
    c = Cloud(); ana = c.add("ana@exemplo.com", "senha1234", "Ana"); joh = c.add("j@exemplo.com", "x", "John_Marston"); c.add("k@exemplo.com", "x", "Johnny"); dut = c.add("d@exemplo.com", "x", "Dutch"); mic = c.add("m@exemplo.com", "x", "Micah")
    foto = bmp(os.path.join(TMP, "am.bmp"), 64, 64, lambda x: (200, 40, 30)); S = lambda n: "seleciona:" + n
    s = run(c, "m1", ["aba:amigos", "acao:0", "tecla:ESC", "aba:pedidos"]); check(s[0]["itens"] == "Entrar ou criar conta" and s[1]["tela"] == INICIO and s[3]["itens"] == "Entrar ou criar conta" and not c.log, f"sem conta as duas abas só oferecem entrar, sem internet: {s[0]['itens']}")
    c.friends = [[ana, joh, "accepted"], [dut, ana, "pending"]]; c.online[joh] = ("jogando", True)
    s = run(c, "m1", LOGIN("ana@exemplo.com", "senha1234") + ["tecla:ESC", "aba:amigos"]); f = s[-1]; check(f["itens"] == "Apelido;John_Marston" and f["marcas"] == ";JOGANDO" and f["pedidos"] == "1", f"amigo online e contador de pedidos: {f['itens']} {f['marcas']} {f['pedidos']}")
    check(c.beats.get(ana) == ("app", False), f"avisa que está no app: {c.beats}")
    s = run(c, "m1", ["aba:amigos", D("q"), D("e"), D("!"), "tecla:APAGA", "tecla:APAGA", D("joh"), "procura"]); check(s[1]["procura"] == "q" and s[2]["procura"] == "qe" and s[3]["procura"] == "qe", "Q e E são letras no campo de procurar"); f = s[-1]
    check(f["itens"] == "Apelido;John_Marston;Johnny;John_Marston" and f["marcas"] == ";AMIGO;ADICIONAR;JOGANDO", f"acha pelo começo do apelido: {f['itens']} {f['marcas']}")
    s = run(c, "m1", ["aba:amigos", "colar:johnny", E, S("Johnny"), "acao:0"]); check(s[2]["marcas"].startswith(";ADICIONAR") and s[4]["marcas"].startswith(";PEDIDO ENVIADO") and any(x[2] == "pending" and x[0] == ana for x in c.friends), f"cola, procura e manda o pedido: {s[4]['marcas']}")
    s = run(c, "m1", ["aba:pedidos", S("Johnny"), "acao:0"]); check(s[0]["itens"] == "Dutch;Johnny" and s[2]["itens"] == "Dutch", f"cancela o pedido enviado: {s[0]['itens']} -> {s[2]['itens']}")
    s = run(c, "m1", ["aba:pedidos", S("Dutch"), "acao:0", "aba:amigos"]); check([dut, ana, "accepted"] in c.friends and s[2]["pedidos"] == "0" and s[3]["itens"] == "Apelido;John_Marston;Dutch", f"aceita o pedido: {s[3]['itens']}")
    c.friends.append([mic, ana, "pending"]); s = run(c, "m1", ["aba:pedidos", S("Micah"), "acao:1"]); check(not any(mic in x for x in c.friends) and s[2]["pedidos"] == "0", "recusa o pedido")
    s = run(c, "m1", ["aba:amigos", S("Dutch"), E, E, "tecla:ESC"]); check(any(dut in x for x in c.friends), "ENTER duas vezes ou ESC não remove o amigo"); s = run(c, "m1", ["aba:amigos", S("Dutch"), "acao:1", "tecla:R"]); check(not any(dut in x for x in c.friends) and s[-1]["itens"] == "Apelido;John_Marston", "remove o amigo depois de confirmar")
    s = run(c, "m1", ["aba:amigos", D("zzzz"), E]); check("Ninguém com esse apelido" in s[-1]["itens"], "avisa quando não acha ninguém"); s = run(c, "m1", ["aba:amigos", D("joh"), "tempo:900"]); check("Johnny" in s[-1]["itens"], "procura sozinho quando a pessoa para de digitar")
    s = run(c, "m1", ["aba:amigos", D("joh"), E, "seleciona:John_Marston", "aba:amigos"]); check(s[3]["sel2"] == s[4]["sel2"] == "3", f"o amigo que também está na busca continua escolhido: {s[3]['sel2']}"); s = run(c, "m1", ["aba:amigos"], url="http://127.0.0.1:9"); check("Sem conexão" in s[0]["itens"], f"sem internet avisa: {s[0]['itens']}")
    s = run(c, "m1", ["abrir", "clica:3", "tecla:ESC", "aba:amigos", "aba:pedidos"]); check(s[3]["itens"] == "Entrar ou criar conta" and s[3]["pedidos"] == "0", "sair da conta limpa a lista de amigos")

def jogo(pc, mods=()):   # jogo falso ja escolhido neste "PC"; devolve o caminho do startup.meta
    g = os.path.join(TMP, "Jogo-" + pc); os.makedirs(os.path.join(g, "x64")); [open(os.path.join(g, n), "wb").write(b"\0" * z) for n, z in (("RDR2.exe", 2 << 20), ("a.rpf", 1), ("b.rpf", 1), *((m, 1) for m in mods))]
    d = os.path.join(TMP, pc); os.makedirs(d, exist_ok=True); open(os.path.join(d, "config.txt"), "w", encoding="utf-8").write("jogo\t" + g + "\n"); return os.path.join(g, "x64", "data", "startup.meta")

def convites():   # convidar, aceitar, recusar, sessao que muda e avisos do Windows
    c = Cloud(); ana = c.add("ana@exemplo.com", "senha1234", "Ana"); joh = c.add("joh@exemplo.com", "senha1234", "John_Marston"); dut = c.add("dut@exemplo.com", "senha1234", "Dutch"); S = lambda n: "seleciona:" + n
    c.friends = [[ana, joh, "accepted"], [dut, ana, "accepted"]]; ma, mj, md = jogo("ca"), jogo("cj"), jogo("cd", ["solto.asi"])
    s = run(c, "cz", ["aba:convites"]); check(s[0]["itens"] == "Entrar ou criar conta" and not c.log, "sem conta a aba só oferece entrar, sem internet")
    for pc, m in (("ca", "ana"), ("cj", "joh"), ("cd", "dut")): run(c, pc, LOGIN(m + "@exemplo.com", "senha1234"))
    s = run(c, "ca", ["aba:convites", "aba:amigos", S("John_Marston")]); check("Nenhum convite recebido" in s[0]["itens"], f"sem convites diz isso: {s[0]['itens']}"); check(s[2]["botoes"] == "CONVIDAR PARA A SESSÃO;REMOVER AMIGO", f"amigo pode ser convidado: {s[2]['botoes']}")
    check(not c.rooms and not os.path.exists(ma), "nada vai para o servidor antes do convite")
    s = run(c, "ca", ["aba:amigos", S("John_Marston"), "acao:0", "tecla:ESC"]); check("John_Marston" in s[2]["modal"] and not c.rooms and not os.path.exists(ma), f"sem sessão, pergunta antes de criar: {s[2]['modal']}")
    s = run(c, "ca", ["aba:amigos", S("John_Marston"), "acao:0", E, "aba:convites"]); code = s[3]["codigo"]; check(len(code) >= 8 and c.rooms.get(ana, {}).get("code") == code and os.path.exists(ma) and code in open(ma, encoding="utf-8").read(), f"cria a sessão com código sorteado e convida: {s[3]['toast']}")
    check(s[3]["botoes"] == "CANCELAR CONVITE;REMOVER AMIGO" and s[4]["itens"] == "Nenhum convite recebido;John_Marston", f"mostra o convite enviado: {s[3]['botoes']} {s[4]['itens']}")
    s = run(c, "ca", ["aba:convites", S("John_Marston"), "acao:0"]); check(not c.invites and s[2]["itens"] == "Nenhum convite recebido", "cancela o convite"); run(c, "ca", ["aba:amigos", S("John_Marston"), "acao:0", S("Dutch"), "acao:0"]); check(len(c.invites) == 2, f"com a sessão pronta convida direto: {len(c.invites)}")
    # quem recebe
    s = run(c, "cj", ["aba:convites", S("Ana")]); check(s[1]["itens"] == "Ana" and s[1]["convites"] == "1" and s[1]["botoes"] == "ACEITAR;RECUSAR" and s[1]["aviso"] == "", f"recebe com ACEITAR e RECUSAR, e o que já estava lá não avisa: {s[1]['botoes']} {s[1]['aviso']}")
    s = run(c, "cd", ["aba:convites", S("Ana"), "acao:0"]); check(s[1]["botoes"] == "IR PARA MODS;RECUSAR" and s[2]["aba"] == "2" and dut not in c.members and not os.path.exists(md), f"com mods não aceita, leva para MODS: {s[1]['botoes']}")
    s = run(c, "cd", ["aba:convites", S("Ana"), "acao:1"]); check(s[2]["convites"] == "0" and any(i["para"] == dut and i["status"] == "declined" for i in c.invites), "com mods ainda dá para recusar")
    s = run(c, "cj", ["aba:convites", S("Ana"), "acao:0"]); check(c.members.get(joh) == ana and os.path.exists(mj) and code in open(mj, encoding="utf-8").read() and s[2]["aba"] == "0" and s[2]["codigo"] == code and s[2]["convites"] == "0", f"aceitar cria o arquivo com o código: {s[2]['toast']} {s[2]['modal']}")
    check("Ana" in s[2]["itens"], f"a aba SESSÃO mostra quem está nela: {s[2]['itens']}"); s = run(c, "cj", ["aba:amigos", S("Ana")]); check("CONVIDAR" not in s[1]["botoes"], f"não convida quem criou a sessão: {s[1]['botoes']}")
    s = run(c, "ca", ["aba:sessao", "aba:amigos", S("Dutch")]); check("John_Marston" in s[0]["itens"] and s[2]["botoes"].startswith("CONVIDAR"), f"o dono vê quem entrou, e pode convidar de novo quem recusou: {s[0]['itens']}")
    # o codigo muda
    c.rooms[ana]["code"] = "outro12345"; s = run(c, "cj", ["aba:sessao"]); check(s[0]["codigo"] == "outro12345", f"o código novo chega sozinho: {s[0]['codigo']} {s[0]['toast']}")
    s = run(c, "ca", ["aba:sessao"]); check(s[0]["codigo"] == "outro12345", "no dono também"); s = run(c, "ca", ["aba:sessao", "senha", D("trocado99"), E, "tempo:300"]); check(c.rooms[ana]["code"] == "trocado99", f"trocar o código no PC do dono muda no servidor: {c.rooms}")
    c.on_room = [None, lambda: c.rooms[ana].update(code="girou5555")]; s = run(c, "ca", ["aba:amigos", S("Dutch"), "acao:0"]); check(c.rooms[ana]["code"] == "girou5555" and s[2]["codigo"] == "girou5555" and any(i["para"] == dut and i["status"] == "pending" for i in c.invites), f"convidar não traz de volta o código que o servidor acabou de trocar: {c.rooms[ana]['code']} {s[2]['codigo']}")
    s = run(c, "ca", ["aba:sessao", S("John_Marston"), "acao:0", "tecla:T"]); check(joh not in c.members and c.rooms[ana]["code"] != "trocado99" and s[3]["codigo"] == c.rooms[ana]["code"], f"tirar alguém troca o código: {s[3]['modal']} {s[3]['codigo']}")
    s = run(c, "cj", ["aba:sessao"]); check(s[0]["codigo"] == "" and not os.path.exists(mj), f"quem foi tirado volta ao público: {s[0]['toast']}")
    # codigo digitado a mao nunca e apagado nem enviado
    run(c, "cj", ["aba:sessao", "senha", D("meuproprio"), E]); s = run(c, "cj", ["aba:sessao"]); check(s[0]["codigo"] == "meuproprio" and joh not in c.rooms, "código próprio fica como está e não vai para o servidor")
    c.invites = [{"id": "44444444-4444-4444-4444-444444444444", "de": ana, "para": joh, "status": "pending"}]; s = run(c, "cj", ["aba:convites", S("Ana"), "acao:0", "tecla:ESC", "acao:0", E]); check("Ana" in s[2]["modal"] and s[3]["codigo"] == "meuproprio" and s[5]["codigo"] == c.rooms[ana]["code"], f"com sessão ligada pergunta antes de trocar: {s[2]['modal']} {s[5]['modal']}")
    s = run(c, "ca", ["aba:sessao", S("Sessão privada"), "tecla:DEL", "tempo:300"]); check(ana not in c.rooms and s[2]["codigo"] == "", "voltar ao público encerra a sessão"); s = run(c, "cj", ["aba:sessao"]); check(s[0]["codigo"] == "", f"e quem estava nela volta também: {s[0]['toast']}")
    # convite cancelado na hora
    run(c, "ca", ["aba:amigos", S("John_Marston"), "acao:0", E]); c.on_answer = c.invites.clear; s = run(c, "cj", ["aba:convites", S("Ana"), "acao:0"]); c.on_answer = None; check("não vale mais" in s[2]["modal"] and s[2]["codigo"] == "" and not os.path.exists(mj), f"convite cancelado na hora: explica e não cria nada: {s[2]['modal']}")
    # avisos
    c2 = Cloud(); a2 = c2.add("ana@exemplo.com", "senha1234", "Ana"); j2 = c2.add("j@exemplo.com", "x", "John_Marston"); d2 = c2.add("d@exemplo.com", "x", "Dutch"); c2.friends = [[a2, j2, "accepted"]]; run(c2, "cv", LOGIN("ana@exemplo.com", "senha1234")); jogo("cv")
    c2.on_beat = [None, lambda: c2.friends.append([d2, a2, "pending"]), None, lambda: (c2.rooms.update({j2: {"id": "33333333-3333-3333-3333-333333333333", "code": "abcd1234"}}), c2.invites.append({"id": "44444444-4444-4444-4444-444444444444", "de": j2, "para": a2, "status": "pending"}))]
    s = run(c2, "cv", ["aba:ajustes", "pulso", "aviso", "aba:ajustes", "pulso", "pulso", "aviso"]); av = [x["aviso"] for x in s]
    check(av[0] == "" and "Dutch" in av[1], f"avisa o pedido novo: {av}"); check(s[2]["aba"] == "4" and s[2]["itens"].split(";")[int(s[2]["sel2"])] == "Dutch", f"o clique abre o pedido: {s[2]['aba']}"); check(any("John_Marston" in x for x in av[4:]) and s[-1]["aba"] == "1" and s[-1]["itens"] == "John_Marston", f"avisa o convite, e o clique abre CONVITES: {av} {s[-1]['aba']}")

def png(n):   # imagem preta de n x n: pesa pouco e abre enorme
    z = zlib.compressobj(9); d = b"".join(z.compress(bytes(1 + n)) for _ in range(n)) + z.flush(); ch = lambda t, b: struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b))
    return b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 0, 0, 0, 0)) + ch(b"IDAT", d) + ch(b"IEND", b"")
def rostos():   # foto de amigo vem da internet: so abre JPEG ou PNG de tamanho normal
    c = Cloud(); ana = c.add("ana@exemplo.com", "senha1234", "Ana"); bm = open(bmp(os.path.join(TMP, "r.bmp"), 64, 64, lambda x: (200, 40, 30)), "rb").read()
    for nome, img in (("Normal", png(256)), ("Limite", png(1024)), ("Grande", png(1025)), ("Enorme", png(12000)), ("Outro_tipo", bm)):
        u = c.add(nome + "@x.com", "x", nome); c.friends.append([ana, u, "accepted"]); c.profiles[u]["avatar_path"] = u + "/avatar.jpg"; c.files[u + "/avatar.jpg"] = img; assert len(img) < 512 * 1024
    s = run(c, "rs", LOGIN("ana@exemplo.com", "senha1234") + ["tecla:ESC", "aba:amigos", "pulso", "tempo:300"]); check(s[-1]["rostos"] == "2", f"só as fotos de amigo de tamanho normal abrem: {s[-1]['rostos']} de 5")

def so32():   # um texto do registro deste Windows que so existe na parte de 32 bits (so leitura)
    import winreg as w
    def val(k, n, bits):
        try:
            with w.OpenKey(w.HKEY_LOCAL_MACHINE, k, 0, w.KEY_READ | bits) as h: return w.QueryValueEx(h, n)
        except OSError: return None
    todo = [r"SOFTWARE\Microsoft", "SOFTWARE"]
    while todo:
        k = todo.pop()
        try: h = w.OpenKey(w.HKEY_LOCAL_MACHINE, k, 0, w.KEY_READ | w.KEY_WOW64_32KEY)
        except OSError: continue
        with h:
            subs, vals, _ = w.QueryInfoKey(h)
            for i in range(vals):
                n, v, t = w.EnumValue(h, i)
                if n and t == w.REG_SZ and v and v.isascii() and v.isprintable() and "|" not in n + v and ";" not in v and v == v.strip() and val(k, n, w.KEY_WOW64_64KEY) is None: return k, n, v
            if k.count("\\") < 4: todo += [k + "\\" + w.EnumKey(h, i) for i in range(subs)]
    raise RuntimeError("nenhum valor so de 32 bits neste Windows")

def jogar():   # botao de abrir o jogo: no modo de teste so anota o que abriria
    jogo("jg"); g = os.path.join(TMP, "Jogo-jg"); c = Cloud(); s = run(c, "jg", ["aba:mods", "jogar", "jogar", "jogo:1", "jogar", "jogo:0", "jogar"])
    check(s[0]["jogar"] == "JOGAR", f"botão pronto: {s[0]['jogar']}"); check(s[1]["abriu"] == "1 " + os.path.join(g, "RDR2.exe") and s[1]["jogar"] == "JOGAR" and s[1]["toast"] == "ABRINDO O JOGO", f"abre o RDR2.exe: {s[1]['abriu']} {s[1]['toast']}"); check(s[2]["abriu"][0] == "1", "clicar de novo enquanto abre não abre duas vezes")
    check(s[3]["jogar"] == "JOGO ABERTO" and s[4]["abriu"][0] == "1", f"com o jogo aberto avisa e não abre outro: {s[3]['jogar']}"); check(s[6]["abriu"][0] == "2" and not c.log, "fechou o jogo: volta a abrir, e nada vai para a internet")
    r = os.path.join(TMP, "Launcher"); os.makedirs(r); open(os.path.join(r, "Launcher.exe"), "wb").write(b"x"); quer = f'{r}\\Launcher.exe -minmodeApp=rdr2'
    s = run(c, "jg", ["rockstar:" + r, "jogar"]); check(s[1]["abriu"] == "1 pelo Windows: " + quer, f"jogo da Rockstar abre pelo launcher: {s[1]['abriu']}")
    s = run(c, "jg", ["rockstar:" + r, "protegida:1", "launcher:normal", "jogar"]); check(s[3]["abriu"] == "1 pelo Windows: " + quer, f"sem mods não pede administrador: {s[3]['abriu']}")
    jogo("jm", mods=("dinput8.dll",)); s = run(c, "jm", ["rockstar:" + r, "jogar"]); check(s[1]["abriu"] == "1 pelo Windows: " + quer, f"com mods em pasta comum não pede administrador: {s[1]['abriu']}")
    s = run(c, "jm", ["rockstar:" + r, "protegida:1", "jogar"]); check(s[2]["abriu"] == "1 administrador: " + quer, f"com mods em pasta protegida o launcher abre como administrador: {s[2]['abriu']}")
    s = run(c, "jm", ["rockstar:" + r, "protegida:1", "launcher:admin", "jogar"]); check(s[3]["abriu"] == "1 administrador: " + quer, f"launcher já aberto como administrador serve: {s[3]['abriu']}")
    s = run(c, "jm", ["rockstar:" + r, "protegida:1", "launcher:normal", "jogar"]); check(s[3]["abriu"] == "0 " and "Feche o launcher" in s[3]["modal"], f"launcher aberto sem administrador: pede para fechar, em vez de o jogo cair: {s[3]['abriu']} {s[3]['modal']}")
    s = run(c, "jg", ["rockstar:" + r, "adm:1", "jogar"]); check(s[2]["abriu"] == "1 pelo Windows: " + quer, f"com o app como administrador, o jogo abre sem essa permissão: {s[2]['abriu']}")
    k, n, v = so32(); s = run(c, "jg", [f"registro:{k}|{n}"]); check(s[0]["abriu"] == "0 " + v, f"lê do registro o que só existe na parte de 32 bits, onde fica o launcher da Rockstar: {k} {n}: {s[0]['abriu']}")
    s = run(c, "jv", ["aba:sessao", "jogar"]); check(s[1]["abriu"] == "0 " and "pasta do jogo" in s[1]["modal"], f"sem a pasta do jogo pede para escolher: {s[1]['modal']}")
    st = os.path.join(TMP, "Steam", "steamapps"); jogo("js"); os.makedirs(st + "/common"); os.rename(os.path.join(TMP, "Jogo-js"), st + "/common/Red Dead Redemption 2"); open(st + "/appmanifest_1174180.acf", "w").write('"AppState" {\n"installdir"\t"Red Dead Redemption 2"\n}'); open(os.path.join(TMP, "js", "config.txt"), "w", encoding="utf-8").write("jogo\t" + os.path.join(st, "common", "Red Dead Redemption 2") + "\n")
    s = run(c, "js", ["jogar"]); check(s[0]["abriu"] == "1 steam://rungameid/1174180", f"jogo da Steam abre pela Steam: {s[0]['abriu']}")

with ThreadPoolExecutor(6) as ex:   # cada grupo tem o seu servidor e as suas pastas
    for f in [ex.submit(g) for g in (criar, perfil, esqueci, queda, senha_nao_salva, apagar, janela, amigos, convites, rostos, jogar, logo, estado)]:
        try: f.result()
        except Exception as e: bad.append(repr(e)); print("  FALHOU:", type(e).__name__, e)
print(f"telas da conta: {ok} ok, {len(bad)} falha(s)"); sys.exit(bool(bad))
