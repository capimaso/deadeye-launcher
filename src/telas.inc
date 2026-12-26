// ============================================================ telas: barra de cima, Inicio, Mods, Amigos, painel da sessao, Ajustes e barra do JOGAR
// layout() diz onde cada item da lista fica; quem desenha um botao registra ele em gBtns (arte.inc) e o mouse procura ali.
// Incluido depois do convites.inc.
static const int TOP_H = 72, BAR_Y = 608;   // barra de cima e comeco da barra de baixo
static std::vector<Place> gPlace; static RECT gPanel, gWord[2]; static int gHidden = 0;   // gHidden: convites e pedidos que nao couberam

static bool isOp(const Item& it, const char* op) { return it.acts[0].label && !strcmp(it.acts[0].op, op); }
static bool hiddenRow(int i) { return i < 0 || i >= (int)gRowRects.size() || gRowRects[i].bottom <= gRowRects[i].top; }
static Place placeOf(int i) { return i >= 0 && i < (int)gPlace.size() ? gPlace[i] : PL_ROW; }

// ------------------------------------------------------------ o que cada linha mostra: texto de baixo e o comando da direita
enum { RK_NONE, RK_SWITCH, RK_BTN, RK_TEXT };
struct RowCtl { int kind = RK_NONE, act = -1; std::wstring label; bool on = false; Look look = LK_LINE; COLORREF c = C_SOFT; };
static const int ACT_WHY = -2;   // explica por que o mod nao pode ser instalado
static int actBy(int i, const char* start) { int a[3], n = visibleActs(i, a); for (int k = 0; k < n; ++k) if (!strncmp(ITEMS[i].acts[a[k]].op, start, strlen(start))) return a[k]; return -1; }
static int offAct(int i) { int a[3], n = visibleActs(i, a); for (int k = 0; k < n; ++k) { const char* op = ITEMS[i].acts[a[k]].op; if (op[0] == '-' || !strcmp(op, "0") || !strncmp(op, "#off:", 5)) return a[k]; } return -1; }
static bool isMod(Kind k) { return k == K_ASI || k == K_LML || k == K_BASE || k == K_RDO || k == K_WHY || k == K_MARK || k == K_CLOTHOFF || k == K_DYN; }
static RowCtl rowCtl(int i) {
    const Item& it = ITEMS[i]; RowCtl c; auto btn = [&](int act, const std::wstring& l, Look k = LK_LINE) { if (act < 0 && act != ACT_WHY) return; c.kind = RK_BTN; c.act = act; c.label = l; c.look = k; }; auto say = [&](const wchar_t* l, COLORREF q) { c.kind = RK_TEXT; c.label = l; c.c = q; }; auto sw = [&](int act, bool on) { c.kind = RK_SWITCH; c.act = act; c.on = on; };
    if (isMod(it.kind) && gSavedMode() && (it.kind != K_DYN || !gDyn[it.dyn].modId.empty())) { say(T(L"Guardado"), C_GOLD); return c; }
    if (it.kind == K_DYN) {
        const Dyn& d = gDyn[it.dyn]; int ins = actBy(i, "#i:"), v = actBy(i, "#v:");
        if (d.modId.empty() && gSavedMode()) return c;   // instalar volta depois de restaurar
        if (!d.modId.empty()) sw(d.ev.st == mm::St::Installed ? offAct(i) : actBy(i, "#on:"), d.ev.st == mm::St::Installed);
        else if (ins >= 0) btn(ins, actLabel(i, ins), LK_BRIGHT); else if (v >= 0 && d.variant < 0) btn(v, T(L"Escolher"), LK_BRIGHT); else btn(ACT_WHY, T(L"Resolver"), LK_ALERT);
    } else if (it.kind == K_CLOTHOFF) { if (gSt[i] == ST_ON) btn(0, T(L"Desligar")); }
    else if (it.kind == K_RDO && (it.acts[0].op[0] == 'O' || it.acts[0].op[0] == 'V')) btn(0, T(L"Instalar"));
    else if (isMod(it.kind)) {
        int off = offAct(i), on = actBy(i, "+");
        if (gSt[i] == ST_ON) { if (off >= 0) sw(off, true); else say(T(L"Ligado"), C_LEAF); } else if (gSt[i] == ST_OFF) sw(on >= 0 ? on : 0, false); else if (it.kind != K_MARK) btn(0, T(L"Instalar"), LK_BRIGHT);
    } else if (it.kind == K_ANIM) sw(0, gMotion);
    else if (it.kind == K_RESTORE) btn(0, actLabel(i, 0), LK_BRIGHT);
    else if (it.kind == K_PERSON) { int a[3], n = visibleActs(i, a); if (n && strncmp(it.acts[a[0]].op, "#gente:remover:", 15)) btn(a[0], actLabel(i, a[0]), gShown[it.dyn].p.relation == "none" ? LK_BRIGHT : LK_LINE); }
    else if (it.acts[0].label) { int a[3]; if (visibleActs(i, a)) btn(a[0], actLabel(i, a[0]), it.kind == K_NOTE ? LK_BRIGHT : LK_LINE); }
    return c;
}
static std::wstring firstLine(const wchar_t* s) { std::wstring t = s ? s : L""; size_t p = t.find_first_of(L".\n"); return p == std::wstring::npos ? t : t.substr(0, p); }
static std::wstring rowSub(int i, COLORREF& c) {
    const Item& it = ITEMS[i]; c = C_SOFT;
    if (it.kind == K_DYN) { const Dyn& d = gDyn[it.dyn]; if (d.modId.empty() && dynBad(it.dyn)) { c = d.variant < 0 && d.pkg.variants.size() > 1 ? C_GOLD : C_ALERT; return C8(d.ev.reason); } if (d.ev.st == mm::St::Update) { c = C_GOLD; return T(L"Versão nova"); } return C8(d.pkg.kind.empty() ? "Pacote" : d.pkg.kind); }
    if (it.kind == K_RESTORE) { c = C_GOLD; return F(L"Guardados em {}", {W8(gS.savedAt)}); }
    if (it.kind == K_MARK && gSt[i] == ST_ABSENT) return wcsstr(it.probe, L"Red Dead Online") ? T(L"Precisa do RDO ligado") : T(L"Precisa do Ped Damage");
    if (it.kind == K_LANG) return LANG_NAME[gLang]; if (it.kind == K_PERSON) return personSub(it.dyn, c); if (it.kind == K_GUEST) return T(L"Você anotou");
    return firstLine(it.desc);
}
static int primaryAct(int i) { if (i < 0 || i >= NITEMS) return -1; RowCtl c = rowCtl(i); if (c.kind == RK_SWITCH || c.kind == RK_BTN) return c.act; int a[3]; return !isMod(ITEMS[i].kind) && ITEMS[i].kind != K_PERSON && visibleActs(i, a) ? a[0] : -1; }   // ENTER e clique duplo

