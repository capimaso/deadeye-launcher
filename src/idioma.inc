// ============================================================ tela de idioma (primeira vez e tela AJUSTES)
// Incluido depois do tabs.inc. As bandeiras sao desenhadas com GDI, sem imagens.
static bool gPick = false, gPickFirst = false; static int gPickSel = LANG_EN;
static RECT gPickR[LANG_N], gPickFoot[3];
static HBITMAP gFlag[LANG_N]; static int gFlagW, gFlagH;

static fs::path langFile() { return gL.app / "idioma.txt"; }
static bool loadLang() {
    std::ifstream f(langFile(), std::ios::binary); std::string s; f >> s;
    for (int l = 0; l < LANG_N; ++l) if (s == LANG_CODE[l]) { gLang = (Lang)l; return true; }
    return false;
}
static void saveLang() { std::ofstream f(langFile(), std::ios::binary | std::ios::trunc); f << LANG_CODE[gLang] << "\r\n"; }

// Animacoes: ligadas, a nao ser que a pessoa desligue em AJUSTES. O app nao segue o "Mostrar animacoes no Windows": muita gente
// desliga aquilo so para o Windows ficar mais leve, e aqui a escolha fica a vista.
static fs::path motionFile() { return gL.app / "animacoes.txt"; }
static void loadMotion() { std::ifstream f(motionFile(), std::ios::binary); std::string s; f >> s; gMotion = s != "nao"; }
static void setMotion(bool on) {
    gMotion = on; std::error_code ec; if (on) fs::remove(motionFile(), ec); else { std::ofstream f(motionFile(), std::ios::binary | std::ios::trunc); f << "nao\r\n"; }
    gTw.clear(); if (!gShotMode || gClock) gStill = !on; kick();
}

static void fillPoly(HDC dc, const std::vector<POINT>& p, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c); HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN));
    Polygon(dc, p.data(), (int)p.size()); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b);
}
static void fillR(HDC dc, float x0, float y0, float x1, float y1, COLORREF c) { RECT r = {lroundf(x0), lroundf(y0), lroundf(x1), lroundf(y1)}; HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }
static void fillDisc(HDC dc, float x, float y, float r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN)); Ellipse(dc, lroundf(x - r), lroundf(y - r), lroundf(x + r), lroundf(y + r)); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); }
static void fillStar(HDC dc, float x, float y, float r, COLORREF c) {
    std::vector<POINT> p; for (int k = 0; k < 10; ++k) { float a = -1.5707963f + k * 0.62831853f, q = k % 2 ? r * 0.382f : r; p.push_back({lroundf(x + q * cosf(a)), lroundf(y + q * sinf(a))}); }
    fillPoly(dc, p, c);
}
static void paintFlag(HDC dc, int l, float w, float h) {
    if (l == LANG_EN) {   // Estados Unidos: 13 faixas e 50 estrelas
        for (int k = 0; k < 13; ++k) fillR(dc, 0, h * k / 13, w, h * (k + 1) / 13, k % 2 ? RGB(240, 238, 232) : RGB(178, 34, 52));
        float cw = w * 0.42f, ch = h * 7 / 13; fillR(dc, 0, 0, cw, ch, RGB(40, 44, 96));
        for (int r = 0; r < 9; ++r) for (int c = 0; c < (r % 2 ? 5 : 6); ++c) fillStar(dc, cw * (2 * c + (r % 2 ? 2 : 1)) / 12, ch * (r + 1) / 10, h * 0.031f, RGB(244, 242, 236));
    } else if (l == LANG_PT) {   // Brasil
        fillR(dc, 0, 0, w, h, RGB(0, 146, 64)); float m = h * 0.09f;
        fillPoly(dc, {{lroundf(w / 2), lroundf(m)}, {lroundf(w - m), lroundf(h / 2)}, {lroundf(w / 2), lroundf(h - m)}, {lroundf(m), lroundf(h / 2)}}, RGB(248, 208, 24));
        float R = h * 0.25f, cx = w / 2, cy = h / 2; fillDisc(dc, cx, cy, R, RGB(34, 48, 118));
        HRGN clip = CreateEllipticRgn(lroundf(cx - R), lroundf(cy - R), lroundf(cx + R), lroundf(cy + R)); SelectClipRgn(dc, clip);   // faixa branca em arco
        float ax = cx - h * 0.10f, ay = cy + h * 0.62f; HPEN pen = CreatePen(PS_SOLID, lroundf(h * 0.055f), RGB(244, 242, 236)); HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        float q = h * 0.66f; Ellipse(dc, lroundf(ax - q), lroundf(ay - q), lroundf(ax + q), lroundf(ay + q)); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(pen); SelectClipRgn(dc, nullptr); DeleteObject(clip);
        static const float st[][3] = {{.03f, -.14f, 1.f}, {-.13f, .06f, 1.1f}, {-.06f, .12f, .8f}, {.03f, .10f, 1.f}, {.10f, .08f, .8f}, {.05f, .17f, 1.f}, {.13f, .13f, .8f}, {-.09f, .17f, .8f}, {-.01f, .20f, .7f}};
        for (auto& s : st) fillStar(dc, cx + s[0] * h, cy + s[1] * h, h * 0.018f * s[2], RGB(244, 242, 236));
    } else if (l == LANG_ES) { fillR(dc, 0, 0, w, h, RGB(190, 24, 32)); fillR(dc, 0, h / 4, w, h * 3 / 4, RGB(246, 190, 0)); }
    else if (l == LANG_FR) { fillR(dc, 0, 0, w / 3, h, RGB(0, 50, 140)); fillR(dc, w / 3, 0, w * 2 / 3, h, RGB(240, 238, 232)); fillR(dc, w * 2 / 3, 0, w, h, RGB(214, 40, 52)); }
    else { fillR(dc, 0, 0, w, h / 3, RGB(18, 18, 18)); fillR(dc, 0, h / 3, w, h * 2 / 3, RGB(206, 24, 24)); fillR(dc, 0, h * 2 / 3, w, h, RGB(246, 200, 0)); }
}
static void buildFlags() {
    gFlagW = P(156); gFlagH = P(104); const int k = 4;   // desenha 4x maior e reduz: bordas lisas
    for (int l = 0; l < LANG_N; ++l) {
        void *b1, *b2; HDC d1, d2; HBITMAP big = makeDib(gFlagW * k, gFlagH * k, &b1, &d1); gFlag[l] = makeDib(gFlagW, gFlagH, &b2, &d2);
        paintFlag(d1, l, (float)gFlagW * k, (float)gFlagH * k);
        SetStretchBltMode(d2, HALFTONE); SetBrushOrgEx(d2, 0, 0, nullptr); StretchBlt(d2, 0, 0, gFlagW, gFlagH, d1, 0, 0, gFlagW * k, gFlagH * k, SRCCOPY); GdiFlush();
        uint32_t* px = (uint32_t*)b2;
        for (int y = 0; y < gFlagH; ++y) for (int x = 0; x < gFlagW; ++x) {   // um pouco de grao, para combinar com o fundo
            float g = 0.90f + 0.08f * vnoise2(x * 0.09f, y * 0.09f, 31 + l) - 0.04f * rnd(x + y * gFlagW, 77);
            uint32_t p = px[y * gFlagW + x]; auto q = [&](int s) { return (uint32_t)(((p >> s) & 255) * g); };
            px[y * gFlagW + x] = 0xFF000000 | (q(16) << 16) | (q(8) << 8) | q(0); }
        DeleteDC(d1); DeleteObject(big); DeleteDC(d2);
    }
}

