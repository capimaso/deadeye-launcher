// ============================================================ telas do app: qual esta aberta, o Inicio e a sessao privada
// Incluido depois do manager.inc.
#include <ctime>

static Tab tabByName(const std::wstring& a) { return a == L"inicio" ? TAB_INICIO : a == L"sessao" ? TAB_SESSAO : a == L"ajustes" ? TAB_AJUSTES : a == L"amigos" ? TAB_AMIGOS : TAB_MODS; }
static std::wstring gTabSel[TAB_N];   // o item escolhido em cada tela, pelo nome: a lista pode mudar
static void roomTouched(); static void roomUpdateCode(); static void pushRoom(); static bool friendOp(const char* op); static void friendsTabOpened(); static int friendAsks(); static bool hiddenRow(int i);
static void openPicker(bool first); static void openConta(bool first);

// ------------------------------------------------------------ Historia ou Online: o que o JOGAR abre
static const wchar_t* modeName(int m) { return m == MODE_ONLINE ? T(L"jogo|ONLINE") : T(L"HISTÓRIA"); }
static void setMotion(bool on);   // idioma.inc
static fs::path modeFile() { return gL.app / "modo.txt"; }
static void loadMode() { std::ifstream f(modeFile(), std::ios::binary); std::string s; f >> s; gMode = s == "online" ? MODE_ONLINE : MODE_HISTORIA; }
static void setMode(int m) { if (m == gMode) return; gMode = m; { std::ofstream f(modeFile(), std::ios::binary | std::ios::trunc); f << (m == MODE_ONLINE ? "online\r\n" : "historia\r\n"); } layout(); kick(); }
static void buildHomeItems() { for (int m : {MODE_HISTORIA, MODE_ONLINE}) { Item x{}; x.name = modeName(m); x.kind = K_MODE; gItems.push_back(x); } }

// ------------------------------------------------------------ sessao: convidados (quem recebeu a senha)
static fs::path guestsFile() { return gL.app / "sessao-convidados.txt"; }
static void loadGuests() { gGuests.clear(); std::ifstream f(guestsFile(), std::ios::binary); std::string line; while (std::getline(f, line)) { if (!line.empty() && line.back() == '\r') line.pop_back(); if (!line.empty()) gGuests.push_back(W8(line)); } }
static void saveGuests() { std::ofstream f(guestsFile(), std::ios::binary | std::ios::trunc); for (auto& g : gGuests) f << N8(g) << "\r\n"; }
static void updateSessionBlock() {
    gModsInGame = gHaveGame && !mm::onlineBlockers(fs::path(gGame)).empty();
}
static void countMods() {   // para a barra de baixo, em qualquer tela
    gModsOn = gModsHave = 0; gModsOff = false; if (!gHaveGame) return; bool rdo = false; auto add = [](St s) { gModsOn += s == ST_ON; gModsHave += s == ST_ON || s == ST_OFF; };
    if (gHasLauncher) for (auto& c : CURATED) { if (c.kind == K_RDO) { if (rdo) continue; rdo = true; } if (c.kind == K_ASI || c.kind == K_LML || c.kind == K_BASE || c.kind == K_RDO || c.kind == K_WHY) add(probeItem(c, 0)); }
    for (auto& m : gS.mods) add(m.on ? ST_ON : ST_OFF);
    gModsOff = gModsHave && (!gModsOn || (!gLoaderOn && exists(gGame + L"\\dinput8.dll.off")));
}
// 0 = sem pasta do jogo, 1 = nenhum mod, 2 = guardados, 3 = instalados (ligados ou nao, pelo app ou a mao)
static int modsNow() { return !gHaveGame ? 0 : gSavedMode() ? 2 : gModsInGame || gModsHave ? 3 : 1; }
static int modsState() { return gTab == TAB_MODS ? modsNow() : 0; }
static const wchar_t* modsStateText(int s) { return s == 1 ? T(L"Mods não instalados") : s == 2 ? T(L"Mods guardados") : s == 3 ? T(L"Mods instalados") : L""; }
static std::wstring pirateText() {
    std::wstring m = gPirate.markers.empty() ? L"" : W8(gPirate.markers[0]);
    return F(L"Esta cópia do jogo parece pirata (achei {} na pasta do jogo). O Red Dead Online só funciona no jogo original.", {m});
}
static std::wstring inviteText() {
    return F(L"Sessão privada no Red Dead Online\r\nCódigo: {}\r\n\r\nCom o DeadEye Launcher: INÍCIO > ONLINE > Sessão privada > Criar ou entrar, e digite o mesmo código.\r\nSem o app: ponha o arquivo startup.meta que eu te mandar em <pasta do jogo>\\x64\\data e abra o Online.\r\nQuem entrar primeiro abre a sessão; os outros caem nela.", {gPrivatePwd});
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
    else { gLog.push_back(T(L" ERRO  Não consegui criar a pasta na Área de Trabalho.")); gLastRc = 1; showFail(); }
}
static void copyCode() { if (!gPrivatePwd.empty() && copyText(gPrivatePwd)) toast(T(L"CÓDIGO COPIADO"), F(L"Código: {}", {gPrivatePwd}), false); }
static void buildSessionItems() {
    // o painel (telas.inc) mostra o codigo e os textos; aqui ficam os comandos e as pessoas
    gItems.push_back(Item{nullptr, T(L"Sessão privada"), L"", K_PRIVATE, L"x64\\data\\startup.meta", {{T(L"Criar ou entrar"), "!privada"}, {T(L"Voltar à pública"), "!publica"}}, false, nullptr});
    pushRoom();
    if (gPrivate) gItems.push_back(Item{nullptr, T(L"Convidar amigos"), L"", K_SESSION, nullptr, {{T(L"Copiar convite"), "#convite"}, {T(L"Arquivo para quem não tem o app"), "#arquivo-amigo"}}, false, nullptr});
    for (size_t k = 0; k < gGuests.size() && k < 60; ++k) gItems.push_back(Item{nullptr, WP(gGuests[k]), L"", K_GUEST, nullptr, {{T(L"Tirar"), AP("#rmconv:" + std::to_string(k))}}, false, nullptr});
    if (gPrivate || !gGuests.empty()) gItems.push_back(Item{nullptr, T(L"Anotar convidado"), L"", K_SESSION, nullptr, {{T(L"Anotar"), "#addconv"}}, false, nullptr});
}