// ------------------------------------------------------------ onde cada item fica
static bool tallRow(int i) { return ITEMS[i].kind == K_NOTE || (gTab == TAB_AJUSTES && ITEMS[i].kind != K_ANIM); }   // o texto de baixo aparece inteiro
static std::wstring tallText(int i) { return ITEMS[i].kind == K_LANG ? LANG_NAME[gLang] : ITEMS[i].desc ? ITEMS[i].desc : L""; }
static int tallWide(int i) { RowCtl c = rowCtl(i); return rList.right - rList.left - P(28) - (c.kind == RK_BTN ? btnWide(gBack, c.label) + P(28) : 0); }
static int rowHigh(int i) { if (!tallRow(i)) return P(gTab == TAB_MODS ? 67 : gTab == TAB_SESSAO ? 58 : 64); std::wstring t = tallText(i); return std::max(P(64), P(46) + (t.empty() ? 0 : wrappedHeight(gBack, fSub, tallWide(i), t) + P(8))); }
static int sessionPanel(HDC dc, int top, bool dry);
static void layout() {
    gSecH = P(46); gRowRects.assign(NITEMS, RECT{}); gPlace.assign(NITEMS, PL_ROW); gHidden = 0;
    rClose = {P(1220), P(14), P(1264), P(58)}; rMin = {P(1176), P(14), P(1220), P(58)}; rFooter = {P(48), P(556), P(1232), P(604)};   // rFooter: atalhos das telas da conta
    { int big = P(118), low = P(70), y = P(572) - big - low - P(6); for (int k = 0; k < 2; ++k) { bool on = k == gMode; int w = textW(gBack, on ? fWordOn : fWordOff, modeName(k), P(4)) + P(92); gWord[k] = {0, y, w, y + (on ? big : low)}; y += (on ? big : low) + P(6); } }
    rDetail = {P(832), P(108), P(1232), P(BAR_Y - 14)};
    if (gTab == TAB_INICIO) { for (int i = 0; i < NITEMS && i < 2; ++i) { gRowRects[i] = gWord[i]; gPlace[i] = PL_FIX; } rList = RECT{}; return; }
    rList = gTab == TAB_AJUSTES ? RECT{P(48), P(172), P(960), P(BAR_Y - 6)} : gTab == TAB_SESSAO ? RECT{P(816), 0, P(1206), 0} : RECT{P(48), P(gTab == TAB_AMIGOS ? 176 : 172), P(gTab == TAB_AMIGOS ? 768 : 776), P(BAR_Y - 6)};
    std::vector<int> links, cards, asks;
    for (int i = 0; i < NITEMS; ++i) { const Item& it = ITEMS[i];
        if (gTab == TAB_MODS && (it.kind == K_REMOVEALL || it.kind == K_GLOBAL || it.kind == K_NONE)) { gPlace[i] = PL_LINK; links.push_back(i); }
        else if (it.kind == K_FIND || isOp(it, "#adicionar")) gPlace[i] = PL_HEAD;
        else if (gTab == TAB_SESSAO && (it.kind == K_PRIVATE || it.kind == K_SESSION)) gPlace[i] = PL_FIX;
        else if (it.kind == K_PERSON && gTab == TAB_AMIGOS && !gShown[it.dyn].found && gShown[it.dyn].p.relation == "invite") { gPlace[i] = PL_FIX; cards.push_back(i); }
        else if (it.kind == K_PERSON && gTab == TAB_AMIGOS && !gShown[it.dyn].found && gShown[it.dyn].p.relation == "received") { gPlace[i] = PL_FIX; asks.push_back(i); } }
    for (int i = 0; i < NITEMS; ++i) { if (gPlace[i] != PL_HEAD) continue;
        if (ITEMS[i].kind == K_FIND) gRowRects[i] = {P(448), P(104), P(768), P(148)}; else { int w = btnWide(gBack, ITEMS[i].name, false, true); gRowRects[i] = {P(776) - w, P(104), P(776), P(148)}; } }
    { int y = P(BAR_Y - 12); for (size_t k = links.size(); k--;) { gRowRects[links[k]] = {rDetail.left, y - P(34), rDetail.left + textSize(gBack, fLab, ITEMS[links[k]].name).cx, y}; y -= P(34); } if (!links.empty()) rDetail.bottom = y - P(8); }
    { int y = P(104), end = P(BAR_Y - 12), ch = P(142), rh = P(64), need = asks.empty() ? 0 : P(44) + rh;   // convites em cima, pedidos embaixo; o que nao couber vira um numero
      for (int i : cards) { if (y + ch > end - need) { ++gHidden; continue; } gRowRects[i] = {rDetail.left - P(14), y, P(1240), y + ch}; y += ch + P(10); }
      if (!asks.empty()) { y += P(cards.empty() ? 40 : 48); size_t fit = std::max(0, (end - y) / rh); if (asks.size() > fit) fit = std::max(0, (end - P(28) - y) / rh); for (size_t k = 0; k < asks.size(); ++k) { if (k >= fit) { ++gHidden; continue; } gRowRects[asks[k]] = {rDetail.left, y, rDetail.right, y + rh}; y += rh; } } }
    int y = 0; for (int i = 0; i < NITEMS; ++i) { if (gPlace[i] != PL_ROW) continue; if (ITEMS[i].section) y += gSecH; int h = rowHigh(i); gRowRects[i] = {0, y, rList.right - rList.left, y + h}; y += h; }
    if (gTab == TAB_SESSAO) { int h = sessionPanel(gBack, 0, true); gPanel = {P(802), P(596) - h, P(1232), P(596)}; sessionPanel(gBack, gPanel.top, true); for (int i = 0; i < NITEMS; ++i) if (gPlace[i] == PL_FIX) gRowRects[i] = {gPanel.left, gPanel.top, gPanel.left + 1, gPanel.top + 1}; }
}
static int contentHeight() { int b = 0; for (int i = 0; i < NITEMS; ++i) if (placeOf(i) == PL_ROW) b = std::max(b, (int)gRowRects[i].bottom); return b; }
static float maxScroll() { int m = contentHeight() - (rList.bottom - rList.top); return m > 0 ? (float)m : 0.f; }
static void keepScroll() { float m = maxScroll(); if (gScrollTarget > m) { gScrollTarget = m; aScroll.go(m, m, 0.001); } }   // a lista encolheu
static void ensureVisible(int i) {
    if (placeOf(i) != PL_ROW || hiddenRow(i)) return; float top = (float)gRowRects[i].top - (ITEMS[i].section ? gSecH : 0), bot = (float)gRowRects[i].bottom, view = (float)(rList.bottom - rList.top), t = gScrollTarget;
    if (bot > t + view) t = bot - view; if (top < t) t = top; if (t > maxScroll()) t = maxScroll(); if (t < 0) t = 0; if (t != gScrollTarget) { aScroll.go(aScroll.val(), t, 0.22); gScrollTarget = t; }
}
static int rowAt(POINT p) {
    for (int i = 0; i < (int)gRowRects.size() && i < NITEMS; ++i) { if (hiddenRow(i)) continue; RECT r = gRowRects[i]; if (gPlace[i] == PL_ROW) { if (!PtInRect(&rList, p)) continue; OffsetRect(&r, rList.left, rList.top - (int)aScroll.val()); } if (PtInRect(&r, p)) return i; }
    return -1;
}

