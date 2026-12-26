// ============================================================ animacoes
// Cada valor animado tem uma chave. fade(chave, alvo) devolve o valor de agora: quando o alvo muda, ele parte de onde estava,
// entao da para interromper no meio. Quem nao foi desenhado no quadro anterior ja aparece no lugar, sem animar.
// So ha quadro novo enquanto algo se move (gTwEnd): com o app parado nada e redesenhado.
// Incluido no main.cpp, antes das funcoes de desenho.
#include <unordered_map>
#include <dwmapi.h>

static bool gMotion = true;   // AJUSTES > Animacoes. Desligado, gStill fica ligado e tudo ja aparece no lugar
static unsigned gFrameNo = 10; static double gTwEnd = 0, gEnterAt = -10, gPainted = 0;   // gEnterAt: quando a tela de agora abriu
struct Tw { float from, to; double t0, dur; unsigned seen; };
static std::unordered_map<uint64_t, Tw> gTw;

static uint64_t kid(const std::wstring& s, uint64_t n = 0) { uint64_t h = 1469598103934665603ull ^ (n * 0x9E3779B97F4A7C15ull); for (wchar_t c : s) h = (h ^ c) * 1099511628211ull; return h ^ (h >> 29); }
static void wake(double dur) { gTwEnd = std::max(gTwEnd, now() + dur); }
static float twVal(const Tw& t) { double k = (now() - t.t0) / t.dur; return k >= 1 ? t.to : t.from + (t.to - t.from) * swift((float)k); }
static float fade(uint64_t k, float to, double dur = 0.16, float born = NAN) {   // born: valor de quem acabou de aparecer
    if (gStill) return to; auto it = gTw.find(k);
    if (it == gTw.end() || it->second.seen + 1 < gFrameNo) { bool grow = born == born && born != to; gTw[k] = {grow ? born : to, to, now(), grow ? dur : 0.001, gFrameNo}; if (grow) wake(dur); return grow ? born : to; }
    Tw& t = it->second; t.seen = gFrameNo; if (t.to != to) { t.from = twVal(t); t.to = to; t.t0 = now(); t.dur = dur; wake(dur); } return twVal(t);
}
static float glide(uint64_t k, float to, double dur = 0.22) { return fade(k, to, dur); }   // posicao e tamanho
static float enterK(int n) { if (gStill) return 1; double t = (now() - gEnterAt - 0.03 * std::min(n, 9)) / 0.3; return t <= 0 ? 0.f : t >= 1 ? 1.f : swift((float)t); }   // entrada da tela, um item depois do outro
static float steps(float v) { return roundf(v * 6) / 6; }   // para cor de imagem guardada: poucas variacoes

static bool smoothNow() {   // algo se move agora
    bool a = now() < gTwEnd; for (Anim* x : {&aOpen, &aScroll, &aModal, &aConta, &aScene, &aPress}) a |= x->live();
    double t = now() - gToastStart; return a || t < 0.3 || (t > 2.65 && t < 3.3);
}

// ------------------------------------------------------------ pecas: mover e misturar um pedaco da tela
struct Shift { HDC dc; POINT o; Shift(HDC d, float x, float y) : dc(d) { OffsetViewportOrgEx(d, (int)lroundf(x), (int)lroundf(y), &o); } ~Shift() { SetViewportOrgEx(dc, o.x, o.y, nullptr); } };
static HDC& sheet(HDC& dc) { if (!dc) { void* b; makeDib(W, H, &b, &dc); } return dc; }   // copia do tamanho da janela, criada so quando precisa
static HDC gScene, gPrev, gUnder[2]; static int gDepth = 0;   // gScene: conteudo do ultimo quadro, sem as barras; gPrev: a tela que esta saindo
static void over(HDC dc, RECT r, HDC src, int sx, int sy, float a) {   // mistura um pedaco opaco
    int w = r.right - r.left, h = r.bottom - r.top; if (a <= 0 || w <= 0 || h <= 0) return; if (a >= 1) { BitBlt(dc, r.left, r.top, w, h, src, sx, sy, SRCCOPY); return; }
    if (mixArea(dc, r, src, sx, sy, 0, (int)lroundf(a * 255))) return;
    BLENDFUNCTION bf{AC_SRC_OVER, 0, (BYTE)lroundf(a * 255), 0}; AlphaBlend(dc, r.left, r.top, w, h, src, sx, sy, w, h, bf);
}
struct Group {   // tudo que for desenhado enquanto ele existir aparece com a opacidade k
    HDC dc; RECT r{}; POINT o{}; float k; int d = -1;
    Group(HDC c, RECT area, float k1) : dc(c), k(k1) {
        if (k >= 0.999f || gDepth >= 2) return; GetViewportOrgEx(dc, &o); OffsetRect(&area, o.x, o.y); RECT all = {0, 0, W, H}; if (!IntersectRect(&r, &area, &all)) return;
        d = gDepth++; BitBlt(sheet(gUnder[d]), r.left, r.top, r.right - r.left, r.bottom - r.top, dc, r.left - o.x, r.top - o.y, SRCCOPY); }
    ~Group() { if (d < 0) return; --gDepth; RECT q = r; OffsetRect(&q, -o.x, -o.y); over(dc, q, gUnder[d], r.left, r.top, 1 - k); }
};
struct Cross { uint64_t h = 0; unsigned seen = 0; Anim a; };
static void cross(HDC dc, Cross& c, RECT r, uint64_t h) {   // o conteudo desta area mudou: o antigo some por cima do novo
    if (gStill) return; bool was = c.seen + 1 >= gFrameNo, busy = aScene.live(); if (!was || busy) c.a.on = false;
    else if (h != c.h) { BitBlt(sheet(gPrev), r.left, r.top, r.right - r.left, r.bottom - r.top, sheet(gScene), r.left, r.top, SRCCOPY); c.a.go(0, 1, 0.2); wake(0.2); }
    c.h = h; c.seen = gFrameNo; if (c.a.live()) over(dc, r, gPrev, r.left, r.top, 1 - c.a.val());
}
static void drawInk(HDC dc, int id, RECT r, int bw, int bh, int alpha = 255);   // arte.inc: pincelada esticada a partir do tamanho bw x bh
