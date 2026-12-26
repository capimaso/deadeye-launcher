// ============================================================ abas (barra lateral), aba Sessao
// Incluido depois do manager.inc.
#include <ctime>

static const wchar_t* tabName(int t) { return t == TAB_SESSAO ? T(L"SESSÃO") : t == TAB_MODS ? T(L"MODS") : t == TAB_AMIGOS ? T(L"AMIGOS") : t == TAB_PEDIDOS ? T(L"PEDIDOS") : t == TAB_CONVITES ? T(L"CONVITES") : T(L"AJUSTES"); }
static int gTabSel[TAB_N] = {0, 0, -1, 0, 0, 0};
static void drawTabCount(HDC dc, int t, int x, int top, int h, int right, float open); static int countWidth(int t); static void roomTouched(); static void roomUpdateCode(); static void pushRoom();
static bool friendOp(const char* op); static void friendsTabOpened(); static int friendAsks();
static void openPicker(bool first); static void openConta(bool first);

static RECT gTabRect[TAB_N], gProfRect; static const int PROF_HOVER = 50, PROF_SIDE = 72;
static void drawProfile(HDC dc, int x, int y, int w, float open);
static std::wstring gTip; static POINT gTipAt{};

// ------------------------------------------------------------ sessao: convidados (quem recebeu a senha)
static fs::path guestsFile() { return gL.app / "sessao-convidados.txt"; }
static void loadGuests() { gGuests.clear(); std::ifstream f(guestsFile(), std::ios::binary); std::string line; while (std::getline(f, line)) { if (!line.empty() && line.back() == '\r') line.pop_back(); if (!line.empty()) gGuests.push_back(W8(line)); } }
static void saveGuests() { std::ofstream f(guestsFile(), std::ios::binary | std::ios::trunc); for (auto& g : gGuests) f << N8(g) << "\r\n"; }
static bool gModsInGame = false;   // ha mods na pasta do jogo (carregador, .asi ou lml)
static void updateSessionBlock() {
    gModsInGame = gHaveGame && !mm::onlineBlockers(fs::path(gGame)).empty();
}
// 0 = outra aba ou sem pasta do jogo, 1 = nenhum mod, 2 = guardados, 3 = instalados (ligados ou nao, pelo app ou a mao).
static int modsState() {
    if (gTab != TAB_MODS || !gHaveGame) return 0; if (gSavedMode()) return 2; if (gModsInGame) return 3;
    for (int i = 0; i < NITEMS; ++i) { Kind k = ITEMS[i].kind; if ((k == K_ASI || k == K_LML || k == K_BASE || k == K_RDO || k == K_WHY || k == K_DYN) && (gSt[i] == ST_ON || gSt[i] == ST_OFF)) return 3; }
    return 1;
}
static const wchar_t* modsStateText(int s) { return s == 1 ? T(L"MODS NÃO INSTALADOS") : s == 2 ? T(L"MODS GUARDADOS") : s == 3 ? T(L"MODS INSTALADOS") : L""; }
static bool sessionBlocked() { return gPirate.pirate || gModsInGame; }
static std::wstring pirateText();
static std::wstring blockText() {
    if (gPirate.pirate) return pirateText();
    return T(L"Há mods na pasta do jogo. Use \"Desinstalar todos\" na aba MODS antes de criar uma sessão do Online.");
}
static std::wstring pirateText() {
    std::wstring m = gPirate.markers.empty() ? L"" : W8(gPirate.markers[0]);
    return F(L"Esta cópia do jogo parece pirata (achei {} na pasta do jogo). O Red Dead Online só funciona no jogo original.", {m});
}
static std::wstring inviteText() {
    return F(L"Sessão privada no Red Dead Online\r\nCódigo: {}\r\n\r\nCom o DeadEye Launcher: aba SESSÃO > CRIAR OU ENTRAR, digite o mesmo código.\r\nSem o app: ponha o arquivo startup.meta que eu te mandar em <pasta do jogo>\\x64\\data e abra o Online.\r\nQuem entrar primeiro abre a sessão; os outros caem nela.", {gPrivatePwd});
}
static std::wstring gTestClip;   // as fotos de teste nao mexem na area de transferencia de quem esta usando o PC
static bool copyText(const std::wstring& t) {
    if (gShotMode) { gTestClip = t; return true; }
    if (!OpenClipboard(gWnd)) return false; EmptyClipboard();
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * sizeof(wchar_t)); if (!h) { CloseClipboard(); return false; }
    memcpy(GlobalLock(h), t.c_str(), (t.size() + 1) * sizeof(wchar_t)); GlobalUnlock(h);
    bool ok = SetClipboardData(CF_UNICODETEXT, h) != nullptr; CloseClipboard(); return ok;
}
static std::wstring pasteText() {
    if (gShotMode) return gTestClip; std::wstring s; if (!OpenClipboard(gWnd)) return s;
    HANDLE h = GetClipboardData(CF_UNICODETEXT); if (h) { const wchar_t* p = (const wchar_t*)GlobalLock(h); if (p) { s.assign(p, wcsnlen(p, GlobalSize(h) / sizeof(wchar_t))); GlobalUnlock(h); } }
    CloseClipboard(); return s;
}
extern const char* STARTUP_META;
static void saveFriendFile() {   // pasta na Area de Trabalho com o startup.meta pronto e um leia-me
    PWSTR d = nullptr; if (FAILED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &d))) return;
    fs::path dir = fs::path(d) / F(L"Sessao RDR2 - {}", {gPrivatePwd}); CoTaskMemFree(d);
    std::error_code ec; fs::create_directories(dir, ec);
    bool ok = !ec;
    { std::ofstream f(dir / "startup.meta", std::ios::binary | std::ios::trunc); f << STARTUP_META << N8(gPrivatePwd) << "\r\n"; ok = ok && f.good(); }
    { std::ofstream f(dir / T(L"LEIA-ME.txt"), std::ios::binary | std::ios::trunc); f << N8(inviteText()) << "\r\n\r\n" << N8(T(L"Para voltar às sessões públicas, apague o startup.meta da pasta x64\\data.")) << "\r\n"; }
    gLog.clear();
    if (ok) { gLog.push_back(T(L" OK    Pasta para os amigos criada na Área de Trabalho:")); gLog.push_back(L"       " + dir.wstring()); gLastRc = 0; ShellExecuteW(gWnd, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); toast(T(L"PRONTO"), T(L"Mande o startup.meta só para quem você confia"), false); }
    else { gLog.push_back(T(L" ERRO  Não consegui criar a pasta na Área de Trabalho.")); gLastRc = 1; toast(T(L"ALGO DEU ERRADO"), T(L"Veja a linha em vermelho"), true); }
}
static void buildSessionItems() {
    bool pir = gPirate.pirate;
    std::wstring st = gPrivate ? F(L"Ativa. Código: {}", {gPrivatePwd}) : std::wstring(T(L"Desligada: o Online usa as sessões públicas."));
    Item s{T(L"SESSÃO PRIVADA"), T(L"Sessão privada"), WP(T(L"Só entra quem tiver o mesmo código de sessão. Você cria um código e manda para quem confia. Para entrar na sessão de um amigo, use o código dele aqui.") + (L"\n\n" + st) +
        T(L"\n\nAntes do Online, use \"Desinstalar todos\" na aba MODS. É um método de jogadores (arquivo startup.meta), não um recurso da Rockstar. Ninguém relata ban por ele, mas não há garantia.")),
        K_PRIVATE, L"x64\\data\\startup.meta", {{T(L"CRIAR OU ENTRAR"), "!privada"}, {T(L"VOLTAR AO PÚBLICO"), "!publica"}}, false, nullptr};
    gItems.push_back(s); pushRoom();
    Item c{T(L"MANDAR O CÓDIGO"), T(L"Convidar amigos"), WP(T(L"Amigos com conta no app: escolha a pessoa na aba AMIGOS e use CONVIDAR PARA A SESSÃO.\n\nCOPIAR CONVITE: copia o código e as instruções para colar no WhatsApp ou no Discord.\nARQUIVO PARA AMIGO: cria na Área de Trabalho uma pasta com o startup.meta pronto, para quem não tem este app.\n\nMande só para quem você confia: quem tiver o código entra.")),
        K_SESSION, nullptr, {{T(L"COPIAR CONVITE"), "#convite"}, {T(L"ARQUIVO PARA AMIGO"), "#arquivo-amigo"}}, false, nullptr};
    gItems.push_back(c);
    bool first = true;
    for (size_t k = 0; k < gGuests.size() && k < 60; ++k) {
        Item g{first ? T(L"QUEM TEM O CÓDIGO") : nullptr, WP(gGuests[k]), WP(F(L"Você anotou que mandou o código para {}.\n\nEsta lista é sua: o jogo não informa quem está na sessão. A aba AMIGOS mostra quem está online.\n\nTrocou o código? Quem está aqui precisa receber o novo.", {gGuests[k]})),
            K_GUEST, nullptr, {{T(L"TIRAR DA LISTA"), AP("#rmconv:" + std::to_string(k))}}, false, nullptr};
        first = false; gItems.push_back(g);
    }
    Item a{first ? T(L"QUEM TEM O CÓDIGO") : nullptr, T(L"Anotar convidado"), WP(T(L"Anote para quem você mandou o código, para lembrar de avisar quando trocar.\n\nO jogo não informa quem está na sessão. A aba AMIGOS mostra quem está online.")),
        K_SESSION, nullptr, {{T(L"ANOTAR"), "#addconv"}}, false, nullptr};
    gItems.push_back(a);
    (void)pir;
}