// ------------------------------------------------------------ barra de cima
static void drawWinButtons(HDC dc) {   // minimizar e fechar
    drawIcon(dc, IC_MIN, (rMin.left + rMin.right) / 2, (rMin.top + rMin.bottom) / 2, 18, mix(C_SOFT, C_WHITE, steps(fade(kid(L"min"), gHoverBtn == 100, 0.14)))); drawIcon(dc, IC_X, (rClose.left + rClose.right) / 2, (rClose.top + rClose.bottom) / 2, 18, mix(C_SOFT, C_REDHI, steps(fade(kid(L"fechar"), gHoverBtn == 101, 0.14))));
}
static int newsCount() { return gTestCount >= 0 ? gTestCount : friendAsks() + (int)gInv.size(); }
static void drawTop(HDC dc, bool full) {
    fillAlpha(dc, RECT{0, 0, W, P(TOP_H)}, C_BAR, 230); int mid = P(TOP_H) / 2, ew = P(56), eh = MulDiv(ew, OLHO_H, OLHO_W); blendBmp(dc, P(48), mid - eh / 2, ew, eh, eyeBmp(ew, eh), ew, eh, 255); textMid(dc, fBrand, P(118), mid, L"DEADEYE", C_WHITE, P(3));
    drawWinButtons(dc); if (!full) return;
    int x = P(326); struct { Tab t; const wchar_t* n; } tabs[] = {{TAB_INICIO, T(L"INÍCIO")}, {TAB_MODS, T(L"MODS")}, {TAB_AMIGOS, T(L"AMIGOS")}};
    static RECT ink; RECT to{}; bool any = false; std::vector<RECT> box; int nws[3], tws[3], k = 0; std::wstring ns[3];
    for (auto& t : tabs) {   // primeiro mede: a pincelada vai por baixo dos nomes
        int n = t.t == TAB_AMIGOS ? newsCount() : 0; tws[k] = textW(dc, fNav, t.n, P(2)) - P(2); ns[k] = n > 99 ? L"99+" : std::to_wstring(n); nws[k] = n > 0 ? std::max(P(24), (int)textSize(dc, fSmall, ns[k]).cx + P(14)) : 0;
        int w = tws[k] + P(52) + (nws[k] ? nws[k] + P(10) : 0); box.push_back({x, mid - P(23), x + w, mid + P(23)}); if (!contaOpen() && (gTab == t.t || (t.t == TAB_INICIO && gTab == TAB_SESSAO))) { to = box[k]; any = true; } x += w + P(4); ++k; }
    float show = fade(kid(L"aba viva"), any, 0.2); if (any) { int l = (int)lroundf(glide(kid(L"aba x"), (float)to.left, 0.3)), w = (int)lroundf(glide(kid(L"aba w"), (float)(to.right - to.left), 0.3)); ink = {l, to.top, l + w, to.bottom}; static int bw, bh; bw = to.right - to.left; bh = to.bottom - to.top; drawInk(dc, IDR_TINTA, ink, bw, bh, (int)(255 * show)); }
    else if (show > 0.01f) drawInk(dc, IDR_TINTA, ink, box[0].right - box[0].left, box[0].bottom - box[0].top, (int)(255 * show));   // foi para Ajustes ou para a conta: some onde estava
    for (k = 0; k < 3; ++k) {
        const RECT& r = box[k]; Btn b{r, C_TAB, tabs[k].t}; float m = hotK(b, addBtn(b)), on = fade(kid(L"aba", k), any && EqualRect(&to, &r), 0.24); int tw = tws[k], nw = nws[k];
        textMid(dc, fNav, r.left + P(26), mid, tabs[k].n, mix(mix(RGB(201, 193, 178), RGB(255, 255, 255), m), C_WARM, on), P(2));
        if (nw) { RECT q = {r.left + P(36) + tw, mid - P(12), r.left + P(36) + tw + nw, mid + P(12)}; Group g(dc, q, fade(kid(L"numero" + ns[k]), 1, 0.3, 0)); fillAlpha(dc, q, C_WHITE, 255); Ink e = inkOf(dc, fSmall, ns[k]); text(dc, fSmall, (q.left + q.right - (e.r - e.l)) / 2 - e.l, mid - (e.b - e.t) / 2 - e.t, ns[k], C_INK); }
    }
    fillAlpha(dc, RECT{P(1161), mid - P(13), P(1161) + std::max(1, P(1)), mid + P(13)}, RGB(93, 85, 72), 255);
    { RECT r = {P(1103), P(14), P(1147), P(58)}; bool hot = addBtn({r, C_GEARS}); drawIcon(dc, IC_GEAR, P(1125), mid, 20, mix(C_SOFT, C_WHITE, steps(fade(kid(L"ajustes"), hot || (gTab == TAB_AJUSTES && !contaOpen()), 0.16)))); }
    bool in = !gMe.refresh.empty(); std::wstring name = in ? contaMark() : T(L"conta|Entrar"); int room = P(1089) - x - P(64); checkFit(L"abas", P(80), room); name = cut(dc, fText, name, std::min(room, P(210))); int nw = textSize(dc, fText, name).cx, px = P(1089) - nw - P(44);
    RECT r = {px - P(6), P(14), P(1095), P(58)}; float m = fade(kid(L"perfil"), addBtn({r, C_PROFILE}) || contaOpen(), 0.16); drawFaceAt(dc, px, mid - P(17), 34, gPhotoMini, in ? W8(gMe.nick) : L"", mix(RGB(93, 85, 72), C_WHITE, m)); textMid(dc, fText, px + P(44), mid, name, mix(C_WHITE, RGB(255, 255, 255), m));
}

