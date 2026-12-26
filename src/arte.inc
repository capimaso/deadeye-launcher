// ============================================================ imagens, icones e pecas de desenho das telas
// As fotos e as pinceladas ficam embutidas no exe (art/). Cada uma e lida pelo WIC do Windows no tamanho certo e guardada.
// Incluido depois do nuvem.inc (Com<> e wicFactory).
static const COLORREF C_LINE = RGB(55, 49, 42), C_EDGE = RGB(132, 122, 105), C_SOFT = RGB(167, 159, 143), C_TEXT = RGB(214, 207, 194), C_INK = RGB(18, 15, 13), C_WARM = RGB(255, 246, 234),
                      C_ALERT = RGB(240, 122, 104), C_LEAF = RGB(165, 203, 130), C_BAR = RGB(10, 8, 7), C_BOX = RGB(21, 17, 15);

static HBITMAP art(int id, int w, int h) {   // imagem embutida, do tamanho pedido, premultiplicada
    static std::map<std::vector<int>, HBITMAP> made; auto it = made.find({id, w, h}); if (it != made.end()) return it->second;
    HBITMAP& out = made[{id, w, h}]; out = nullptr; HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA); if (!r || w < 1 || h < 1) return nullptr;
    Com<IWICImagingFactory> f; Com<IWICStream> st; Com<IWICBitmapDecoder> d; Com<IWICBitmapFrameDecode> fr; Com<IWICFormatConverter> k; Com<IWICBitmapScaler> s;
    if (!wicFactory(f) || FAILED(f->CreateStream(&st)) || FAILED(st->InitializeFromMemory((BYTE*)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r))) || FAILED(f->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrame(0, &fr))
        || FAILED(f->CreateFormatConverter(&k)) || FAILED(k->Initialize(fr, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(f->CreateBitmapScaler(&s)) || FAILED(s->Initialize(k, w, h, WICBitmapInterpolationModeFant))) return nullptr;
    void* bits; HBITMAP b = makeDib(w, h, &bits); if (FAILED(s->CopyPixels(nullptr, w * 4, w * h * 4, (BYTE*)bits))) { DeleteObject(b); return nullptr; }
    return out = b;
}
static void drawArt(HDC dc, int id, RECT r, int alpha) { int w = r.right - r.left, h = r.bottom - r.top; if (HBITMAP b = art(id, w, h)) blendBmp(dc, r.left, r.top, w, h, b, w, h, alpha); }
static void drawInk(HDC dc, int id, RECT r, int bw, int bh, int alpha) { if (r.right > r.left && alpha > 0) if (HBITMAP b = art(id, bw, bh)) blendBmp(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, b, bw, bh, alpha); }
static void drawPhoto(HDC dc, int id, float a) {   // foto do Inicio, na janela toda
    HBITMAP b = art(id, W, H); if (!b) return; HDC m = CreateCompatibleDC(dc); HGDIOBJ o = SelectObject(m, b); over(dc, RECT{0, 0, W, H}, m, 0, 0, a); SelectObject(m, o); DeleteDC(m);
}
static void buildBackground() { if (gBg) { DeleteDC(gBg); DeleteObject(gBgBmp); } gBgBmp = makeDib(W, H, &gBgBits, &gBg); drawArt(gBg, IDR_FUNDO, RECT{0, 0, W, H}); }   // couro escuro
static HBITMAP shrink(HBITMAP src, int w, int h) {   // reduz pela media da area: o AlphaBlend sozinho deixa a foto serrilhada
    DIBSECTION ds{}; if (!GetObjectW(src, sizeof ds, &ds)) return nullptr; const int sw = ds.dsBm.bmWidth, sh = ds.dsBm.bmHeight; const uint32_t* s = (const uint32_t*)ds.dsBm.bmBits; void* bits; HBITMAP b = makeDib(w, h, &bits); uint32_t* d = (uint32_t*)bits; GdiFlush();
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { int x0 = x * sw / w, x1 = std::max(x0 + 1, (x + 1) * sw / w), y0 = y * sh / h, y1 = std::max(y0 + 1, (y + 1) * sh / h); uint32_t c[4] = {}, n = (x1 - x0) * (y1 - y0);
        for (int j = y0; j < y1; ++j) for (int i = x0; i < x1; ++i) for (int q = 0; q < 4; ++q) c[q] += s[j * sw + i] >> (8 * q) & 255;
        d[y * w + x] = c[3] / n << 24 | c[2] / n << 16 | c[1] / n << 8 | c[0] / n; }
    return b;
}
static std::map<std::pair<HBITMAP, int>, HBITMAP> gSmall;   // fotos ja reduzidas
static void dropSmall(HBITMAP b) { for (auto it = gSmall.begin(); it != gSmall.end();) if (it->first.first == b) { DeleteObject(it->second); it = gSmall.erase(it); } else ++it; }

