// Botao JOGAR, embaixo das abas: abre o jogo pela loja certa (mm::launchOf) e mostra quando ele esta aberto.
// So olha a lista de processos do Windows, como o Gerenciador de Tarefas: nao toca no processo do jogo.
#include <shlobj.h>
#include <shldisp.h>
#include <exdisp.h>
#include <servprov.h>
#define TIMER_GAME 5   // o jogo abriu ou fechou? a cada 5 s, so com a janela na tela
static int gTabHover = -1;   // o que esta sob o mouse na barra: aba, PROF_HOVER ou PLAY_HOVER
static const int PLAY_HOVER = 51;
static bool gGameOpen = false, gTestGame = false, gTestAdm = false, gTestPlay = false, gTestProt = false; static std::wstring gTestRock, gTestRgl; static double gPlayAt = -100;
static int gTestOpened = 0; static std::wstring gTestTarget;   // no modo de teste nada abre: so anota

static void gameLook() { bool on = gShotMode ? gTestGame : gameRunning(); if (on == gGameOpen) return; gGameOpen = on; gPlayAt = -100; if (gWnd) InvalidateRect(gWnd, nullptr, FALSE); }
static const wchar_t* playText() { return gGameOpen ? T(L"JOGO ABERTO") : T(L"JOGAR"); }
static bool openByDesktop(const std::wstring& file, const std::wstring& args, const std::wstring& dir, bool admin) {   // a area de trabalho do Windows abre, como num clique no atalho: o programa nao herda a permissao do app; admin = com a pergunta do Windows
    IShellWindows* ws = nullptr; IDispatch *d = nullptr, *bg = nullptr, *app = nullptr; IServiceProvider* sp = nullptr; IShellBrowser* br = nullptr; IShellView* v = nullptr; IShellFolderViewDual* fv = nullptr; IShellDispatch2* sh = nullptr;
    VARIANT loc, none; VariantInit(&loc); VariantInit(&none); loc.vt = VT_I4; loc.lVal = CSIDL_DESKTOP; long h = 0; bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&ws))) && ws->FindWindowSW(&loc, &none, SWC_DESKTOP, &h, SWFO_NEEDDISPATCH, &d) == S_OK && d
        && SUCCEEDED(d->QueryInterface(IID_PPV_ARGS(&sp))) && SUCCEEDED(sp->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&br))) && SUCCEEDED(br->QueryActiveShellView(&v))
        && SUCCEEDED(v->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(&bg))) && SUCCEEDED(bg->QueryInterface(IID_PPV_ARGS(&fv))) && SUCCEEDED(fv->get_Application(&app)) && SUCCEEDED(app->QueryInterface(IID_PPV_ARGS(&sh)))) {
        VARIANT a, w, show, verb; VariantInit(&a); VariantInit(&w); VariantInit(&show); VariantInit(&verb); a.vt = w.vt = VT_BSTR; if (admin) { verb.vt = VT_BSTR; verb.bstrVal = SysAllocString(L"runas"); } a.bstrVal = SysAllocString(args.c_str()); w.bstrVal = SysAllocString(dir.c_str()); show.vt = VT_I4; show.lVal = SW_SHOWNORMAL; BSTR f = SysAllocString(file.c_str());
        DWORD pid = 0; GetWindowThreadProcessId(GetShellWindow(), &pid); if (pid) AllowSetForegroundWindow(pid);
        ok = SUCCEEDED(sh->ShellExecute(f, a, w, verb, show)); SysFreeString(f); VariantClear(&a); VariantClear(&verb); VariantClear(&w);
    }
    for (IUnknown* u : {(IUnknown*)sh, (IUnknown*)app, (IUnknown*)fv, (IUnknown*)bg, (IUnknown*)v, (IUnknown*)br, (IUnknown*)sp, (IUnknown*)d, (IUnknown*)ws}) if (u) u->Release();
    return ok;
}
enum OpenHow { O_DIRECT, O_DESKTOP, O_ADMIN };
static DWORD openTarget(const std::wstring& file, const std::wstring& args, const std::wstring& dir, OpenHow how) {   // 0 = abriu
    bool adm = gTestPlay ? gTestAdm : isElevated(); if (adm && how == O_DIRECT) how = O_DESKTOP;
    if (gShotMode) { ++gTestOpened; gTestTarget = (how == O_ADMIN ? L"administrador: " : how == O_DESKTOP ? L"pelo Windows: " : L"") + file + (args.empty() ? L"" : L" " + args); return 0; }
    if (how != O_DIRECT) { if (openByDesktop(file, args, dir, how == O_ADMIN)) return 0; if (adm && how == O_DESKTOP) return ERROR_ACCESS_DENIED; }   // o app como administrador nunca passa essa permissao sem perguntar
    SHELLEXECUTEINFOW s{sizeof s}; s.fMask = SEE_MASK_FLAG_NO_UI; s.hwnd = gWnd; s.nShow = SW_SHOWNORMAL; s.lpDirectory = dir.c_str(); if (how == O_ADMIN) s.lpVerb = L"runas";
    s.lpFile = file.c_str(); if (!args.empty()) s.lpParameters = args.c_str();
    return ShellExecuteExW(&s) ? 0 : GetLastError();
}
static bool launcherWithoutAdmin(const std::wstring& exe) {   // este launcher ja esta aberto, sem ser administrador?
    if (gTestPlay) return gTestRgl == L"normal";
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{sizeof pe}; bool found = false; const std::wstring name = fs::path(exe).filename().wstring();
    for (BOOL ok = Process32FirstW(s, &pe); ok && !found; ok = Process32NextW(s, &pe)) {
        if (_wcsicmp(pe.szExeFile, name.c_str())) continue;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID), t = nullptr; if (!p) continue;
        wchar_t path[1024]; DWORD n = 1024, got = 0; TOKEN_ELEVATION e{};
        if (QueryFullProcessImageNameW(p, 0, path, &n) && !_wcsicmp(path, exe.c_str()) && OpenProcessToken(p, TOKEN_QUERY, &t)) { found = GetTokenInformation(t, TokenElevation, &e, sizeof e, &got) && !e.TokenIsElevated; CloseHandle(t); }   // sem acesso ao token = administrador
        CloseHandle(p);
    }
    CloseHandle(s); return found;
}
static bool modsNeedAdmin() {   // os mods gravam arquivos na pasta do jogo: em pasta protegida, o jogo cai ao abrir sem administrador
    return !mm::onlineBlockers(fs::path(gGame)).empty() && (gTestPlay ? gTestProt : isElevated() || !canWriteGame());
}
static void playGame() {
    gameLook(); if (gGameOpen || gRunning || now() - gPlayAt < 10) return;   // o launcher demora: clicar de novo nao abre duas vezes
    if (!gHaveGame) { ensureGameWritable(); return; }   // pede a pasta do jogo
    mm::Sources src = windowsSources(); if (gTestPlay && !(gShotMode && gTestRock == L"real")) src.rockstar = gTestRock;   // teste nunca chama o launcher de verdade; "real" le o registro, mas so anota
    const mm::Launch l = mm::launchOf(gGame, src); const std::wstring exe = (fs::path(gGame) / L"RDR2.exe").wstring(); const bool rgl = !l.launcher.empty(), direct = l.url.empty() && !rgl;
    const bool admin = rgl && modsNeedAdmin();
    if (admin && launcherWithoutAdmin(l.launcher.wstring())) { info(T(L"FECHE O LAUNCHER DA ROCKSTAR"), T(L"Com mods, o jogo só abre se o launcher da Rockstar for administrador, e ele já está aberto sem essa permissão.\n\nFeche o launcher, também no ícone perto do relógio, e clique em JOGAR de novo.")); return; }
    DWORD e = rgl ? openTarget(l.launcher.wstring(), W8(l.args), l.launcher.parent_path().wstring(), admin ? O_ADMIN : O_DESKTOP) : openTarget(direct ? exe : W8(l.url), L"", gGame, O_DIRECT);
    if (e && e != ERROR_CANCELLED && !direct && !rgl) e = openTarget(exe, L"", gGame, O_DIRECT);   // loja sem resposta: tenta o proprio jogo
    if (e == ERROR_CANCELLED) return;
    if (e) { toast(T(L"ALGO DEU ERRADO"), T(L"Não consegui abrir o jogo"), true); return; }
    gPlayAt = now(); toast(T(L"ABRINDO O JOGO"), admin ? T(L"Com mods, o Windows pede permissão de administrador") : T(L"O launcher da Rockstar abre primeiro"), false);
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