// ------------------------------------------------------------ barra de baixo: JOGAR, o que vai acontecer, codigo da sessao e amigos online
struct Say { std::wstring a, b; COLORREF dot; bool bad; };
static Say barSay() {
    Say s{L"", L"", 0, false}; const std::wstring first = T(L"O launcher da Rockstar abre primeiro"); int ms = modsNow();
    if (gRunning) { s.a = gRunLabel; s.b = gLog.size() > 1 ? gLog.back() : T(L"Não feche esta janela"); while (!s.b.empty() && s.b[0] == L' ') s.b.erase(0, 1); return s; }
    if (gGameOpen) { s.a = T(L"O jogo está aberto"); s.b = gAway && gSavedMode() ? T(L"Deixe esta janela aberta: seus mods voltam quando o jogo fechar") : T(L"Feche o jogo para mudar os mods ou a sessão"); return s; }
    if (!gHaveGame) { s.a = T(L"Falta a pasta do jogo"); s.b = T(L"Clique em JOGAR para escolher"); return s; }
    if (gMode == MODE_ONLINE) {
        s.a = gPrivate ? T(L"Online em sessão privada") : T(L"Online em sessão pública"); if (gPirate.pirate) { s.b = T(L"Esta cópia parece pirata: o Online não funciona"); s.bad = true; return s; }
        s.b = ms == 3 ? T(L"Seus mods são guardados antes de abrir e voltam depois") : ms == 2 ? T(L"Seus mods já estão guardados") : first; s.dot = ms == 3 ? C_GREEN : ms == 2 ? C_GOLD : 0; return s;
    }
    if (ms == 2) { s.a = T(L"História sem mods"); s.b = gAway ? T(L"Seus mods voltam antes de o jogo abrir") : T(L"Seus mods estão guardados. Restaure na tela MODS"); if (gAway) s.a = T(L"História com os seus mods"); s.dot = C_GOLD; return s; }
    s.dot = ms == 3 ? C_GREEN : C_REDHI; s.b = first; s.a = ms != 3 ? T(L"História sem mods") : gModsOff ? T(L"História com os mods desligados") : !gModsOn ? T(L"História com mods de fora do app") : gModsOn == 1 ? T(L"História com 1 mod ligado") : F(L"História com {} mods ligados", {std::to_wstring(gModsOn)}); return s;
}
static RECT playRect() { return {P(36), P(BAR_Y + 14), P(306), P(BAR_Y + 98)}; }
static void drawBar(HDC dc) {
    fillAlpha(dc, RECT{0, P(BAR_Y), W, H}, C_BAR, 230); int mid = P(BAR_Y + 56);
    { RECT r = playRect(); bool dead = gGameOpen || gRunning; Btn pb{r, C_PLAY}; float m = hotK(pb, addBtn(pb) && !dead), pr = pressK(pb); if (dead) pr = 0; const std::wstring t = playText(); HFONT f = gGameOpen ? fPlayS : fPlay; int sp = P(gGameOpen ? 2 : 5), tw = textW(dc, f, t, sp) - sp; if (tw > r.right - r.left - P(36)) { f = fPlayS; tw = textW(dc, f, t, sp) - sp; } checkFit(L"botao " + t, tw, r.right - r.left - P(24));
      Group g(dc, RECT{r.left - P(8), r.top - P(4), r.right + P(8), r.bottom + P(4)}, fade(kid(L"jogar", gGameOpen), 1, 0.3, 0));
      if (!gGameOpen) { RECT q = r; float z = m - 1.6f * pr; InflateRect(&q, (int)lroundf(P(5) * z), (int)lroundf(P(2) * z)); drawInk(dc, IDR_OSSO, q, r.right - r.left + (z >= 1 ? 2 * P(5) : 0), r.bottom - r.top + (z >= 1 ? 2 * P(2) : 0), (int)(255 - 165 * fade(kid(L"jogar ocupado"), gRunning, 0.25))); } else frame(dc, RECT{r.left + P(8), r.top + P(10), r.right - P(8), r.bottom - P(10)}, C_EDGE);
      textMid(dc, f, (r.left + r.right - tw) / 2, mid, t, gGameOpen ? C_GOLD : C_INK, sp); }
    int x = P(1232) + (gPeopleOf.empty() ? P(12) : 0);   // sem conta, o botao da sessao encosta na margem
    if (!gPeopleOf.empty()) { RECT r = {x - P(46), mid - P(23), x, mid + P(23)}; Btn b{r, C_FRIENDS, -1}; frame(dc, r, mix(C_EDGE, C_WHITE, hotK(b, addBtn(b)))); drawIcon(dc, IC_PLUS, x - P(23), mid, 18, C_WHITE); x -= P(54); }
    { std::vector<int> on; for (int k = 0; k < (int)gPeople.size(); ++k) if (gPeople[k].relation == "friend" && gPeople[k].online) on.push_back(k); for (size_t k = std::min<size_t>(on.size(), 3); k--;) { const mm::Person& p = gPeople[on[k]]; x -= P(44); auto f = gFaces.find(p.id); RECT r = {x, mid - P(22), x + P(44), mid + P(22)}; Btn b{r, C_FRIENDS, on[k]}; float m = hotK(b, addBtn(b)); Group g(dc, r, fade(kid(W8(p.id), 5), 1, 0.3, 0)); drawFaceAt(dc, x, mid - P(22), 44, f == gFaces.end() ? nullptr : f->second, W8(p.nick), mix(C_LEAF, RGB(255, 255, 255), m)); x -= P(8); } }
    if (gMode == MODE_ONLINE) { std::wstring code = gPrivate ? cut(dc, fLab, gPrivatePwd.empty() ? T(L"Sem código") : gPrivatePwd, P(190)) : std::wstring(T(L"Sessão privada")); int w = textSize(dc, fLab, code).cx + P(62); x -= w + P(12); RECT r = {x, mid - P(23), x + w, mid + P(23)}; Btn b{r, C_PANEL}; float m = hotK(b, addBtn(b)), in = fade(kid(L"botao da sessao"), 1, 0.3, 0); Group g(dc, RECT{r.left, r.top, r.right, r.bottom + P(8)}, in); Shift s(dc, 0, (1 - in) * P(8)); fillAlpha(dc, r, C_WHITE, (int)(26 * m)); frame(dc, r, mix(C_EDGE, C_WHITE, std::max(m, fade(kid(L"painel aberto"), gTab == TAB_SESSAO, 0.2)))); textMid(dc, fLab, x + P(16), mid, code, C_WHITE); drawIcon(dc, gTab == TAB_SESSAO ? IC_DOWN : IC_UP, x + w - P(24), mid, 16, C_WHITE); }
    Say s = barSay(); int tx = P(334), room = x - P(20) - tx, ax = tx + (s.dot ? P(20) : 0);
    float in = fade(kid(s.a, 9), 1, 0.26, 0.45f); Group g(dc, RECT{tx, mid - P(40), tx + room, mid + P(46)}, in); Shift mv(dc, 0, (1 - in) * P(6));   // o texto novo sobe no lugar do antigo
    int bh = std::min(wrappedHeight(dc, fSub, room, s.b), 2 * (int)textSize(dc, fSub, L"A").cy + P(2)), ay = mid - P(15); if (bh > P(26)) ay = mid - P(26); if (s.dot) drawRound(dc, tx, ay - P(5), P(10), P(10), P(10) / 2.f, s.dot);
    textMid(dc, fName, ax, ay, cut(dc, fName, s.a, tx + room - ax), C_WHITE); drawWrapped(dc, fSub, RECT{tx, ay + P(16), tx + room, ay + P(16) + bh}, s.b, s.bad ? C_ALERT : RGB(192, 184, 168)); checkFit(L"barra: " + s.a, textSize(dc, fName, s.a).cx, tx + room - ax); checkFit(L"barra: " + s.b, wrappedHeight(dc, fSub, room, s.b), bh);
    if (gRunning) { int seg = W / 4, sx = (int)((float)fmod((now() - gRunStart) * 0.7, 1.0) * (W + seg)) - seg; fillAlpha(dc, RECT{std::max(0, sx), P(BAR_Y), std::min(W, sx + seg), P(BAR_Y) + P(3)}, C_WHITE, 200); }   // em andamento
}

// ------------------------------------------------------------ Inicio
static HFONT wordFont(int px) { static std::map<int, HFONT> made; HFONT& f = made[px]; if (!f) f = mkFont(px / S); return f; }
static void drawHome(HDC dc) {
    float a = fade(kid(L"foto"), gMode, 0.45); if (a < 1) drawPhoto(dc, IDR_HISTORIA, 1); if (a > 0) drawPhoto(dc, IDR_ONLINE, a);
    const int big = P(118);
    for (int k = 0; k < 2; ++k) { const RECT& r = gWord[k]; float on = fade(kid(L"palavra", k), k == gMode, 0.34), in = enterK(k * 2), hot = fade(kid(L"palavra mouse", k), gHoverRow == k && gTab == TAB_INICIO, 0.16); std::wstring n = modeName(k);
        int mid = (int)lroundf(glide(kid(L"palavra y", k), (r.top + r.bottom) / 2.f, 0.34)), full = textW(dc, fWordOn, n, P(4)) + P(102), h = (int)lroundf(big * (0.75f + 0.25f * on)), x = P(48); float z = (46 + 32 * on) / 46; HFONT f = on >= 1 ? fWordOn : on <= 0 ? fWordOff : wordFont((int)lroundf(P(46) + (P(78) - P(46)) * on));
        Group g(dc, RECT{0, mid - big / 2, full + P(20), mid + big / 2 + P(4)}, in); Shift s(dc, (1 - in) * -P(36), 0);
        if (on > 0.01f) { int off = P(10) + (int)lroundf(full * (1 - on * in)); drawInk(dc, IDR_TINTA, RECT{-off, mid - h / 2, full - off, mid - h / 2 + h}, full, big); }   // a pincelada entra pela borda da janela, com a ponta dela na frente
        if (on < 1) drawShade(dc, fWordOff, x, mid, n, P(4), z, 1 - on);
        textMid(dc, f, x, mid, n, mix(mix(C_TEXT, RGB(255, 255, 255), hot), C_WARM, on), P(4)); }
    if (gTab == TAB_SESSAO) { for (int k = 0; k < 2; ++k) addBtn({gWord[k], C_MODE, k}); }
}