// ------------------------------------------------------------ icones: tracos em uma grade de 24, desenhados 8 vezes maior e reduzidos
enum Icon { IC_MIN, IC_X, IC_PLUS, IC_GEAR, IC_FIND, IC_COPY, IC_UP, IC_DOWN };
static HBITMAP iconBmp(Icon id, int size, COLORREF c) {
    static std::map<std::vector<int>, HBITMAP> made; HBITMAP& out = made[{id, size, (int)c}]; if (out) return out;
    const int K = 8, n = size * K; void *big, *bits; HDC d; HBITMAP b = makeDib(n, n, &big, &d); memset(big, 0, (size_t)n * n * 4); auto q = [&](float v) { return (int)lroundf(v * n / 24); };
    LOGBRUSH lb = {BS_SOLID, RGB(255, 255, 255), 0}; HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_SQUARE | PS_JOIN_MITER, q(1.8f), &lb, 0, nullptr); HGDIOBJ op = SelectObject(d, pen), ob = SelectObject(d, GetStockObject(NULL_BRUSH));
    auto line = [&](std::vector<float> v) { std::vector<POINT> p; for (size_t k = 0; k + 1 < v.size(); k += 2) p.push_back({q(v[k]), q(v[k + 1])}); Polyline(d, p.data(), (int)p.size()); };
    auto ring = [&](float x, float y, float r) { Ellipse(d, q(x - r), q(y - r), q(x + r), q(y + r)); };
    switch (id) {
        case IC_MIN: line({5, 12, 19, 12}); break; case IC_X: line({5, 5, 19, 19}); line({19, 5, 5, 19}); break; case IC_PLUS: line({12, 5, 12, 19}); line({5, 12, 19, 12}); break;
        case IC_FIND: ring(10.5f, 10.5f, 6); line({15, 15, 20, 20}); break; case IC_COPY: line({8, 8, 20, 8, 20, 20, 8, 20, 8, 8}); line({16, 8, 16, 4, 4, 4, 4, 16, 8, 16}); break;
        case IC_UP: line({6, 14, 12, 8, 18, 14}); break; case IC_DOWN: line({6, 9, 12, 15, 18, 9}); break;
        case IC_GEAR: ring(12, 12, 3.4f); line({12, 2.5f, 12, 6.5f}); line({12, 17.5f, 12, 21.5f}); line({2.5f, 12, 6.5f, 12}); line({17.5f, 12, 21.5f, 12}); line({5.3f, 5.3f, 8.1f, 8.1f}); line({15.9f, 15.9f, 18.7f, 18.7f}); line({18.7f, 5.3f, 15.9f, 8.1f}); line({8.1f, 15.9f, 5.3f, 18.7f}); break; }
    SelectObject(d, op); SelectObject(d, ob); DeleteObject(pen); GdiFlush(); out = makeDib(size, size, &bits); uint32_t* px = (uint32_t*)bits; const uint32_t* s = (const uint32_t*)big;
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) { int a = 0; for (int j = 0; j < K; ++j) for (int i = 0; i < K; ++i) a += (s[(y * K + j) * n + x * K + i] & 255) != 0; auto ch = [&](int v) { return (uint32_t)(v * a / (K * K)); }; px[y * size + x] = ch(255) << 24 | ch(GetRValue(c)) << 16 | ch(GetGValue(c)) << 8 | ch(GetBValue(c)); }
    DeleteDC(d); DeleteObject(b); return out;
}
static void drawIcon(HDC dc, Icon id, int cx, int cy, float side, COLORREF c) { int s = P(side); blendBmp(dc, cx - s / 2, cy - s / 2, s, s, iconBmp(id, s, c), s, s, 255); }

