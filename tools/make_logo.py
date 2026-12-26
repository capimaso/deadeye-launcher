# Desenha o logo do zero (um olho com um X) e grava o contorno em src/olho.inc, o icone em src/app.ico e o logo do README em docs/img/logo.svg.
# Desenho proprio: nada aqui vem de imagem do jogo. Precisa do Pillow: python tools/make_logo.py
import io, math, os, random, struct
from PIL import Image, ImageDraw
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
BACK, CREAM, RED = (18, 15, 13, 255), (236, 230, 218, 255), (172, 22, 20, 255)   # fundo, cor da fonte do titulo e vermelho da pincelada

def noise(seed, step):   # ondulacao suave, repetivel
    r = random.Random(seed); v = [r.uniform(-1, 1) for _ in range(400)]
    def f(x): x /= step; i = int(x); t = x - i; t = t * t * (3 - 2 * t); return v[i % 400] * (1 - t) + v[(i + 1) % 400] * t
    return f
def almond(up, dn, tilt, pw, rough, seed, n=70):   # olho: dois arcos com cantos em ponta
    a, b = noise(seed, 90), noise(seed + 1, 90); top, bot = [], []
    for i in range(n + 1):
        t = i / n; x = 2000 * t; base = tilt * (0.5 - t); s = math.sin(math.pi * t); k = min(1, s * 3)
        top.append((x, base - up * s ** pw * (1 + 0.10 * (0.5 - t)) + a(x) * rough * k)); bot.append((x, base + dn * s ** (pw * 1.05) * (1 + 0.16 * (t - 0.5)) + b(x) * rough * k))
    return top + bot[-2:0:-1]
def stroke(p, q, w0, w1, w2, bend, rough, seed, n=26):   # pincelada: entra grossa, sai fina
    L = math.hypot(q[0] - p[0], q[1] - p[1]); ux, uy = (q[0] - p[0]) / L, (q[1] - p[1]) / L; a, b = noise(seed, 38), noise(seed + 9, 38); A, B = [], []
    for i in range(n + 1):
        t = i / n; w = w0 + (w1 - w0) * min(1, t * 3) if t < 1 / 3 else w1 + (w2 - w1) * (t - 1 / 3) * 1.5; c = bend * math.sin(math.pi * t); x, y = p[0] + ux * L * t - uy * c, p[1] + uy * L * t + ux * c
        A.append((x - uy * (w + a(t * L) * rough), y + ux * (w + a(t * L) * rough))); B.append((x + uy * (w + b(t * L) * rough), y - ux * (w + b(t * L) * rough)))
    return A + B[::-1]
def cross(cx, cy, r, w, seed, k=.95):   # as duas pinceladas do X
    return [stroke((cx - r, cy - r * k), (cx + r * .97, cy + r * k), w * .75, w, w * .55, 14, 9, seed), stroke((cx + r * 1.02, cy - r * k * 1.04), (cx - r * 1.03, cy + r * k * .92), w * .9, w, w * .42, -18, 9, seed + 20)]

EYE = almond(620, 540, 60, .86, 10, 61); TOP = min(y for _, y in EYE); H = round(max(y for _, y in EYE) - TOP)
hole = lambda kx, ky: [(1000 + (x - 1000) * kx, 8 + y * ky) for x, y in almond(620, 540, 60, .86, 10, 71)]   # o vazado: o que sobra em volta e o contorno
fit = lambda pts: [(round(x), round(y - TOP)) for x, y in pts]
EYE, HOLE, MARK = fit(EYE), fit(hole(.80, .74)), [fit(m) for m in cross(1000, 10, 330, 92, 52)]

def draw(n):   # desenha grande e reduz, para a borda ficar lisa
    k = max(4, 2048 // n); s = n * k; im = Image.new("RGBA", (s, s), BACK[:3] + (0,)); d = ImageDraw.Draw(im); d.ellipse((0, 0, s - 1, s - 1), fill=BACK)
    f = s * (0.92 if n <= 24 else 0.86 if n <= 48 else 0.80) / 2000; put = lambda pts: [(s / 2 + (x - 1000) * f, s / 2 + (y - H / 2) * f) for x, y in pts]
    d.polygon(put(EYE), fill=CREAM); d.polygon(put(fit(hole(.72, .62)) if n <= 24 else fit(hole(.76, .68)) if n <= 48 else HOLE), fill=BACK)   # pequeno, o contorno e o X precisam ser mais grossos
    for m in map(put, MARK):
        d.polygon(m, fill=RED)
        if n <= 32: d.line(m + m[:2], fill=RED, width=int(k * 0.35), joint="curve")
    return im.resize((n, n), Image.BOX)

def entry(im):   # ate 64 px em BMP (todo programa le); maior em PNG
    n = im.width
    if n >= 128: b = io.BytesIO(); im.save(b, "PNG", optimize=True); return b.getvalue()
    return struct.pack("<IiiHHIIiiII", 40, n, n * 2, 1, 32, 0, 0, 0, 0, 0, 0) + im.transpose(Image.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA") + bytes((n + 31) // 32 * 4 * n)

def table(name, pts): return "static const POINT %s[] = {\n%s\n};\n" % (name, ",\n".join("    " + ", ".join("{%d,%d}" % p for p in pts[i:i + 14]) for i in range(0, len(pts), 14)))

if __name__ == "__main__":
    open(os.path.join(ROOT, "olho.inc"), "w", encoding="utf-8", newline="\n").write("// O olho do logo em contorno, numa caixa de 2000 de largura. Feito por tools/make_logo.py: mudar la, nao aqui.\n"
        f"static const int OLHO_W = 2000, OLHO_H = {H};\n" + table("OLHO", EYE) + table("OLHO_VAZADO", HOLE) + table("OLHO_X1", MARK[0]) + table("OLHO_X2", MARK[1]))
    f = 0.8 * 256 / 2000; path = lambda p, c: '<path fill="#%02x%02x%02x" d="M%sZ"/>' % (*c[:3], "L".join("%.1f %.1f" % (128 + (x - 1000) * f, 128 + (y - H / 2) * f) for x, y in p))
    open(os.path.join(ROOT, "..", "docs", "img", "logo.svg"), "w", newline="\n").write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256"><circle cx="128" cy="128" r="128" fill="#%02x%02x%02x"/>' % BACK[:3]
        + path(EYE, CREAM) + path(HOLE, BACK) + "".join(path(m, RED) for m in MARK) + "</svg>\n")
    ims = [draw(n) for n in (16, 20, 24, 32, 40, 48, 64, 128, 256)]; data = [entry(i) for i in ims]; off = 6 + 16 * len(ims); head = struct.pack("<HHH", 0, 1, len(ims))
    for i, b in zip(ims, data): head += struct.pack("<BBBBHHII", i.width % 256, i.width % 256, 0, 0, 1, 32, len(b), off); off += len(b)
    open(os.path.join(ROOT, "app.ico"), "wb").write(head + b"".join(data))