// ------------------------------------------------------------ linhas
static void drawTitle(HDC dc, const wchar_t* t, int right) { textMid(dc, fBig, P(48), P(126), t, C_WHITE, P(3)); ++gHeaderTitleTexts; checkFit(L"titulo: " + std::wstring(t), P(48) + textW(dc, fBig, t, P(3)), right); }
static uint64_t rowKey(int i) { const Item& it = ITEMS[i]; return kid(it.name, it.kind * 64 + gTab * 8 + placeOf(i) * 2 + (it.kind == K_PERSON && gShown[it.dyn].found)); }   // o indice muda quando a lista e refeita; o nome nao. Quem convidou tambem esta na lista de amigos: o lugar separa os dois
static void drawRow(HDC dc, int i, RECT r, const RECT& clip, uint64_t id) {
    const Item& it = ITEMS[i]; bool sel = i == gSel, hov = i == gHoverRow && !gModal; int h = r.bottom - r.top, x = r.left + P(14), right = r.right - P(14); RowCtl c = rowCtl(i);
    fillAlpha(dc, RECT{r.left, r.top, r.right, r.top + std::max(1, P(1))}, C_LINE, 255); fillAlpha(dc, r, C_WHITE, (int)(12 * fade(id ^ 1, hov && !sel, 0.14)));   // a faixa do escolhido e do drawRows
    bool tall = tallRow(i); int bh = P(tall ? 44 : 38), my = tall ? r.top + P(32) : (r.top + r.bottom) / 2;
    if (c.kind == RK_SWITCH) { Btn b{RECT{right - P(56), my - P(22), right + P(4), my + P(22)}, C_ACT, i, c.act}; IntersectRect(&b.r, &b.r, &clip); drawSwitch(dc, right - P(52), my - P(14), c.on, addBtn(b), gRunning, id); right -= P(66); }
    else if (c.kind == RK_BTN) { int w = btnWide(dc, c.label, !tall); drawBtn(dc, right - w, my - bh / 2, bh, c.label, {RECT{}, c.act == ACT_WHY ? C_WHY : C_ACT, i, c.act}, c.look, !tall, -1, &clip); right -= w + P(12); }
    else if (c.kind == RK_TEXT) { int w = textSize(dc, fSub, c.label).cx; textMid(dc, fSub, right - w, my, c.label, c.c); right -= w + P(14); }
    if (it.kind == K_PERSON && (sel || hov) && gTab == TAB_AMIGOS) { int rem = actBy(i, "#gente:remover:"); if (rem >= 0) { std::wstring l = actLabel(i, rem); int w = btnWide(dc, l, true); Group g(dc, RECT{right - w, my - bh / 2, right, my + bh / 2 + 1}, fade(id ^ 2, 1, 0.16, 0)); drawBtn(dc, right - w, my - bh / 2, bh, l, {RECT{}, C_ACT, i, rem}, LK_LINE, true, -1, &clip); right -= w + P(12); } }
    COLORREF sc, nc = C_WHITE; bool lit = true;
    if (it.kind == K_PERSON) { const mm::Person& p = gShown[it.dyn].p; int side = gTab == TAB_SESSAO ? 38 : 40; auto f = gFaces.find(p.id); lit = p.relation != "friend" || p.online; drawFaceAt(dc, x, my - P((float)side) / 2, side, f == gFaces.end() ? nullptr : f->second, W8(p.nick), RGB(93, 85, 72), lit ? 255 : 170); x += P(side + 14.f); }
    else if (it.kind == K_DYN || isMod(it.kind)) lit = gSt[i] == ST_ON || (c.kind == RK_TEXT);
    nc = mix(mix(C_SOFT, C_TEXT, fade(id ^ 3, sel, 0.16)), nc, fade(id ^ 4, lit, 0.24)); std::wstring sub = rowSub(i, sc);
    if (tall) { textMid(dc, fName, x, r.top + P(26), cut(dc, fName, it.name, right - x), C_WHITE); std::wstring t = tallText(i); if (!t.empty()) drawWrapped(dc, fSub, RECT{x, r.top + P(44), x + tallWide(i), r.bottom}, t, C_SOFT); return; }
    if (sub.empty()) { textMid(dc, fName, x, my, cut(dc, fName, it.name, right - x), nc); return; }
    textMid(dc, fName, x, r.top + h * 36 / 100, cut(dc, fName, it.name, right - x), nc); textMid(dc, fSub, x, r.top + h * 70 / 100, cut(dc, fSub, sub, right - x), sc);
}
static void drawRows(HDC dc) {
    int st = SaveDC(dc), scroll = (int)lroundf(aScroll.val()), nth = 0, selAt = 0; IntersectClipRect(dc, rList.left, rList.top, rList.right, rList.bottom);
    const bool room = gTab == TAB_SESSAO, enter = !room && now() - gEnterAt < 0.6; std::unordered_map<uint64_t, int> same;   // same: dois itens com o mesmo nome nao podem dividir a chave
    auto onView = [&](const RECT& r) { return r.bottom - scroll > 0 && r.top - gSecH - scroll < rList.bottom - rList.top; };
    for (int i = 0; i < gSel && i < NITEMS; ++i) if (placeOf(i) == PL_ROW && onView(gRowRects[i])) ++selAt;
    if (gSel >= 0 && gSel < NITEMS && placeOf(gSel) == PL_ROW) {   // a faixa do escolhido desliza de uma linha para a outra
        RECT q = gRowRects[gSel]; int t = (int)lroundf(glide(kid(L"faixa", gTab), (float)q.top, 0.18)), b = (int)lroundf(glide(kid(L"faixa fim", gTab), (float)q.bottom, 0.18));
        fillAlpha(dc, RECT{rList.left, rList.top + t - scroll, rList.right, rList.top + b - scroll}, C_WHITE, (int)(23 * fade(kid(L"faixa viva", gTab), 1, 0.16, 0) * (enter ? enterK(selAt) : 1))); }
    for (int i = 0; i < NITEMS; ++i) { if (placeOf(i) != PL_ROW) continue; uint64_t id = rowKey(i); if (int n = same[id]++) id = kid(L"repetido", id + n);
        RECT r = gRowRects[i]; bool seen = onView(r); int dy = (int)lroundf(glide(id ^ 5, (float)r.top, 0.24)) - r.top; float in = fade(id ^ 6, 1, 0.26, enter || room ? 1 : 0); OffsetRect(&r, 0, dy); if (!seen && !onView(r)) continue;   // a lista mudou: as linhas andam ate o lugar novo
        OffsetRect(&r, rList.left, rList.top - scroll); if (enter) in = std::min(in, enterK(nth++));
        Group g(dc, RECT{r.left, r.top - (ITEMS[i].section ? gSecH : 0), r.right, r.bottom + P(14)}, in); Shift s(dc, 0, (1 - in) * P(14));
        if (ITEMS[i].section) { textMid(dc, fSection, r.left + P(14), r.top - P(18), ITEMS[i].section, C_SOFT, P(2)); checkFit(L"grupo: " + std::wstring(ITEMS[i].section), textW(dc, fSection, ITEMS[i].section, P(2)), P(520)); }
        drawRow(dc, i, r, rList, id); }
    RestoreDC(dc, st); float ms = maxScroll(); if (ms > 0) { int vh = rList.bottom - rList.top, th = (int)(vh * vh / (vh + ms)), ty = rList.top + (int)((vh - th) * (aScroll.val() / ms)), x = rList.right + P(8); fillAlpha(dc, RECT{x, rList.top, x + P(3), rList.bottom}, C_WHITE, 18); fillAlpha(dc, RECT{x, ty, x + P(3), ty + th}, C_WHITE, 90); }
}