// ------------------------------------------------------------ texto
static void textMid(HDC dc, HFONT f, int x, int yMid, const std::wstring& s, COLORREF c, int extra = 0) { Ink e = inkOf(dc, f, L"E"); text(dc, f, x, yMid - (e.b - e.t) / 2 - e.t, s, c, extra); }   // o meio das MAIUSCULAS em yMid
static std::wstring cut(HDC dc, HFONT f, std::wstring s, int maxW, int extra = 0) {   // corta com "..."
    for (auto& c : s) if (c == L'\n' || c == L'\r') c = L' '; if (textW(dc, f, s, extra) <= maxW) return s; size_t a = 0, b = s.size();
    while (a < b) { size_t m = (a + b + 1) / 2; if (textW(dc, f, s.substr(0, m) + L"\u2026", extra) <= maxW) a = m; else b = m - 1; }
    while (a && s[a - 1] == L' ') --a; return s.substr(0, a) + L"\u2026";
}
static void drawShade(HDC dc, HFONT f, int x, int yMid, const std::wstring& s, int extra, float z, float a) {   // sombra macia atras da letra em cima da foto; z: tamanho em relacao a fonte f
    struct Sh { HBITMAP b; int w, h, pad, oy; }; static std::map<std::pair<HFONT, std::wstring>, Sh> made; auto it = made.find({f, s});
    if (it == made.end()) {
        int pad = P(14), w = textW(dc, f, s, extra) + 2 * pad, h = textSize(dc, f, s).cy + 2 * pad; void *b1, *b2; HDC d; HBITMAP m = makeDib(w, h, &b1, &d); memset(b1, 0, (size_t)w * h * 4); text(d, f, pad, pad, s, RGB(255, 255, 255), extra); GdiFlush();
        std::vector<float> a(w * h), t(w * h); const uint32_t* q = (uint32_t*)b1; for (int k = 0; k < w * h; ++k) a[k] = (q[k] >> 8 & 255) / 255.f;
        const int r = std::max(1, P(3)); for (int pass = 0; pass < 2; ++pass) {   // duas medias seguidas, em linha e em coluna
            for (int y = 0; y < h; ++y) { float v = 0; for (int x1 = -r; x1 < w; ++x1) { if (x1 + r < w) v += a[y * w + x1 + r]; if (x1 - r - 1 >= 0) v -= a[y * w + x1 - r - 1]; if (x1 >= 0) t[y * w + x1] = v / (2 * r + 1); } }
            for (int x1 = 0; x1 < w; ++x1) { float v = 0; for (int y = -r; y < h; ++y) { if (y + r < h) v += t[(y + r) * w + x1]; if (y - r - 1 >= 0) v -= t[(y - r - 1) * w + x1]; if (y >= 0) a[y * w + x1] = v / (2 * r + 1); } } }
        HBITMAP o = makeDib(w, h, &b2); uint32_t* p = (uint32_t*)b2; for (int k = 0; k < w * h; ++k) p[k] = (uint32_t)(std::min(1.f, a[k] * 1.3f) * 215) << 24; DeleteDC(d); DeleteObject(m); it = made.insert({{f, s}, {o, w, h, pad, 0}}).first; }
    const Sh& k = it->second; Ink e = inkOf(dc, f, L"E"); auto q = [&](int v) { return (int)lroundf(v * z); }; blendBmp(dc, x - q(k.pad), yMid - q((e.b - e.t) / 2 + e.t + k.pad) + P(2), q(k.w), q(k.h), k.b, k.w, k.h, (int)(255 * a));
}