static bool tabOp(const char* op) {
    if (friendOp(op)) return true; if (!strcmp(op, "#sala:codigo")) { roomUpdateCode(); return true; }
    if (!strncmp(op, "#url:", 5)) { ShellExecuteW(gWnd, L"open", W8(op + 5).c_str(), nullptr, nullptr, SW_SHOWNORMAL); return true; }
    if (!strcmp(op, "#convite")) {
        if (!gPrivate) return true;
        bool ok = copyText(inviteText()); toast(ok ? T(L"CONVITE COPIADO") : T(L"ALGO DEU ERRADO"), ok ? T(L"Cole no WhatsApp ou no Discord") : T(L"Não consegui usar a área de transferência"), !ok); return true; }
    if (!strcmp(op, "#arquivo-amigo")) {
        if (!gPrivate) return true;
        saveFriendFile(); return true; }
    if (!strcmp(op, "#animacoes")) { setMotion(!gMotion); return true; }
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

// ------------------------------------------------------------ troca de tela
static int firstRow() { for (int i = 0; i < NITEMS; ++i) if (ITEMS[i].kind == K_FIND) return i;   // em AMIGOS, o que a pessoa digita ja vai para a busca
    for (int i = 0; i < NITEMS; ++i) if (!hiddenRow(i) && placeOf(i) == PL_ROW) return i; return 0; }
static void clampSel() { if (gTab == TAB_INICIO) gSel = gMode; }
static void switchTab(int t) {
    if (t < 0 || t >= TAB_N || t == gTab) return;
    if (t == TAB_SESSAO) setMode(MODE_ONLINE);
    gTabSel[gTab] = gSel >= 0 && gSel < NITEMS ? ITEMS[gSel].name : L""; gTab = (Tab)t; gHoverRow = -1; gItems.clear(); buildItems(); refreshStatus();
    gSel = gTab == TAB_INICIO ? gMode : firstRow(); for (int i = 0; i < NITEMS && gTab != TAB_INICIO; ++i) if (placeOf(i) == PL_ROW && gTabSel[gTab] == ITEMS[i].name) { gSel = i; break; }
    gScrollTarget = 0; ensureVisible(gSel); aScroll.go(gScrollTarget, gScrollTarget, 0.001); kick(); friendsTabOpened();
}
static void nextTab(int d) { int n = gTab == TAB_SESSAO ? TAB_INICIO : gTab; switchTab((n + d + TAB_SESSAO) % TAB_SESSAO); }