// ------------------------------------------------------------ Mods: lista a esquerda, o escolhido a direita
static void drawLog(HDC dc, int x, int y, int w, int bottom) {   // resultado da ultima operacao
    if (gLog.empty() && !gRunning) return; if (bottom - y < P(44)) return; int lh = P(19); textMid(dc, fSub, x, y + P(8), gRunning ? T(L"Em andamento") : gLastRc == 0 ? T(L"Última operação: deu certo") : gLastRc > 0 ? T(L"Última operação: deu erro") : T(L"Aviso"), gRunning ? C_WHITE : gLastRc > 0 ? C_ALERT : C_GOLD); y += P(26);
    std::vector<std::wstring> v; for (auto& l : gLog) { std::wstring t = l; while (!t.empty() && t[0] == L' ') t.erase(0, 1); if (!t.empty()) v.push_back(t); }
    int fit = (bottom - y) / lh, from = std::max(0, (int)v.size() - fit); for (int k = from; k < (int)v.size(); ++k) { const std::wstring& L = v[k]; auto has = [&](const wchar_t* t) { return L.find(t) != std::wstring::npos; };   // o INSTALAR.bat escreve sempre em portugues
        COLORREF c = has(L"ERRO") || has(L"FALTA") || has(L"ERRADO") || L.find(T(L"ERRO")) == 0 ? C_ALERT : L.find(L"OK") == 0 || has(L"PRONTO") ? C_GOLD : C_SOFT;
        int left = (int)v.size() - k, high = wrappedHeight(dc, fLog, w, L); if (high > lh && y + high + (left - 1) * lh <= bottom) { drawWrapped(dc, fLog, RECT{x, y, x + w, y + high}, L, c); y += high; } else { text(dc, fLog, x, y, cut(dc, fLog, L, w), c); y += lh; } }
}
static void drawDetail(HDC dc, int i) {
    if (i < 0 || i >= NITEMS) return; const Item& it = ITEMS[i]; int x = rDetail.left, w = rDetail.right - x, y = rDetail.top;
    { HFONT f = wrappedHeight(dc, fPart, w, it.name) > P(82) ? fHead : fPart; int h = wrappedHeight(dc, f, w, it.name); drawWrapped(dc, f, RECT{x, y, x + w, y + h}, it.name, C_WHITE); y += h + P(12); checkFit(L"detalhe: " + std::wstring(it.name), h, P(120)); }
    if (it.tag) { int tw = textW(dc, fSmall, it.tag, P(1)); RECT r = {x, y, x + tw + P(16), y + P(24)}; fillAlpha(dc, r, C_RED, 255); textMid(dc, fSmall, x + P(8), y + P(12), it.tag, C_WARM, P(1)); y += P(36); }
    std::vector<int> show; RowCtl c = rowCtl(i); { int a[3], n = visibleActs(i, a); for (int k = 0; k < n; ++k) if (placeOf(i) == PL_ROW && a[k] != c.act) show.push_back(a[k]); }
    std::vector<std::pair<const wchar_t*, std::wstring>> facts; if (it.kind == K_DYN) { const Dyn& d = gDyn[it.dyn]; const mm::ModRec* m = modOf(d); if (!d.pkg.version.empty()) facts.push_back({T(L"Versão"), W8(d.pkg.version)}); if (!d.pkg.srcName.empty()) facts.push_back({T(L"Arquivo"), W8(d.pkg.srcName)}); if (m) facts.push_back({T(L"No jogo"), F(L"{} arquivos", {std::to_wstring(m->files.size())})}); }
    std::wstring desc = it.desc ? it.desc : L""; int foot = (facts.empty() ? 0 : P(20) + (int)facts.size() * P(30)) + (show.empty() ? 0 : P(58)); HFONT f = fText; int dh = desc.empty() ? 0 : wrappedHeight(dc, f, w, desc); if (y + dh + foot > rDetail.bottom) { f = fSub; dh = wrappedHeight(dc, f, w, desc); }
    if (dh) { drawWrapped(dc, f, RECT{x, y, x + w, y + dh}, desc, C_TEXT); y += dh + P(18); }
    if (!facts.empty()) { fillAlpha(dc, RECT{x, y, x + w, y + std::max(1, P(1))}, RGB(74, 67, 57), 255); y += P(24); int lw = 0; for (auto& q : facts) lw = std::max(lw, (int)textSize(dc, fText, q.first).cx); for (auto& q : facts) { textMid(dc, fText, x, y, q.first, C_SOFT); textMid(dc, fText, x + lw + P(24), y, cut(dc, fText, q.second, w - lw - P(24)), C_WHITE); y += P(30); } y += P(2); }
    if (!show.empty()) { int bx = x; for (int a : show) { std::wstring l = actLabel(i, a); int bw = btnWide(dc, l); if (bx > x && bx + bw > x + w) { bx = x; y += P(54); } checkFit(L"botao: " + l, bw, w); drawBtn(dc, bx, y, P(44), l, {RECT{}, C_ACT, i, a}); bx += bw + P(12); } y += P(62); }
    checkFit(L"detalhe inteiro: " + std::wstring(it.name), y - P(18), rDetail.bottom); drawLog(dc, x, y, w, rDetail.bottom);
}
static void drawMods(HDC dc) {
    int right = P(776); for (int i = 0; i < NITEMS; ++i) if (placeOf(i) == PL_HEAD) { const RECT& r = gRowRects[i]; right = r.left; fillAlpha(dc, r, C_WHITE, (int)(23 * fade(kid(L"adicionar"), i == gSel, 0.16))); drawBtn(dc, r.left, r.top, r.bottom - r.top, ITEMS[i].name, {RECT{}, C_ACT, i, 0}, LK_BRIGHT, false, IC_PLUS); }
    drawTitle(dc, T(L"MODS"), right - P(20));
    if (int ms = modsState()) { const wchar_t* t = modsStateText(ms); COLORREF c = ms == 1 ? C_REDHI : ms == 2 ? C_GOLD : C_GREEN; int x = right - P(26) - textSize(dc, fSub, t).cx, tx = P(48) + textW(dc, fBig, T(L"MODS"), P(3)); checkFit(L"estado dos mods", tx + P(40), x); Group g(dc, RECT{x - P(20), P(108), right - P(20), P(146)}, fade(kid(L"estado", ms), 1, 0.3, 0.45f)); textMid(dc, fSub, x, P(126), t, c); drawRound(dc, x - P(18), P(126) - P(5), P(10), P(10), P(10) / 2.f, c); }
    drawRows(dc); drawDetail(dc, gSel); if (gSel >= 0 && gSel < NITEMS) { static Cross c; cross(dc, c, RECT{P(820), P(96), P(1256), rDetail.bottom + P(8)}, rowKey(gSel) ^ kid(ITEMS[gSel].desc ? ITEMS[gSel].desc : L"", gSt[gSel] + 7 * gRunning)); }
    for (int i = 0; i < NITEMS; ++i) if (placeOf(i) == PL_LINK) { const RECT& r = gRowRects[i]; drawLink(dc, r.left, (r.top + r.bottom) / 2, ITEMS[i].name, {RECT{}, C_ACT, i, 0}, P(400)); fillAlpha(dc, RECT{r.left - P(6), r.top, r.right + P(6), r.bottom}, C_WHITE, (int)(23 * fade(kid(ITEMS[i].name, 3), i == gSel, 0.16))); }
}