// ------------------------------------------------------------ botoes: quem desenha registra; o mouse procura aqui
enum Cmd { C_ACT, C_TAB, C_PROFILE, C_GEARS, C_MODE, C_PLAY, C_PANEL, C_FRIENDS, C_COPYCODE, C_WHY, C_ROOMTAB };
struct Btn { RECT r; Cmd cmd; int item = -1, act = 0; };   // C_ACT: item e acao da lista; nos outros, item e o numero (aba, modo)
static const Btn NO_BTN{RECT{}, C_ACT, -99, 0}; static std::vector<Btn> gBtns; static Btn gHot = NO_BTN; static bool gDry = false;   // gDry: so mede, nao desenha
static bool sameBtn(const Btn& a, const Btn& b) { return a.cmd == b.cmd && a.item == b.item && a.act == b.act; }
static bool addBtn(const Btn& b) { if (gDry) return false; if (b.r.right > b.r.left && b.r.bottom > b.r.top) gBtns.push_back(b); return !gModal && sameBtn(b, gHot); }   // devolve se o mouse esta em cima
static Btn gPressed = NO_BTN;
static float hotK(const Btn& b, bool hot) { return fade(kid(L"mouse", (uint64_t)b.cmd * 4000037 + (uint64_t)(b.item + 2) * 8 + b.act), hot, 0.14); }   // o mouse chegou ou saiu
static float pressK(const Btn& b) { return aPress.on && !gStill && sameBtn(b, gPressed) ? aPress.val() : 0.f; }   // acabou de ser apertado
static const Btn* btnUnder(POINT p) { for (size_t k = gBtns.size(); k--;) if (PtInRect(&gBtns[k].r, p)) return &gBtns[k]; return nullptr; }
static void frame(HDC dc, RECT r, COLORREF c) { HPEN pen = CreatePen(PS_SOLID | PS_INSIDEFRAME, std::max(1, P(1)), c); HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH)); Rectangle(dc, r.left, r.top, r.right, r.bottom); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(pen); }
enum Look { LK_LINE, LK_BRIGHT, LK_ALERT, LK_FILL, LK_PAPER };   // contorno comum, claro, vermelho, cheio, e contorno em cima da pincelada
static int btnWide(HDC dc, const std::wstring& s, bool small1 = false, bool icon = false) { return textSize(dc, small1 ? fLabS : fLab, s).cx + P(small1 ? 26 : 36) + (icon ? P(28) : 0); }
static int drawBtn(HDC dc, int x, int y, int h, const std::wstring& s, Btn b, Look k = LK_LINE, bool small1 = false, int icon = -1, const RECT* clip = nullptr) {   // devolve a largura
    HFONT f = small1 ? fLabS : fLab; int w = btnWide(dc, s, small1, icon >= 0); if (gDry) return w; RECT r = {x, y, x + w, y + h}; b.r = r; if (clip) IntersectRect(&b.r, &b.r, clip);
    bool dead = gRunning && b.cmd != C_COPYCODE && b.cmd != C_WHY, hot = addBtn(b) && !dead; float m = steps(hotK(b, hot)), p = pressK(b); const COLORREF full = RGB(255, 255, 255);
    COLORREF ink = dead ? C_FAINT : mix(k == LK_PAPER ? C_WARM : C_WHITE, full, m); RECT q = r; InflateRect(&q, -(int)lroundf(P(2.4f) * p), -(int)lroundf(P(1.6f) * p));   // afunda um pouco no clique
    if (k == LK_FILL) { fillAlpha(dc, q, dead ? C_SOFT : mix(C_WHITE, RGB(255, 252, 244), m), 255); ink = C_INK; }
    else { fillAlpha(dc, q, C_WHITE, (int)(26 * m + 70 * p)); frame(dc, q, dead ? C_LINE : mix(k == LK_BRIGHT ? C_WHITE : k == LK_ALERT ? RGB(201, 72, 59) : k == LK_PAPER ? C_WARM : C_EDGE, full, m)); }
    int tx = x + P(small1 ? 13 : 18); if (icon >= 0) { drawIcon(dc, (Icon)icon, x + P(small1 ? 13 : 16) + P(9), y + h / 2, 18, ink); tx = x + P(small1 ? 13 : 16) + P(28); }
    textMid(dc, f, tx, y + h / 2, s, ink); return w;
}
static void drawSwitch(HDC dc, int x, int y, bool on, bool hot, bool dead, uint64_t id) {   // 52 x 28
    RECT r = {x, y, x + P(52), y + P(28)}; float k = fade(id ^ 11, on, 0.2), m = fade(id ^ 12, hot && !dead, 0.14), d = fade(id ^ 13, dead, 0.2);
    fillAlpha(dc, r, mix(RGB(95, 138, 66), RGB(60, 74, 50), d), (int)(255 * k)); frame(dc, r, mix(mix(C_EDGE, RGB(128, 176, 92), k), C_WHITE, m));
    int kx = x + (int)lroundf(P(3) + (P(27) - P(3)) * k); fillAlpha(dc, RECT{kx, y + P(3), kx + P(22), y + P(25)}, mix(mix(C_SOFT, C_WHITE, m), C_WARM, k), 255);
}
static int drawLink(HDC dc, int x, int yMid, const std::wstring& s, Btn b, int maxW = 0) {
    HFONT f = fLab; int w = textSize(dc, f, s).cx; if (maxW) checkFit(L"link: " + s, w, maxW); if (gDry) return w; b.r = {x, yMid - P(16), x + w, yMid + P(16)}; float m = hotK(b, addBtn(b)); COLORREF c = gRunning ? C_FAINT : mix(RGB(201, 193, 178), RGB(255, 255, 255), m);
    textMid(dc, f, x, yMid, s, c); Ink e = inkOf(dc, f, L"E"); fillAlpha(dc, RECT{x, yMid + (e.b - e.t) / 2 + P(4), x + w, yMid + (e.b - e.t) / 2 + P(4) + std::max(1, P(1))}, mix(C_EDGE, C_WHITE, m), 255); return w;
}
static void drawFaceAt(HDC dc, int x, int y, int side, HBITMAP b, const std::wstring& name, COLORREF edge, int alpha = 255) {   // foto pequena, com moldura
    int s = P((float)side); RECT r = {x, y, x + s, y + s};
    if (b) { HBITMAP& m = gSmall[{b, s}]; if (!m) m = shrink(b, s, s); if (m) blendBmp(dc, x, y, s, s, m, s, s, alpha); }
    else { fillAlpha(dc, r, RGB(13, 11, 10), 255); std::wstring l = upper(name.substr(0, 1)); HFONT f = side > 40 ? fHead : fName;
        if (!l.empty()) { Ink k = inkOf(dc, f, l); text(dc, f, x + (s - (k.r - k.l)) / 2 - k.l, y + (s - (k.b - k.t)) / 2 - k.t, l, C_SOFT); }
        else { int st = SaveDC(dc); IntersectClipRect(dc, r.left, r.top, r.right, r.bottom); int cx = x + s / 2, h = s * 17 / 100, w = s * 32 / 100; drawRound(dc, cx - h, y + s * 20 / 100, 2 * h, 2 * h, (float)h, RGB(123, 114, 99)); drawRound(dc, cx - w, y + s * 62 / 100, 2 * w, 2 * w, (float)w, RGB(123, 114, 99)); RestoreDC(dc, st); } }
    frame(dc, r, edge);
}