static bool tabOp(const char* op) {
    if (friendOp(op)) return true; if (!strcmp(op, "#sala:codigo")) { roomUpdateCode(); return true; }
    if (!strncmp(op, "#url:", 5)) { ShellExecuteW(gWnd, L"open", W8(op + 5).c_str(), nullptr, nullptr, SW_SHOWNORMAL); return true; }
    if (!strcmp(op, "#convite")) {
        if (sessionBlocked()) { info(gPirate.pirate ? T(L"CÓPIA PIRATA") : T(L"MODS INSTALADOS"), blockText()); return true; }
        if (!gPrivate) { info(T(L"CONVIDAR AMIGOS"), T(L"Crie a sessão privada primeiro (CRIAR OU ENTRAR).")); return true; }
        bool ok = copyText(inviteText()); toast(ok ? T(L"CONVITE COPIADO") : T(L"ALGO DEU ERRADO"), ok ? T(L"Cole no WhatsApp ou no Discord") : T(L"Não consegui usar a área de transferência"), !ok); return true; }
    if (!strcmp(op, "#arquivo-amigo")) {
        if (sessionBlocked()) { info(gPirate.pirate ? T(L"CÓPIA PIRATA") : T(L"MODS INSTALADOS"), blockText()); return true; }
        if (!gPrivate) { info(T(L"CONVIDAR AMIGOS"), T(L"Crie a sessão privada primeiro (CRIAR OU ENTRAR).")); return true; }
        saveFriendFile(); return true; }
    if (!strcmp(op, "#idioma")) { if (!gRunning) openPicker(false); return true; }
    if (!strcmp(op, "#conta")) { openConta(false); return true; }
    if (!strcmp(op, "#addconv")) { gPwdInput.clear(); openModal(M_TEXTNAME, T(L"ANOTAR CONVIDADO"), T(L"Nome de quem recebeu o código:"), {{T(L"ANOTAR"), L"ENTER", B_ADDGUEST}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); return true; }
    if (!strncmp(op, "#rmconv:", 8)) { size_t k = (size_t)atoi(op + 8); if (k < gGuests.size()) { gGuests.erase(gGuests.begin() + k); saveGuests(); rebuildAll(); kick(); } return true; }
    return false;
}
static void genPassword() {   // senha forte: 12 letras/numeros sorteados pelo Windows
    static const char* A = "abcdefghjkmnpqrstuvwxyz23456789"; gPwdInput.clear();
    for (int k = 0; k < 12; ++k) { unsigned int r = 0; rand_s(&r); gPwdInput.push_back((wchar_t)A[r % 31]); }
    kick();
}

// ------------------------------------------------------------ desenho da barra lateral e da dica
static int tabH(int t) { return P(t == TAB_CONVITES ? 42 : 58); }   // CONVITES fica dentro de SESSAO: menor e recuada
static int tabIn(int t) { return t == TAB_CONVITES ? P(18) : 0; }
static int tabTop(int t) { return P(HEADER_RULE_Y + 20 + PROF_SIDE + 42) + (t > TAB_SESSAO ? P(58) : 0) + (t > TAB_CONVITES ? P(48) + (t - TAB_CONVITES - 1) * P(62) : 0); }   // abaixo da foto e do nome
static void drawSidebar(HDC dc, float open) {
    int x0 = P(40), w = P(196) - x0;
    int ox = (int)((1 - open) * -P(18));
    if (!aTab.on && aTab.to == 0 && aTab.from == 0) aTab.go((float)tabTop(gTab), (float)tabTop(gTab), 0.001);
    drawProfile(dc, x0 + P(8) + ox, P(HEADER_RULE_Y + 20), w - P(8), open); gProfRect = {x0 + P(2), P(HEADER_RULE_Y + 14), x0 + w, P(HEADER_RULE_Y + 20 + PROF_SIDE + 34)};
    int bh = tabH(gTab) - P(6), by = (int)aTab.val() + (tabH(gTab) - bh) / 2;   // pincelada mais alta que as letras
    blendBmp(dc, x0 - P(16) + ox + tabIn(gTab), by, w + P(24) - tabIn(gTab), bh, gBrushRed, gBrushW, gBrushH, (int)(255 * open));
    for (int t = 0; t < TAB_N; ++t) {
        int y = tabTop(t), h = tabH(t); HFONT tf = t == TAB_CONVITES ? fBtn : fTab;
        RECT r = {x0 + ox + tabIn(t), y, x0 + w + ox, y + h}; gTabRect[t] = {x0, y, x0 + w, y + h};
        bool sel = t == gTab, dim = t == TAB_SESSAO && sessionBlocked();
        if (!sel && t == gTabHover) fillAlpha(dc, r, C_WHITE, 14);
        COLORREF c = sel ? (dim ? RGB(214, 190, 182) : RGB(255, 250, 242)) : dim ? C_FAINT : t == gTabHover ? C_WHITE : C_DIM;
        int sp = P(2), tw = 0, room = P(218) - (r.left - ox + P(12)), cw = countWidth(t); if (cw) cw += P(4); else room = w - tabIn(t) - P(14);   // nome comprido em outro idioma: aperta as letras, depois diminui
        for (int k = 0; k < 6; ++k) { if (k == 1) sp = P(1); if (k == 2) { tf = fSection; sp = P(1.5f); } if (k == 3) sp = P(0.5f); if (k == 4) tf = fN1; if (k == 5) { tf = fN2; sp = 0; } tw = textW(dc, tf, tabName(t), sp) - sp; if (tw + cw <= room) break; }
        textCapsV(dc, tf, r.left + P(12), r.top, h, tabName(t), c, sp); checkFit(L"aba " + std::wstring(tabName(t)), tw + cw, room); drawTabCount(dc, t, r.left + P(12) + tw + P(4), r.top, h, P(218), open);
    }
    drawPlay(dc, ox);
    fillAlpha(dc, RECT{P(222), P(HEADER_RULE_Y + 18), P(223), P(636)}, C_WHITE, 26);   // linha vertical
}
static void drawTip(HDC dc) {
    if (gTip.empty() || gModal) return;
    int tw = P(340), th = wrappedHeight(dc, fSmall, tw - P(24), gTip) + P(20);
    int x = gTipAt.x + P(16), y = gTipAt.y + P(18); if (x + tw > W - P(8)) x = W - P(8) - tw; if (y + th > H - P(8)) y = gTipAt.y - th - P(8);
    fillAlpha(dc, RECT{x, y, x + tw, y + th}, RGB(8, 7, 6), 240);
    HPEN pen = CreatePen(PS_SOLID, 1, C_REDHI); HGDIOBJ op = SelectObject(dc, pen); HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, x, y, x + tw, y + th); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(pen);
    drawWrapped(dc, fSmall, RECT{x + P(12), y + P(10), x + tw - P(12), y + th}, gTip, RGB(230, 222, 210));
}
static void switchTab(int t) {
    if (t < 0 || t >= TAB_N || t == gTab) return;
    gTabSel[gTab] = gSel; aTab.go(aTab.val(), (float)tabTop(t), 0.26); gTab = (Tab)t;
    gItems.clear(); buildItems(); layout(); refreshStatus();
    int s = gTabSel[gTab]; gSel = s >= 0 && s < NITEMS ? s : 0; gPrevSel = gSel;
    aSel.go((float)gRowRects[gSel].top, (float)gRowRects[gSel].top, 0.001); gScrollTarget = 0; ensureVisible(gSel); aScroll.go(gScrollTarget, gScrollTarget, 0.001);
    aDetail.go(0, 1, 0.22); kick(); friendsTabOpened();
}