// ------------------------------------------------------------ Amigos: lista e busca a esquerda, convites e pedidos a direita
static void drawFind(HDC dc, int i) {
    const RECT& r = gRowRects[i]; bool sel = i == gSel; float lit = fade(kid(L"busca"), sel || i == gHoverRow, 0.16); int mid = (r.top + r.bottom) / 2, x = r.left + P(30), w = r.right - x; drawIcon(dc, IC_FIND, r.left + P(10), mid, 18, mix(C_SOFT, C_WHITE, steps(lit))); fillAlpha(dc, RECT{r.left, r.bottom - std::max(1, P(1)), r.right, r.bottom}, mix(C_EDGE, C_WHITE, lit), 255);
    int st = SaveDC(dc); IntersectClipRect(dc, x - P(1), r.top, r.right, r.bottom); int tw = textSize(dc, fText, gFind).cx, off = std::max(0, tw - w + P(4)); if (gFind.empty()) { textMid(dc, fText, x + P(3), mid, ITEMS[i].name, C_SOFT); checkFit(L"campo de procurar", textSize(dc, fText, ITEMS[i].name).cx, w - P(4)); } else textMid(dc, fText, x - off, mid, gFind, C_WHITE);
    if (sel) fillAlpha(dc, RECT{x - off + tw, mid - P(11), x - off + tw + std::max(1, P(1.5f)), mid + P(11)}, C_WHITE, 255); RestoreDC(dc, st);
}
static float asideK(int i, int& dy) { uint64_t id = rowKey(i); const RECT& r = gRowRects[i]; dy = (int)lroundf(glide(id ^ 5, (float)r.top, 0.24)) - r.top; return std::min(fade(id ^ 6, 1, 0.32, 0), enterK(3)); }   // convite ou pedido: entra pela direita e, quando outro sai, anda ate o lugar dele
static void drawCard(HDC dc, int i) {   // convite para a sessao
    int dy; const float in = asideK(i, dy); const RECT& r = gRowRects[i]; Shift down(dc, 0, (float)dy); Group g(dc, RECT{r.left, r.top, W, r.bottom}, in); Shift s(dc, (1 - in) * P(40), 0); const mm::Person& p = gShown[ITEMS[i].dyn].p; auto f = gFaces.find(p.id); drawArt(dc, IDR_TINTA, r); int x = r.left + P(30), y = r.top + P(24), w = r.right - P(36) - x - P(62); drawFaceAt(dc, x, y, 48, f == gFaces.end() ? nullptr : f->second, W8(p.nick), RGB(28, 13, 11));
    std::wstring t = cardText(p); int th = std::min(wrappedHeight(dc, fSub, w, t), P(48)); drawWrapped(dc, fSub, RECT{x + P(62), y + (P(48) - th) / 2 + P(2), x + P(62) + w, y + P(52)}, t, C_WARM); checkFit(L"convite", wrappedHeight(dc, fSub, w, t), P(50));
    int a[3], n = visibleActs(i, a), bx = x; for (int k = 0; k < n; ++k) bx += drawBtn(dc, bx, r.bottom - P(60), P(38), actLabel(i, a[k]), {RECT{}, C_ACT, i, a[k]}, k || n == 1 ? LK_PAPER : LK_FILL, true) + P(12); checkFit(L"botoes do convite", bx, r.right - P(20)); if (i == gSel) frame(dc, RECT{r.left + P(16), r.top + P(14), r.right - P(20), r.bottom - P(12)}, C_WARM);
}
static void drawAsk(HDC dc, int i) {   // pedido de amizade
    int dy; const float in = asideK(i, dy); const RECT& r = gRowRects[i]; Shift down(dc, 0, (float)dy); Group g(dc, RECT{r.left, r.top, W, r.bottom}, in); Shift s(dc, (1 - in) * P(40), 0); const mm::Person& p = gShown[ITEMS[i].dyn].p; auto f = gFaces.find(p.id); int mid = (r.top + r.bottom) / 2, right = r.right; fillAlpha(dc, RECT{r.left, r.top, r.right, r.top + std::max(1, P(1))}, C_LINE, 255); fillAlpha(dc, r, C_WHITE, (int)fade(rowKey(i) ^ 7, i == gSel ? 23.f : i == gHoverRow ? 12.f : 0.f, 0.16));
    { RECT q = {right - P(40), mid - P(20), right, mid + P(20)}; Btn b{q, C_ACT, i, 1}; drawIcon(dc, IC_X, right - P(20), mid, 18, mix(C_SOFT, C_WHITE, steps(hotK(b, addBtn(b))))); right -= P(44); } { std::wstring l = actLabel(i, 0); int w = btnWide(dc, l, true); drawBtn(dc, right - w, mid - P(19), P(38), l, {RECT{}, C_ACT, i, 0}, LK_BRIGHT, true); right -= w + P(10); }
    drawFaceAt(dc, r.left, mid - P(20), 40, f == gFaces.end() ? nullptr : f->second, W8(p.nick), RGB(93, 85, 72)); textMid(dc, fName, r.left + P(52), mid, cut(dc, fName, W8(p.nick), right - r.left - P(52)), C_WHITE);
}
static void drawFriends(HDC dc) {
    drawTitle(dc, T(L"AMIGOS"), P(430)); int first = -1, cards = 0; for (int i = 0; i < NITEMS; ++i) { if (placeOf(i) == PL_HEAD) drawFind(dc, i); if (placeOf(i) != PL_FIX || hiddenRow(i)) continue; if (gShown[ITEMS[i].dyn].p.relation == "invite") { drawCard(dc, i); ++cards; } else { if (first < 0) first = i; drawAsk(dc, i); } }
    int x = rDetail.left; if (first >= 0) { textMid(dc, fWho, x, gRowRects[first].top - P(20), T(L"Pedidos de amizade"), C_WHITE); checkFit(L"pedidos", textSize(dc, fWho, T(L"Pedidos de amizade")).cx, P(400)); }
    if (gHidden) textMid(dc, fSub, x, P(BAR_Y - 24), F(L"E mais {}. Responda estes primeiro", {std::to_wstring(gHidden)}), C_SOFT);
    if (first < 0 && !cards && !gPeopleOf.empty()) drawWrapped(dc, fSub, RECT{x, P(178), P(1232), P(300)}, T(L"Pedidos de amizade e convites para a sessão aparecem aqui."), C_SOFT);
    drawRows(dc);
}