static void openPicker(bool first) { gPick = true; gPickFirst = first; gPickSel = gLang; gHoverBtn = -1; gHoverRow = -1; kick(); }
static void drawPicker(HDC dc, float open) {
    Lang l = (Lang)gPickSel;   // o titulo e os atalhos ja aparecem no idioma destacado
    drawWinButtons(dc);
    std::wstring title = TL(l, L"ESCOLHA O IDIOMA"); int tw = textW(dc, fTitle, title, P(2)) - P(2); ++gHeaderTitleTexts;
    text(dc, fTitle, (W - tw) / 2, P(186) + (int)((1 - open) * P(10)), title, C_WHITE, P(2));
    checkFit(L"titulo da tela de idioma", tw, W - P(96));
    int cell = P(228), x0 = (W - cell * LANG_N) / 2, y = P(324);
    { int cx = (int)lroundf(glide(kid(L"pincelada da bandeira"), (float)(x0 + cell * gPickSel + cell / 2), 0.26)); drawArt(dc, IDR_TINTA, RECT{cx - P(108), y + gFlagH + P(12), cx + P(108), y + gFlagH + P(56)}, (int)(255 * open)); }   // a pincelada desliza
    for (int k = 0; k < LANG_N; ++k) {
        bool sel = k == gPickSel; float on = fade(kid(L"bandeira", k), sel, 0.2); int cx = x0 + cell * k + cell / 2, fx = cx - gFlagW / 2;
        gPickR[k] = {x0 + cell * k + P(8), y - P(14), x0 + cell * (k + 1) - P(8), y + gFlagH + P(66)};
        blendBmp(dc, fx, y, gFlagW, gFlagH, gFlag[k], gFlagW, gFlagH, (int)((165 + 90 * on) * open));
        HPEN pen = CreatePen(PS_SOLID | PS_INSIDEFRAME, sel ? P(2) : 1, mix(RGB(84, 78, 70), C_WHITE, on)); HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        int g = (int)lroundf(P(5) * on); Rectangle(dc, fx - g, y - g, fx + gFlagW + g, y + gFlagH + g); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(pen);
        SIZE z = textSize(dc, sel ? fItemB : fItem, LANG_NAME[k]);
        text(dc, sel ? fItemB : fItem, cx - z.cx / 2, y + gFlagH + P(34) - z.cy / 2, LANG_NAME[k], mix(RGB(206, 199, 186), RGB(255, 250, 242), on));
    }
    int ym = (rFooter.top + rFooter.bottom) / 2 + P(2), x = rFooter.right;
    const wchar_t* lab[3] = {TL(l, L"SELECIONAR"), TL(l, L"NAVEGAR"), TL(l, gPickFirst ? L"SAIR" : L"CANCELAR")}; const wchar_t* key[3] = {L"ENTER", L"LFRT", L"ESC"};
    for (int k = 2; k >= 0; --k) { int pw = promptWidth(dc, lab[k], key[k]); x -= pw; gPickFoot[k] = {x - P(6), ym - P(15), x + pw + P(6), ym + P(15)};
        fillAlpha(dc, gPickFoot[k], C_RED, (int)(190 * fade(kid(L"idioma pe", k), gHoverBtn == 300 + k, 0.14))); drawPrompt(dc, x, ym, lab[k], key[k], C_WHITE); x -= P(26); }
}
static void firstRun(); static void initLog(); static void openConta(bool first); static void contaLang();
static void pickLang(int l) {
    gLang = (Lang)l; saveLang(); bool first = gPickFirst; gPick = gPickFirst = false; gHoverBtn = -1;
    gLog.clear(); gLastRc = -1; if (first) initLog();
    rebuildAll(); aOpen.go(0, 1, 0.3); kick();   // refaz a lista: os textos dela sao guardados prontos
    contaLang(); if (first) openConta(true);   // a tela da conta chama o firstRun() quando fecha
}
static void pickEsc() { if (gPickFirst) PostMessageW(gWnd, WM_CLOSE, 0, 0); else { gPick = false; gHoverBtn = -1; kick(); } }
static void pickMove(int d) { gPickSel = (gPickSel + d + LANG_N) % LANG_N; kick(); }
// mouse e teclado enquanto a tela de idioma esta aberta; true = tratado
static bool pickInput(UINT msg, WPARAM wp, LPARAM lp) {
    POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    if (msg == WM_MOUSEMOVE) {
        int b = PtInRect(&rMin, p) ? 100 : PtInRect(&rClose, p) ? 101 : -1; for (int k = 0; k < 3; ++k) if (PtInRect(&gPickFoot[k], p)) b = 300 + k;
        int t = -1; for (int k = 0; k < LANG_N; ++k) if (PtInRect(&gPickR[k], p)) t = k;
        if (b != gHoverBtn || (t >= 0 && t != gPickSel)) { gHoverBtn = b; if (t >= 0) gPickSel = t; kick(); }
        SetCursor(LoadCursor(nullptr, b >= 0 || t >= 0 ? IDC_HAND : IDC_ARROW)); return true;
    }
    if (msg == WM_LBUTTONDOWN) {
        if (PtInRect(&rClose, p)) PostMessageW(gWnd, WM_CLOSE, 0, 0); else if (PtInRect(&rMin, p)) ShowWindow(gWnd, SW_MINIMIZE);
        else if (PtInRect(&gPickFoot[0], p)) pickLang(gPickSel); else if (PtInRect(&gPickFoot[1], p)) pickMove(1); else if (PtInRect(&gPickFoot[2], p)) pickEsc();
        else for (int k = 0; k < LANG_N; ++k) if (PtInRect(&gPickR[k], p)) { pickLang(k); break; }
        return true;
    }
    if (msg == WM_KEYDOWN) {
        if (wp == VK_LEFT || wp == VK_UP) pickMove(-1); else if (wp == VK_RIGHT || wp == VK_DOWN || wp == VK_TAB) pickMove(1);
        else if (wp == VK_RETURN || wp == VK_SPACE) pickLang(gPickSel); else if (wp == VK_ESCAPE) pickEsc();
        return true;
    }
    return msg == WM_LBUTTONDBLCLK || msg == WM_MOUSEWHEEL || msg == WM_CHAR;
}
static void buildSettingsItems() {
    gItems.push_back(Item{T(L"GERAL"), T(L"Idioma"), L"", K_LANG, nullptr, {{T(L"Trocar idioma"), "#idioma"}}, false, nullptr});
    gItems.push_back(Item{nullptr, T(L"Animações"), L"", K_ANIM, nullptr, {{T(L"Animações"), "#animacoes"}}, false, nullptr});
    bool first = true;   // as opcoes de pasta so aparecem aqui
    for (auto& c : CURATED) { if (c.kind != K_FOLDER || (!gHasLauncher && !strcmp(c.acts[0].op, "!mods"))) continue;
        Item x = c; x.section = first ? T(L"PASTAS") : nullptr; x.name = T(c.name); x.desc = T(c.desc); for (auto& a : x.acts) a.label = T(a.label); gItems.push_back(x); first = false; }
}
