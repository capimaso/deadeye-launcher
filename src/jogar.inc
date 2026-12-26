// Botao JOGAR, embaixo das abas: abre o jogo pela loja certa (mm::launchOf) e mostra quando ele esta aberto.
// So olha a lista de processos do Windows, como o Gerenciador de Tarefas: nao toca no processo do jogo.
#define TIMER_GAME 5   // o jogo abriu ou fechou? a cada 5 s, so com a janela na tela
static int gTabHover = -1;   // o que esta sob o mouse na barra: aba, PROF_HOVER ou PLAY_HOVER
static const int PLAY_HOVER = 51;
static bool gGameOpen = false, gTestGame = false; static double gPlayAt = -100;
static int gTestOpened = 0; static std::wstring gTestTarget;   // no modo de teste nada abre: so anota

static void gameLook() { bool on = gShotMode ? gTestGame : gameRunning(); if (on == gGameOpen) return; gGameOpen = on; gPlayAt = -100; if (gWnd) InvalidateRect(gWnd, nullptr, FALSE); }
static const wchar_t* playText() { return gGameOpen ? T(L"JOGO ABERTO") : T(L"JOGAR"); }
static DWORD openTarget(const std::wstring& t) {   // 0 = abriu
    if (gShotMode) { ++gTestOpened; gTestTarget = t; return 0; }
    std::wstring dir = gGame, arg = L"\"" + t + L"\""; bool adm = isElevated();   // app como administrador: o Explorer abre o jogo sem repassar essa permissao
    SHELLEXECUTEINFOW s{sizeof s}; s.fMask = SEE_MASK_FLAG_NO_UI; s.hwnd = gWnd; s.nShow = SW_SHOWNORMAL; s.lpDirectory = dir.c_str();
    s.lpFile = adm ? L"explorer.exe" : t.c_str(); if (adm) s.lpParameters = arg.c_str();
    return ShellExecuteExW(&s) ? 0 : GetLastError();
}
static void playGame() {
    gameLook(); if (gGameOpen || gRunning || now() - gPlayAt < 10) return;   // o launcher demora: clicar de novo nao abre duas vezes
    if (!gHaveGame) { ensureGameWritable(); return; }   // pede a pasta do jogo
    std::wstring exe = (fs::path(gGame) / L"RDR2.exe").wstring(), url = W8(mm::launchOf(gGame, windowsSources()).url);
    DWORD e = openTarget(url.empty() ? exe : url); if (e && e != ERROR_CANCELLED && !url.empty()) e = openTarget(exe);   // loja sem resposta: tenta o proprio jogo
    if (e == ERROR_CANCELLED) return;
    if (e) { toast(T(L"ALGO DEU ERRADO"), T(L"Não consegui abrir o jogo"), true); return; }
    gPlayAt = now(); toast(T(L"ABRINDO O JOGO"), T(L"O launcher da Rockstar abre primeiro"), false);
}
static RECT playRect() { return {P(40), P(584), P(196), P(626)}; }
static void drawPlay(HDC dc, int ox) {
    RECT r = playRect(); OffsetRect(&r, ox, 0); int w = r.right - r.left, h = r.bottom - r.top; bool hot = !gGameOpen && !gRunning && gTabHover == PLAY_HOVER && !gModal;
    if (hot) blendBmp(dc, r.left - P(4), r.top - P(2), w + P(8), h + P(4), gBrushRed, gBrushW, gBrushH, 235);
    else if (!gGameOpen) { HPEN pen = CreatePen(PS_SOLID, std::max(1, P(1)), gRunning ? C_FAINT : C_DIM); HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH)); Rectangle(dc, r.left, r.top, r.right, r.bottom); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(pen); }
    const std::wstring t = playText(); HFONT f = gGameOpen ? fBtn : fTab; int sp = P(2), tw = 0, room = w - P(16);
    for (int k = 0; k < 3; ++k) { if (k == 1) sp = P(1); if (k == 2) f = fSection; tw = textW(dc, f, t, sp) - sp; if (tw <= room) break; }
    textCapsV(dc, f, r.left + (w - tw) / 2, r.top, h, t, gGameOpen ? C_GOLD : hot ? RGB(255, 252, 246) : gRunning ? C_FAINT : C_WHITE, sp); checkFit(L"botao " + t, tw, room);
}