// ------------------------------------------------------------ painel da sessao privada, em cima do Inicio
static int sessionPanel(HDC dc, int top, bool dry) {   // devolve a altura; dry = so mede
    gDry = dry; int x = P(828), right = P(1206), w = right - x, y = top + P(26), main1 = -1, inv = -1, note = -1, rows = 0, people = 0; bool stale = false; for (int i = 0; i < NITEMS; ++i) { if (ITEMS[i].kind == K_PRIVATE) main1 = i; else if (isOp(ITEMS[i], "#convite")) inv = i; else if (isOp(ITEMS[i], "#addconv")) note = i; else { rows += rowHigh(i); if (ITEMS[i].kind != K_NOTE) ++people; else stale = true; } }
    auto flow = [&](int i) { int a[3], n = i < 0 ? 0 : visibleActs(i, a), bx = x; for (int k = 0; k < n; ++k) { std::wstring l = actLabel(i, a[k]); int bw = btnWide(dc, l); if (bx > x && bx + bw > right) { bx = x; y += P(52); } if (!dry) checkFit(L"botao: " + l, bw, w); drawBtn(dc, bx, y, P(42), l, {RECT{}, C_ACT, i, a[k]}, gPrivate || k ? LK_LINE : LK_BRIGHT); bx += bw + P(10); } if (n) y += P(42); };
    if (!dry) { textMid(dc, fCode, x, y + P(10), T(L"SESSÃO PRIVADA"), C_WHITE, P(2)); ++gHeaderTitleTexts; checkFit(L"titulo da sessao", textW(dc, fCode, T(L"SESSÃO PRIVADA"), P(2)), w); } y += P(40);
    if (gPrivate) {
        std::wstring cp = T(L"Copiar"); int cw = btnWide(dc, cp, true, true); if (!dry) { fillAlpha(dc, RECT{x, y, right, y + P(58)}, C_BAR, 255); std::wstring code = gPrivatePwd.empty() ? std::wstring(T(L"Sem código")) : gPrivatePwd; HFONT f = textSize(dc, fCode, code).cx > w - cw - P(40) ? fSub : fCode; textMid(dc, f, x + P(16), y + P(29), cut(dc, f, code, w - cw - P(40)), C_WHITE); }
        drawBtn(dc, right - cw - P(8), y + P(9), P(40), cp, {RECT{}, C_COPYCODE}, LK_BRIGHT, true, IC_COPY); y += P(70); flow(main1); y += P(26);
        if (inv >= 0) { int a[3], n = visibleActs(inv, a), lx = x; for (int k = 0; k < n; ++k) { std::wstring l = actLabel(inv, a[k]); int lw = textSize(dc, fLab, l).cx; if (lx > x && lx + lw > right) { lx = x; y += P(32); } drawLink(dc, lx, y, l, {RECT{}, C_ACT, inv, a[k]}, w); lx += lw + P(26); } y += P(28); }
    } else { std::wstring t = T(L"Só entra quem tiver o mesmo código. Crie um e mande para quem você confia, ou digite o código de um amigo.\n\nÉ um método de jogadores, não um recurso da Rockstar. Ninguém relata ban por ele, mas não há garantia."); int h = wrappedHeight(dc, fSub, w, t); if (stale) h = -P(18); else if (!dry) drawWrapped(dc, fSub, RECT{x, y, right, y + h}, t, C_TEXT); y += h + P(18); flow(main1); y += P(10); }
    if (gPrivate || people) { std::wstring l = T(L"Quem tem o código"); int cw = 0; if (note >= 0) { std::wstring a = actLabel(note, 0); cw = btnWide(dc, a, true); drawBtn(dc, right - cw, y, P(34), a, {RECT{}, C_ACT, note, 0}, LK_LINE, true); } if (!dry) { textMid(dc, fText, x, y + P(17), l, C_WHITE); checkFit(L"quem tem o codigo", textSize(dc, fText, l).cx + cw + P(10), w); } y += P(44); }
    if (!rows && gPrivate) { std::wstring t = T(L"Ninguém ainda. Convide pela tela AMIGOS, ou anote para quem você mandou."); int h = wrappedHeight(dc, fSub, w, t); if (!dry) drawWrapped(dc, fSub, RECT{x, y, right, y + h}, t, C_SOFT); y += h + P(4); }
    if (rows) { int h = std::min(rows, std::max(P(58), P(494) - (y - top))); rList.top = y; rList.bottom = y + h; y += h; } gDry = false; return y + P(18) - top;
}
static void drawSession(HDC dc) {   // sobe do botao da barra e desce para ele
    static HDC last; static RECT box; const bool open = gTab == TAB_SESSAO; const float k = fade(kid(L"painel"), open, 0.26); if (k <= 0.004f) return; const float dy = (1 - k) * P(28);
    if (!open) { RECT r = box; OffsetRect(&r, 0, (int)lroundf(dy)); if (last) over(dc, r, last, box.left, box.top, k); return; }   // fechando: os itens ja sao de outra tela, entao usa a copia
    const int grow = (int)lroundf(glide(kid(L"painel topo"), (float)gPanel.top, 0.24)) - gPanel.top; box = {gPanel.left, gPanel.top + grow, gPanel.right, gPanel.bottom};
    Group g(dc, RECT{box.left, box.top, box.right, box.bottom + P(28)}, k);
    { Shift s(dc, 0, dy); fillAlpha(dc, box, C_BOX, 255); frame(dc, box, C_EDGE); addBtn({gPanel, C_ROOMTAB}); int st = SaveDC(dc); IntersectClipRect(dc, box.left + 1, box.top + 1, box.right - 1, box.bottom - 1); { Shift s2(dc, 0, (float)grow); sessionPanel(dc, gPanel.top, false); drawRows(dc); } RestoreDC(dc, st);
      if (!gStill) BitBlt(sheet(last), box.left, box.top, box.right - box.left, box.bottom - box.top, dc, box.left, box.top, SRCCOPY); }
}
static void drawSettings(HDC dc) { drawTitle(dc, T(L"AJUSTES"), P(960)); drawRows(dc); }

// ------------------------------------------------------------ comandos dos botoes
static void doCmd(Btn b) {
    switch (b.cmd) {
        case C_ACT: if (b.item >= 0 && b.item < NITEMS) { if (placeOf(b.item) == PL_ROW || placeOf(b.item) == PL_FIX) select(b.item); requestAct(b.item, b.act); } break;
        case C_WHY: if (b.item >= 0 && b.item < NITEMS && ITEMS[b.item].kind == K_DYN) { select(b.item); whyNot(ITEMS[b.item].dyn); } break;
        case C_TAB: switchTab(b.item); break; case C_PROFILE: openConta(false); break; case C_GEARS: switchTab(TAB_AJUSTES); break;
        case C_MODE: switchTab(TAB_INICIO); select(b.item); break; case C_PLAY: playGame(); break; case C_PANEL: switchTab(gTab == TAB_SESSAO ? TAB_INICIO : TAB_SESSAO); break;
        case C_FRIENDS: { std::string id = b.item >= 0 && b.item < (int)gPeople.size() ? gPeople[b.item].id : ""; switchTab(TAB_AMIGOS); for (int i = 0; i < NITEMS && !id.empty(); ++i) if (ITEMS[i].kind == K_PERSON && !gShown[ITEMS[i].dyn].found && gShown[ITEMS[i].dyn].p.id == id) { select(i); break; } break; }
        case C_COPYCODE: copyCode(); break; default: break;
    }
}
static int sceneId() { return pickerOpen() ? 100 : contaOpen() ? 200 + gTela : gTab == TAB_SESSAO ? TAB_INICIO : gTab; }
static void render() {
    static int was = -1; static float dir = 1; ++gFrameNo; gBtns.clear(); const int id = sceneId();
    if (id != was) { if (was >= 0 && !gStill) { if (id == 100 || (id >= 200 && gCtFirst)) BitBlt(sheet(gPrev), 0, 0, W, H, gBack, 0, 0, SRCCOPY); else std::swap(sheet(gScene), sheet(gPrev)); aScene.go(0, 1, 0.32); } dir = id > was ? 1.f : -1.f; gEnterAt = now(); wake(0.62); was = id; }   // a tela antiga some enquanto a nova entra; se a nova nao tem as barras, elas somem junto
    if (gTw.size() > 3000) for (auto it = gTw.begin(); it != gTw.end();) if (it->second.seen + 1 < gFrameNo) it = gTw.erase(it); else ++it;
    BitBlt(gBack, 0, 0, W, H, gBg, 0, 0, SRCCOPY); const float open = aOpen.val(), k = aScene.live() ? aScene.val() : 1.f; const bool pick = pickerOpen(), conta = contaOpen();
    { Shift s(gBack, id == TAB_INICIO ? 0 : (1 - k) * dir * P(30), 0); if (pick) drawPicker(gBack, open); else if (conta) drawConta(gBack, open); else if (id == TAB_INICIO) drawHome(gBack); else if (gTab == TAB_MODS) drawMods(gBack); else if (gTab == TAB_AMIGOS) drawFriends(gBack); else drawSettings(gBack); }
    if (k < 1) over(gBack, RECT{0, 0, W, H}, gPrev, 0, 0, 1 - k); if (!gStill) BitBlt(sheet(gScene), 0, 0, W, H, gBack, 0, 0, SRCCOPY); if (pick) return;
    { float b = fade(kid(L"barra de cima"), 1, 0.3, gFrameNo > 12 ? 0 : 1); Group g(gBack, RECT{0, 0, W, P(TOP_H)}, b); drawTop(gBack, !conta || !gCtFirst); }
    if (!conta || !gCtFirst) { float b = fade(kid(L"barra de baixo"), 1, 0.3, gFrameNo > 12 ? 0 : 1); Group g(gBack, RECT{0, P(BAR_Y), W, H}, b); drawBar(gBack); } if (conta) return;
    drawSession(gBack); drawToast(gBack); drawModal(gBack);
}
