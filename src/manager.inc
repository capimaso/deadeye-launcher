// ============================================================ gerenciador: pasta do jogo, Pasta de mods, mods baixados, guardar/restaurar
// Incluido no main.cpp depois das utilidades e do estado. O trabalho de arquivo fica no nucleo (core/mmcore).
#include <shlobj.h>
#include <shobjidl.h>
#include <deque>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include "../core/mmcore.hpp"
namespace fs = std::filesystem;
enum Tab { TAB_INICIO, TAB_MODS, TAB_AMIGOS, TAB_AJUSTES, TAB_SESSAO, TAB_N };   // SESSAO = o painel da sessao privada, em cima do Inicio
static Tab gTab = TAB_INICIO;
enum { MODE_HISTORIA, MODE_ONLINE }; static int gMode = MODE_HISTORIA;   // o que o JOGAR abre
static bool gHasLauncher = false;          // INSTALAR.bat + arquivos ao lado do programa (catalogo do launcher)
static mm::PirateInfo gPirate;
static void buildSessionItems(); static void buildSettingsItems(); static void buildFriendItems(); static void newRoomInvite(); static void acceptInvite(); static void kickNow(); static void roomTouched(); static void unfriendNow(); static void updateSessionBlock(); static bool tabOp(const char* op); static void genPassword(); static void loadGuests(); static void saveGuests();
static std::vector<std::wstring> gGuests; static void buildHomeItems(); static void clampSel();

static mm::Layout gL; static mm::State gS; static mm::Curated gCur;
static bool gHaveGame = false;            // pasta do jogo confirmada e valida
static int gAway = 0;                     // mods guardados pelo JOGAR do Online: 0 nao, 1 o jogo ainda nao abriu, 2 abriu (devolver quando fechar)
static void clearAway(); static void loadAway();
static std::wstring gMissingGame, gMissingWhy;   // configurada mas inacessivel (disco desconectado?)
static bool gAskFolder = false;           // primeira vez: procurar e perguntar
// uma janela so. O nome antigo tambem e reservado: o "Mods do RDR2" antigo nao abre junto e nao mexe no mesmo jogo ao mesmo tempo
static const wchar_t WND_CLASS[] = L"DeadEyeLauncher";
static HANDLE gMutex = nullptr, gMutexOld = nullptr;
static int takeInstance() {   // 0 = livre; 1 = este app ja esta aberto; 2 = o app antigo esta aberto
    gMutex = CreateMutexW(nullptr, TRUE, L"Local\\DeadEyeLauncher_Janela"); if (GetLastError() == ERROR_ALREADY_EXISTS) return 1;
    gMutexOld = CreateMutexW(nullptr, TRUE, L"Local\\ModsDoRDR2_Janela"); return GetLastError() == ERROR_ALREADY_EXISTS ? 2 : 0;
}
static void releaseInstance() { for (HANDLE* h : {&gMutex, &gMutexOld}) if (*h) { CloseHandle(*h); *h = nullptr; } }
static bool gShotMode = false;
static bool gSearching = false;   // procurando a pasta do jogo
static void keepScroll();

static std::wstring W8(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); if (n) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n); return w; }
static std::string N8(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); if (n) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
static std::wstring C8(const std::string& s) { return TR(W8(s)); }   // mensagem do nucleo, no idioma escolhido
static std::wstring upper(std::wstring s) { if (!s.empty()) CharUpperBuffW(&s[0], (DWORD)s.size()); return s; }

// textos dos itens dinamicos (os ponteiros do Item apontam para ca; refeitos junto com a lista)
static std::deque<std::wstring> gWPool; static std::deque<std::string> gAPool;
static const wchar_t* WP(std::wstring s) { gWPool.push_back(std::move(s)); return gWPool.back().c_str(); }
static const char* AP(std::string s) { gAPool.push_back(std::move(s)); return gAPool.back().c_str(); }

// ------------------------------------------------------------ mods baixados (entradas da lista)
struct Analyzed { std::string key, sig; mm::Package pkg; };
struct Dyn { mm::Package pkg; bool hasPkg = false; std::string modId; int variant = -1; mm::Eval ev; std::vector<std::string> dups; std::wstring title; };
static std::vector<Analyzed> gPkgs;
static std::vector<Dyn> gDyn;
static std::map<std::string, int> gVariant;   // impressao digital -> variante escolhida
static CRITICAL_SECTION gPkgCs; static std::vector<Analyzed> gPkgsShared; static HANDLE gScanEvt = nullptr;
static std::set<std::string> gJustAdded;      // nomes que acabaram de entrar por "Adicionar mods": o primeiro que aparecer na lista fica selecionado

static const mm::ModRec* modOf(const Dyn& d) { for (auto& m : gS.mods) if (m.id == d.modId) return &m; return nullptr; }
static void buildDyn() {
    gDyn.clear(); std::map<std::string, size_t> byFp;
    for (auto& a : gPkgs) {
        auto it = byFp.find(a.pkg.fingerprint);
        if (it != byFp.end()) { gDyn[it->second].dups.push_back(a.pkg.srcName); continue; }
        Dyn d; d.pkg = a.pkg; d.hasPkg = true;
        auto vc = gVariant.find(a.pkg.fingerprint); d.variant = a.pkg.variants.size() == 1 ? 0 : vc != gVariant.end() ? vc->second : -1;
        if (gHaveGame) d.ev = mm::evaluate(d.pkg, d.variant, gL, gS, gCur); else { d.ev.st = mm::St::Review; d.ev.reason = "Escolha a pasta do jogo primeiro (AJUSTES > Alterar pasta do jogo)."; }
        if (d.ev.installed && d.ev.installed->fingerprint == a.pkg.fingerprint) d.modId = d.ev.installed->id;
        byFp[a.pkg.fingerprint] = gDyn.size(); gDyn.push_back(d);
    }
    for (auto& m : gS.mods) {
        bool shown = false; for (auto& d : gDyn) if (d.modId == m.id) shown = true;
        if (!shown) { Dyn d; d.modId = m.id; d.pkg.name = m.name; d.pkg.version = m.version; d.pkg.kind = m.kind; d.pkg.srcName = m.srcName; d.ev.st = m.on ? mm::St::Installed : mm::St::Off; gDyn.push_back(d); }
    }
    std::stable_sort(gDyn.begin(), gDyn.end(), [](const Dyn& a, const Dyn& b) {
        int ia = a.modId.empty() ? 1 : 0, ib = b.modId.empty() ? 1 : 0; if (ia != ib) return ia < ib;
        return mm::lower(a.pkg.name) < mm::lower(b.pkg.name); });
    std::map<std::wstring, int> seen;
    for (auto& d : gDyn) { std::wstring t = W8(d.pkg.name) + (d.pkg.version.empty() ? L"" : L" " + W8(d.pkg.version)); int n = ++seen[t]; d.title = n > 1 ? t + L" (" + std::to_wstring(n) + L")" : t; }
    if (gDyn.size() > 150) gDyn.resize(150);
}
static std::wstring dynDesc(const Dyn& d) {
    std::wstring o; const mm::ModRec* m = modOf(d);
    auto add = [&](const std::wstring& t) { if (!o.empty()) o += L"\n\n"; o += t; };   // versao, arquivo e quantidade aparecem na tabela do painel
    if (!d.ev.reason.empty()) add(C8(d.ev.reason)); if (m && !m->on && d.ev.reason.empty()) add(T(L"Desligado: os arquivos ficam guardados fora do jogo, com as configurações."));
    if (d.ev.st == mm::St::Ready && !m) add(T(L"Pronto para instalar."));
    if (!d.hasPkg) add(T(L"O arquivo original não está mais na Pasta de mods."));
    if (!d.dups.empty()) { std::wstring l; for (size_t k = 0; k < d.dups.size() && k < 3; ++k) l += (k ? L", " : L"") + W8(d.dups[k]); add(F(L"Cópia igual: {}", {l})); }
    if (m && !m->variant.empty() && m->variant != "tudo") add(F(L"Variante escolhida: {}", {W8(m->variant)}));
    else if (d.pkg.variants.size() > 1) {
        if (d.variant >= 0) add(F(L"Variante escolhida: {}", {W8(d.pkg.variants[d.variant].label)}));
        else { std::wstring l; for (size_t k = 0; k < d.pkg.variants.size(); ++k) l += (k ? L", " : L"") + W8(d.pkg.variants[k].label); add(F(L"Variantes: {}", {l})); }
    }
    if (d.hasPkg && !d.pkg.ignored.empty() && !m) { std::wstring l; for (size_t k = 0; k < d.pkg.ignored.size() && k < 3; ++k) l += (k ? L"; " : L"") + C8(d.pkg.ignored[k]); if (d.pkg.ignored.size() > 3) l += L"…"; add(F(L"Fica fora da instalação: {}", {l})); }
    if (gS.mode == "guardado" && m) add(T(L"Os mods estão guardados para o Online. Instalar, ligar e desligar voltam depois de \"Restaurar mods\"."));
    return o;
}

// ------------------------------------------------------------ monta a lista inteira (catalogo + baixados)
static Item dynItem(size_t n, bool first) {
    Dyn& d = gDyn[n]; Item x{}; x.section = first ? T(L"MODS BAIXADOS") : nullptr;
    x.name = WP(d.title); x.desc = WP(dynDesc(d)); x.kind = K_DYN; x.dyn = (int)n;
    int k = 0; std::string N = std::to_string(n); const mm::ModRec* m = modOf(d);
    if (m) {
        if (m->on) x.acts[k++] = {T(L"Desligar"), AP("#off:" + N)}; else x.acts[k++] = {T(L"Ligar"), AP("#on:" + N)};
        x.acts[k++] = {T(L"Desinstalar"), AP("#u:" + N)};
    } else if (d.hasPkg && d.pkg.error.empty()) {
        if (d.pkg.variants.size() > 1) x.acts[k++] = {d.variant < 0 ? T(L"Escolher variante") : T(L"Trocar variante"), AP("#v:" + N)};
        if (d.ev.st == mm::St::Ready) x.acts[k++] = {T(L"Instalar"), AP("#i:" + N)};
        if (d.ev.st == mm::St::Update) x.acts[k++] = {T(L"Atualizar"), AP("#i:" + N)};
        if (d.variant >= 0 && k < 3) x.acts[k++] = {T(L"Ver plano"), AP("#p:" + N)};
    } else x.acts[k++] = {T(L"Abrir a Pasta de mods"), "#inbox"};
    return x;
}
static void buildModsItems() {
    bool saved = gS.mode == "guardado";
    std::vector<Item> out;
    if (saved) out.push_back(Item{nullptr, T(L"Restaurar mods"), WP(F(L"Põe de volta exatamente o que estava instalado antes de \"Salvar dados e desinstalar\": as mesmas versões, as configurações e quais mods estavam desligados. Funciona sem internet e sem os arquivos originais.\n\nGuardados em {}. Feche o jogo antes.", {W8(gS.savedAt)})), K_RESTORE, nullptr, {{T(L"Restaurar"), "#restaurar"}}, false, nullptr});
    const wchar_t* cur = nullptr; const wchar_t* shown = nullptr;
    auto put = [&](Item it, const wchar_t* sec) { bool low = it.kind == K_REMOVEALL || it.kind == K_GLOBAL || it.kind == K_NONE || !strcmp(it.acts[0].op, "#adicionar");   // fora da lista que rola: nao abre grupo
        it.section = !low && sec && (!shown || wcscmp(sec, shown)) ? sec : nullptr; if (it.section) shown = it.section; out.push_back(it); };
    for (auto& c : CURATED) {
        if (c.section) cur = c.section;
        if (c.kind == K_FOLDER) continue;    // ficam nos AJUSTES
        if (saved && (c.kind == K_GLOBAL || c.kind == K_NONE)) continue;   // so depois de restaurar
        if (!gHasLauncher) {   // sem o INSTALAR.bat: so o que funciona sem o catalogo
            if (c.kind != K_REMOVEALL) continue;
        }
        Item x = c; x.name = T(c.name); x.desc = T(c.desc); x.tag = T(c.tag); for (auto& a : x.acts) a.label = T(a.label);
        put(x, T(cur));
    }
    put(Item{nullptr, T(L"Adicionar mods"), T(L"Escolha o arquivo do mod que você baixou: .zip, .7z ou .rar. Se o mod já estiver extraído, escolha o .asi ou o install.xml dele.\n\nO app faz uma cópia e mostra o mod na lista. Nada muda no jogo até você clicar em Instalar."), K_FOLDER, nullptr, {{T(L"Adicionar mods"), "#adicionar"}}, false, nullptr}, T(L"MODS BAIXADOS"));
    for (size_t n = 0; n < gDyn.size(); ++n) put(dynItem(n, false), T(L"MODS BAIXADOS"));
    for (auto& it : out) gItems.push_back(it);
}
static void buildItems() {
    std::wstring keep = gSel >= 0 && gSel < (int)gItems.size() ? std::wstring(gItems[gSel].name) : L"";
    gItems.clear(); gWPool.clear(); gAPool.clear();
    if (gTab == TAB_INICIO) buildHomeItems(); else if (gTab == TAB_SESSAO) buildSessionItems(); else if (gTab == TAB_AJUSTES) buildSettingsItems(); else if (gTab == TAB_AMIGOS) buildFriendItems(); else buildModsItems();
    if (!keep.empty()) { int best = -1; for (int i = 0; i < (int)gItems.size(); ++i) if (keep == gItems[i].name && (best < 0 || abs(i - gSel) < abs(best - gSel))) best = i; if (best >= 0) gSel = best; }   // nome repetido (amigo que tambem esta na busca): fica no mais perto
    if (gSel >= (int)gItems.size()) gSel = (int)gItems.size() - 1;
    if (gSel < 0) gSel = 0;
    clampSel();
}

// ------------------------------------------------------------ janelas de confirmacao (modal generico)
enum { B_INBOX = 99, B_ADDGUEST, B_GENPWD, B_UNFRIEND, B_ROOM_NEW, B_ROOM_JOIN, B_ROOM_KICK, B_OK = 1, B_CANCEL, B_CONTINUE, B_SAVE_REMOVE, B_SAVE_REST, B_FOREVER, B_FOREVER_GO, B_USE_FOLDER, B_OTHER_FOLDER, B_RETRY, B_ADMIN, B_RESTORE_ANYWAY, B_UNINST_KEEP, B_UNINST_DEL, B_VARIANT, B_CREATE_PWD, B_REMOVE_PRIVATE };
static std::vector<mm::Found> gFound;
static void openModal(ModalKind k, const std::wstring& title, const std::wstring& text, std::vector<MB> btns, std::vector<std::wstring> list = {}, int sel = 0) {
    gModal = k; gMTitle = title; gModalText = text; gMB = std::move(btns); gMList = std::move(list); gMSel = sel; gMScroll = 0; gModalHover = -1;
    for (auto& r : gMBR) r = RECT{};
    aModal.go(aModal.val(), 1, .22); kick();
}
static void showFail(); static void backNotice(bool ok);
static void info(const std::wstring& title, const std::wstring& text) { openModal(M_INFO, title, text, {{T(L"ENTENDI"), L"ENTER", B_OK}}); }

// ------------------------------------------------------------ permissao de escrita na pasta do jogo
static bool isElevated() { HANDLE t; TOKEN_ELEVATION e{}; DWORD n = 0; bool r = false; if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) { if (GetTokenInformation(t, TokenElevation, &e, sizeof e, &n)) r = e.TokenIsElevated != 0; CloseHandle(t); } return r; }
static bool canWriteGame() {
    if (!gHaveGame) return false; if (isElevated()) return true;
    std::wstring p = gGame + L"\\.mm-teste-escrita-" + std::to_wstring(GetCurrentProcessId());
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false; CloseHandle(h); return true;
}
// true = pode seguir; false = abriu um aviso (escolher pasta ou reabrir como administrador)
static bool ensureGameWritable() {
    if (!gHaveGame) { openModal(M_INFO, T(L"PASTA DO JOGO"), gMissingGame.empty() ? std::wstring(T(L"Escolha a pasta do jogo primeiro.")) : F(L"Não encontrei o jogo em:\n{}", {gMissingGame + L"\n" + TR(gMissingWhy)}), {{T(L"TENTAR DE NOVO"), L"ENTER", B_RETRY}, {T(L"ALTERAR"), L"A", B_OTHER_FOLDER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); return false; }
    if (gShotMode || canWriteGame()) return true;
    openModal(M_ADMIN, T(L"PERMISSÃO DO WINDOWS"), T(L"A pasta do jogo fica em um lugar protegido do Windows. Para instalar, ligar, desligar ou remover mods, abra esta janela como administrador.\n\nA Pasta de mods e a lista funcionam sem isso."), {{T(L"REABRIR COMO ADMINISTRADOR"), L"ENTER", B_ADMIN}, {T(L"CANCELAR"), L"ESC", B_CANCEL}});
    return false;
}
static void relaunchAdmin() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    releaseInstance();
    SHELLEXECUTEINFOW sei{sizeof sei}; sei.lpVerb = L"runas"; sei.lpFile = exe; sei.lpParameters = L"--admin"; sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&sei)) { DestroyWindow(gWnd); return; }
    takeInstance();
    toast(T(L"SEM PERMISSÃO"), T(L"O Windows não deu permissão de administrador"), true);
}

// ------------------------------------------------------------ ferramentas externas de arquivo (7-Zip / tar.exe), so para listar e extrair
static std::wstring quoteArg(const std::wstring& a) {
    if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
    std::wstring o = L"\""; int bs = 0;
    for (wchar_t c : a) { if (c == L'\\') { ++bs; continue; } if (c == L'"') { o.append(bs * 2 + 1, L'\\'); o += c; bs = 0; continue; } o.append(bs, L'\\'); bs = 0; o += c; }
    o.append(bs * 2, L'\\'); return o + L"\"";
}
static int runCapture(const std::vector<std::string>& argv, std::string& out) {
    std::wstring cl; for (auto& a : argv) { if (!cl.empty()) cl += L' '; cl += quoteArg(W8(a)); }
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE}; HANDLE rd, wr; if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{sizeof si}; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; si.hStdOutput = wr; si.hStdError = wr; si.hStdInput = nullptr;
    PROCESS_INFORMATION pi{}; std::vector<wchar_t> buf(cl.begin(), cl.end()); buf.push_back(0);
    if (!CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) { CloseHandle(rd); CloseHandle(wr); return -1; }
    CloseHandle(wr); CloseHandle(pi.hThread); out.clear(); char b[4096]; DWORD n;
    while (ReadFile(rd, b, sizeof b, &n, nullptr) && n) { out.append(b, n); if (out.size() > (64u << 20)) break; }
    WaitForSingleObject(pi.hProcess, 600000); DWORD rc = 1; GetExitCodeProcess(pi.hProcess, &rc); CloseHandle(pi.hProcess); CloseHandle(rd);
    // tar.exe/7z escrevem nomes na pagina de codigo do console: converte para UTF-8
    if (!out.empty() && !mm::lower(argv[0]).empty()) { int wn = MultiByteToWideChar(CP_OEMCP, MB_ERR_INVALID_CHARS, out.data(), (int)out.size(), nullptr, 0);
        bool utf = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, out.data(), (int)out.size(), nullptr, 0) > 0;
        if (!utf && wn > 0) { std::wstring w(wn, 0); MultiByteToWideChar(CP_OEMCP, 0, out.data(), (int)out.size(), &w[0], wn); out = N8(w); } }
    return (int)rc;
}
static void setupTools() {
    mm::H.run = runCapture; mm::H.archiveTools.clear();
    wchar_t buf[MAX_PATH];
    for (auto env : {L"ProgramFiles", L"ProgramW6432", L"ProgramFiles(x86)"}) if (GetEnvironmentVariableW(env, buf, MAX_PATH)) { std::wstring p = std::wstring(buf) + L"\\7-Zip\\7z.exe"; if (exists(p)) mm::H.archiveTools.push_back({N8(p)}); }
    if (GetEnvironmentVariableW(L"SystemRoot", buf, MAX_PATH)) { std::wstring p = std::wstring(buf) + L"\\System32\\tar.exe"; if (exists(p)) mm::H.archiveTools.push_back({N8(p)}); }
    mm::H.gameRunning = [] { return gameRunning(); };
}

// ------------------------------------------------------------ pasta do jogo: procurar, confirmar, lembrar
static std::wstring regStr(HKEY root, const wchar_t* key, const wchar_t* val) {
    for (REGSAM v : {KEY_WOW64_64KEY, KEY_WOW64_32KEY}) {   // a parte de 32 bits se escolhe ao abrir a chave: o RegGetValueW nao entende KEY_WOW64_*
        HKEY k; if (RegOpenKeyExW(root, key, 0, KEY_READ | v, &k) != ERROR_SUCCESS) continue;
        wchar_t b[1024]; DWORD sz = sizeof b; LSTATUS e = RegGetValueW(k, nullptr, val, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, b, &sz); RegCloseKey(k);
        if (e == ERROR_SUCCESS) return b; }
    return L"";
}
static mm::Sources windowsSources() {
    mm::Sources s;
    for (auto v : {regStr(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"), regStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath")}) if (!v.empty()) s.steamRoots.push_back(fs::path(v));
    s.rockstar = regStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Rockstar Games\\Launcher", L"InstallFolder");
    wchar_t pd[MAX_PATH]; if (GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH)) s.epicManifestDirs.push_back(fs::path(pd) / L"Epic" / L"EpicGamesLauncher" / L"Data" / L"Manifests");
    for (auto v : {regStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Rockstar Games\\Red Dead Redemption 2", L"InstallFolder"), regStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Rockstar Games\\Red Dead Redemption 2", L"InstallFolderSteam"), regStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Rockstar Games\\Red Dead Redemption 2", L"InstallFolderEpic")}) if (!v.empty()) s.registered.push_back(fs::path(v));
    // desinstaladores registrados (Rockstar Launcher)
    for (REGSAM v : {KEY_WOW64_64KEY, KEY_WOW64_32KEY}) { HKEY k; if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ | v, &k) != ERROR_SUCCESS) continue;
        wchar_t name[256]; for (DWORD i = 0; i < 4000; ++i) { DWORD nl = 256; if (RegEnumKeyExW(k, i, name, &nl, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            std::wstring sub = std::wstring(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\") + name;
            std::wstring dn = regStr(HKEY_LOCAL_MACHINE, sub.c_str(), L"DisplayName"); if (dn.find(L"Red Dead Redemption 2") == std::wstring::npos) continue;
            std::wstring loc = regStr(HKEY_LOCAL_MACHINE, sub.c_str(), L"InstallLocation"); if (!loc.empty()) s.registered.push_back(fs::path(loc)); }
        RegCloseKey(k); }
    // caminho antigo do INSTALAR.bat (instalacao que ja era usada)
    FILE* f = _wfopen(gBat.c_str(), L"rb"); if (f) { char line[1024]; while (fgets(line, sizeof line, f)) if (strstr(line, "set \"JOGO=") == line) { std::string v = line + 10; size_t q = v.find('"'); if (q != std::string::npos) v.resize(q); s.registered.push_back(fs::path(widen(v.c_str()))); break; } fclose(f); }
    DWORD drives = GetLogicalDrives();
    for (int d = 2; d < 26; ++d) if (drives & (1u << d)) {
        wchar_t root[4] = {wchar_t(L'A' + d), L':', L'\\', 0}; if (GetDriveTypeW(root) != DRIVE_FIXED) continue;
        for (auto rel : {L"Program Files\\Rockstar Games\\Red Dead Redemption 2", L"Program Files (x86)\\Steam\\steamapps\\common\\Red Dead Redemption 2", L"SteamLibrary\\steamapps\\common\\Red Dead Redemption 2", L"Steam\\steamapps\\common\\Red Dead Redemption 2",
                         L"Program Files\\Epic Games\\RedDeadRedemption2", L"Epic Games\\RedDeadRedemption2", L"Rockstar Games\\Red Dead Redemption 2", L"Games\\Red Dead Redemption 2", L"Jogos\\Red Dead Redemption 2"})
            s.common.push_back(fs::path(root) / rel);
    }
    return s;
}
#define WM_APP_FOUND (WM_APP + 6)
static DWORD WINAPI discoverThread(LPVOID) { auto* v = new std::vector<mm::Found>(mm::discover(windowsSources())); PostMessageW(gWnd, WM_APP_FOUND, 0, (LPARAM)v); return 0; }
static void refreshStatus();
static void syncLock() {   // o INSTALAR.bat olha este arquivo para nao instalar nada com os mods guardados
    fs::path lock = gL.app / "mods-guardados.txt"; std::error_code ec;
    if (gS.mode == "guardado") { std::ofstream f(lock, std::ios::binary); f << "Mods guardados para o Red Dead Online em " << gS.savedAt << "\r\n" << mm::u8(gL.game) << "\r\n"; }
    else fs::remove(lock, ec);
}
static std::wstring logLine(bool ok, const std::string& msg) { return ok ? L" OK    " + C8(msg) : F(L" ERRO  {}", {C8(msg)}); }
static void startInbox();
static std::string gRecovered; static bool gRecoveredOk = true;   // aviso de recuperacao, refeito quando o idioma e escolhido
static void bindGame(const fs::path& g) {
    gL.bind(g); gGame = mm::canonicalDir(g).wstring(); gHaveGame = true; gMissingGame.clear();
    SetEnvironmentVariableW(L"RDR2_JOGO", gGame.c_str());   // o INSTALAR.bat usa a pasta confirmada
    mm::State s; mm::Result rc = mm::recover(gL, s);   // operacao interrompida (queda de energia, travamento)
    mm::loadState(gL, gS); loadAway();
    gRecovered = rc.msg; gRecoveredOk = rc.ok;
    if (!rc.msg.empty()) { gLog.clear(); gLog.push_back(logLine(rc.ok, rc.msg)); gLastRc = rc.ok ? 0 : 1; }
    syncLock();
    gPirate = mm::detectPirate(gL.game);
    updateSessionBlock();
}
static void chooseFolderDialog() {   // seletor de pasta do Windows; so aceita pasta valida
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST); d->SetTitle(T(L"Escolha a pasta do Red Dead Redemption 2 (onde fica o RDR2.exe)"));
    if (SUCCEEDED(d->Show(gWnd))) { IShellItem* it = nullptr; if (SUCCEEDED(d->GetResult(&it))) { PWSTR p = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
        std::string why; fs::path fp(p); CoTaskMemFree(p);
        if (mm::isGameRoot(fp, &why)) { gFound = {{mm::canonicalDir(fp), "escolhida"}}; openModal(M_FOLDER, T(L"PASTA DO JOGO"), F(L"Usar esta pasta?\n{}", {mm::canonicalDir(fp).wstring()}), {{T(L"USAR ESTA PASTA"), L"ENTER", B_USE_FOLDER}, {T(L"OUTRA PASTA"), L"A", B_OTHER_FOLDER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); }
        else openModal(M_FOLDER, T(L"PASTA INVÁLIDA"), fp.wstring() + L"\n" + C8(why) + L".", {{T(L"ESCOLHER OUTRA"), L"ENTER", B_OTHER_FOLDER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}});
    } it->Release(); } }
    d->Release();
}
static void showFound(std::vector<mm::Found> v) {
    gFound = std::move(v);
    std::wstring cur = gHaveGame ? gGame : L"";
    if (gFound.empty()) { openModal(M_FOLDER, T(L"PASTA DO JOGO"), T(L"Não achei o Red Dead Redemption 2 no Steam, na Epic, no Rockstar Games Launcher nem nos lugares comuns."), {{T(L"ESCOLHER PASTA"), L"ENTER", B_OTHER_FOLDER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); return; }
    if (gFound.size() == 1) { openModal(M_FOLDER, T(L"PASTA DO JOGO"), F(L"Achei o jogo ({}):\n{}", {C8(gFound[0].source), gFound[0].path.wstring()}), {{T(L"USAR ESTA PASTA"), L"ENTER", B_USE_FOLDER}, {T(L"ALTERAR"), L"A", B_OTHER_FOLDER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); return; }
    std::vector<std::wstring> l; int sel = 0;
    for (size_t k = 0; k < gFound.size(); ++k) { l.push_back(gFound[k].path.wstring() + L"   (" + C8(gFound[k].source) + L")"); if (!cur.empty() && mm::relKey(N8(cur)) == mm::relKey(mm::u8(gFound[k].path))) sel = (int)k; }
    openModal(M_FOLDER, T(L"PASTA DO JOGO"), T(L"Achei mais de uma instalação. Qual é a que você joga?"), {{T(L"USAR ESTA PASTA"), L"ENTER", B_USE_FOLDER}, {T(L"OUTRA PASTA"), L"A", B_OTHER_FOLDER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}, l, sel);
}

// ------------------------------------------------------------ Pasta de mods: vigia + analise em segundo plano (0% de CPU parado)
#define WM_APP_INBOX (WM_APP + 4)
static DWORD WINAPI inboxThread(LPVOID) {
    mm::InboxScan sc; std::map<std::string, Analyzed> cache; HANDLE ch = INVALID_HANDLE_VALUE; std::string lastSig;
    for (;;) {
        std::error_code ec; fs::create_directories(gL.inbox, ec);   // recria se o jogador apagou
        if (ch == INVALID_HANDLE_VALUE) ch = FindFirstChangeNotificationW(gL.inbox.c_str(), TRUE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE);
        bool pending = false; auto ready = sc.scan(gL.inbox, pending);
        std::map<std::string, Analyzed> next; std::string allSig = pending ? "P" : "";
        for (auto& g : ready) {
            std::string key; for (auto& p : g) key += mm::u8(p) + "|";
            std::string sig = sc.last[key];
            auto it = cache.find(key);
            if (it != cache.end() && it->second.sig == sig) next[key] = it->second;
            else { Analyzed a; a.key = key; a.sig = sig; a.pkg = mm::analyze(g); next[key] = a; }
            allSig += key + sig + ";";
        }
        cache = next;
        if (allSig != lastSig) {
            lastSig = allSig;
            EnterCriticalSection(&gPkgCs); gPkgsShared.clear(); for (auto& kv : cache) gPkgsShared.push_back(kv.second); LeaveCriticalSection(&gPkgCs);
            PostMessageW(gWnd, WM_APP_INBOX, pending ? 1 : 0, 0);
        }
        HANDLE hs[2] = {gScanEvt, ch}; DWORD n = ch != INVALID_HANDLE_VALUE ? 2 : 1;
        DWORD w = WaitForMultipleObjects(n, hs, FALSE, pending ? 1200 : (ch == INVALID_HANDLE_VALUE ? 5000 : INFINITE));
        if (w == WAIT_OBJECT_0 + 1) { if (!FindNextChangeNotification(ch)) { FindCloseChangeNotification(ch); ch = INVALID_HANDLE_VALUE; } Sleep(250); }
    }
    return 0;
}
static void startInbox() {
    static bool started = false; if (started) return; started = true;
    InitializeCriticalSection(&gPkgCs); gScanEvt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE th = CreateThread(nullptr, 0, inboxThread, nullptr, 0, nullptr); if (th) CloseHandle(th);
}
static void scanInboxNow() {   // modo de teste: varre de uma vez, sem thread
    mm::InboxScan sc; bool pending = false; sc.scan(gL.inbox, pending, -1000000); auto ready = sc.scan(gL.inbox, pending, -1000000);
    gPkgs.clear(); for (auto& g : ready) { Analyzed a; a.pkg = mm::analyze(g); gPkgs.push_back(a); }
}

// ------------------------------------------------------------ operacoes do nucleo em segundo plano
#define WM_APP_CORE (WM_APP + 3)
#define WM_APP_PROG (WM_APP + 5)
static std::shared_ptr<std::set<std::string>> gAddedNames; static void showAdded();
struct CoreJob { std::function<mm::Result()> fn; mm::Result res; std::wstring label; bool quiet = false; };
static volatile LONG gProgN = 0; static volatile LONG64 gProgLast = 0;
static void rebuildAll() { updateSessionBlock(); buildDyn(); buildItems(); refreshStatus(); keepScroll(); }
static std::function<void(bool)> gAfterCore;   // o que fazer quando a operacao em andamento terminar
static void showFail() {   // na tela MODS a linha em vermelho fica no painel; nas outras, uma janela explica
    if (gTab == TAB_MODS && !contaOpen()) { toast(T(L"ALGO DEU ERRADO"), T(L"Veja a linha em vermelho"), true); return; }
    std::wstring t; const std::wstring bad = F(L" ERRO  {}", {L""}); int n = 0; for (auto& l : gLog) { std::wstring s = l; if (s.find(bad) == 0) s.erase(0, bad.size()); while (!s.empty() && s[0] == L' ') s.erase(0, 1); if (s.empty()) continue; if (++n > 6) { t += L"\n…"; break; } t += (t.empty() ? L"" : L"\n") + s; }
    info(T(L"NÃO DEU CERTO"), t.empty() ? std::wstring(T(L"Tente de novo.")) : t);
}
static void coreDone(CoreJob* j) {
    gRunning = false; mm::loadState(gL, gS); syncLock(); if (gS.mode != "guardado") clearAway(); auto after = std::move(gAfterCore); gAfterCore = nullptr;
    gLastRc = j->res.ok ? 0 : 1; gLog.clear();
    if (j->res.msg == "#JOGO_MUDOU") { delete j; if (after) backNotice(false); gLog.clear(); gLastRc = -1;
        openModal(M_RESTORE_CHANGED, T(L"O JOGO MUDOU"), T(L"O jogo mudou desde que os mods foram guardados (provável atualização). O ScriptHook e os plugins .asi podem não funcionar na versão nova até saírem versões novas deles.\n\nRestaurar mesmo assim?"), {{T(L"CANCELAR"), L"ENTER", B_CANCEL}, {T(L"RESTAURAR MESMO ASSIM"), L"R", B_RESTORE_ANYWAY}});
        rebuildAll(); kick(); return; }
    gLog.push_back(logLine(j->res.ok, j->res.msg));
    for (auto& l : j->res.lines) gLog.push_back(L"       " + C8(l));
    if (gAddedNames) { gJustAdded = *gAddedNames; gAddedNames = nullptr; if (gShotMode) scanInboxNow(); else if (gScanEvt) SetEvent(gScanEvt); }
    rebuildAll(); showAdded();
    if (j->res.ok && j->quiet) {}   // ligar e desligar: a chave que desliza ja responde
    else if (j->res.ok) toast(j->res.msg == "Mods gerenciados removidos." ? T(L"MODS REMOVIDOS") : T(L"PRONTO"), j->res.msg == "Mods gerenciados removidos." ? T(L"Confira abaixo o que ficou na pasta do jogo") : j->label, false);
    else showFail();
    const bool ok = j->res.ok; delete j; if (after) after(ok); kick();
}
static DWORD WINAPI coreThread(LPVOID p) {
    CoreJob* j = (CoreJob*)p;
    try { j->res = j->fn(); }
    catch (std::exception& e) { j->res.ok = false; j->res.msg = std::string("Erro inesperado: ") + e.what(); }
    catch (...) { j->res.ok = false; j->res.msg = "Erro inesperado."; }
    PostMessageW(gWnd, WM_APP_CORE, 0, (LPARAM)j); return 0;
}
static void runCore(const std::wstring& label, std::function<mm::Result()> fn, std::function<void(bool)> after = nullptr, bool quiet = false) {
    if (gRunning) return; gAfterCore = std::move(after);
    gLog.clear(); gLog.push_back(L" " + label + L"..."); gRunning = true; gRunStart = now(); gRunLabel = label; gProgN = 0;
    CoreJob* j = new CoreJob{std::move(fn), {}, label, quiet};
    if (gShotMode) { coreThread(j); MSG m; while (PeekMessageW(&m, gWnd, WM_APP_CORE, WM_APP_CORE, PM_REMOVE)) DispatchMessageW(&m); return; }
    HANDLE th = CreateThread(nullptr, 0, coreThread, j, 0, nullptr); if (th) CloseHandle(th); kick();
}
static void setupProgress() {
    mm::H.step = [](const std::string&, const std::string&) {
        LONG n = InterlockedIncrement(&gProgN); LONG64 t = (LONG64)GetTickCount64();
        if (t - gProgLast > 300) { gProgLast = t; PostMessageW(gWnd, WM_APP_PROG, (WPARAM)n, 0); }
    };
}

// ------------------------------------------------------------ acoes da lista
static Dyn* dynAt(const char* op) { const char* c = strchr(op, ':'); if (!c) return nullptr; int n = atoi(c + 1); return n >= 0 && n < (int)gDyn.size() ? &gDyn[n] : nullptr; }
static std::wstring shortList(const std::vector<std::string>& v, size_t maxN) { std::wstring o; for (size_t k = 0; k < v.size() && k < maxN; ++k) o += (k ? L", " : L"") + W8(v[k]); if (v.size() > maxN) o += L" (+" + std::to_wstring(v.size() - maxN) + L")"; return o; }
static void askRemoveAll() {
    if (!ensureGameWritable()) return;
    if (gameRunning()) { info(T(L"O JOGO ESTÁ ABERTO"), T(L"Feche o Red Dead Redemption 2 antes.")); return; }
    mm::Inventory inv = mm::inventory(gL, gS, gCur);
    int files = 0; for (auto& it : inv.items) if (!it.dir) ++files;
    std::vector<std::string> block = mm::onlineBlockers(gL.game), outside, stay;   // outside = instalados fora do app; saem junto, para liberar a sessao
    std::set<std::string> mine; for (auto& it : inv.items) mine.insert(mm::relKey(it.rel));
    for (auto& b : block) if (!mine.count(mm::relKey(b)) && mm::relKey(b) != "lml") outside.push_back(b);
    for (auto& u : inv.unmanaged) { if (u.rfind("lml/", 0) == 0) outside.push_back(u); else if (std::find(block.begin(), block.end(), u) == block.end()) stay.push_back(u); }
    std::wstring t;
    if (gS.mode == "guardado" && !block.empty()) {
        t = F(L"Os mods estão guardados fora do jogo desde {}.", {W8(gS.savedAt)}) + L" " + F(L"Mas ainda há mods na pasta do jogo, e eles travam a sessão: {}.", {shortList(block, 5)});
        t += T(L"\n\nGUARDAR O QUE SOBROU: junta esses mods aos que já estão guardados. \"Restaurar mods\" devolve todos.");
        openModal(M_REMOVEALL, T(L"DESINSTALAR TODOS"), t, {{T(L"GUARDAR O QUE SOBROU"), L"S", B_SAVE_REST}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); return;
    }
    if (gS.mode == "guardado") {
        t = F(L"Os mods estão guardados fora do jogo desde {}.", {W8(gS.savedAt)});
        if (files) t += L" " + F(L"Ainda há {} arquivo(s) gerenciados na pasta do jogo.", {std::to_wstring(files)});
        t += T(L"\n\n\"Desinstalar para sempre\" apaga a cópia guardada, as configurações dos mods e o que restar na pasta.");
        openModal(M_REMOVEALL, T(L"DESINSTALAR TODOS"), t, {{T(L"DESINSTALAR PARA SEMPRE"), L"P", B_FOREVER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); return;
    }
    if (files == 0 && inv.offMods == 0 && gS.mods.empty() && block.empty()) { info(T(L"DESINSTALAR TODOS"), T(L"Não há mods gerenciados na pasta do jogo.") + (inv.unmanaged.empty() ? std::wstring() : F(L"\n\nNão são do gerenciador e ficam: {}", {shortList(inv.unmanaged, 6)}))); return; }
    t = F(L"{} arquivo(s) de {} mod(s) gerenciados saem da pasta do jogo ({} da lista, {} baixados).", {std::to_wstring(files), std::to_wstring(inv.owners.size()), std::to_wstring(inv.curatedFiles), std::to_wstring(inv.importedFiles)});
    if (inv.offMods) t += L" " + F(L"{} mod(s) baixado(s) desligado(s) já estão fora do jogo.", {std::to_wstring(inv.offMods)});
    if (!outside.empty()) t += F(L"\nSaem também, se você salvar os dados, os mods instalados fora do app: {}.", {shortList(outside, 4)});
    if (!stay.empty()) t += F(L"\nFicam sem mexer (não são do gerenciador): {}.", {shortList(stay, 4)});
    t += T(L"\n\nSALVAR DADOS: seus mods e configurações ficarão guardados para você restaurar depois.\nPARA SEMPRE: apaga os mods e as configurações deles.");
    openModal(M_REMOVEALL, T(L"DESINSTALAR TODOS"), t, {{T(L"SALVAR DADOS E DESINSTALAR"), L"S", B_SAVE_REMOVE}, {T(L"DESINSTALAR PARA SEMPRE"), L"P", B_FOREVER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}});
}
static void whyNot(int n) {   // "Resolver": o motivo inteiro e o que da para fazer
    if (n < 0 || n >= (int)gDyn.size()) return; const Dyn& d = gDyn[n]; std::vector<MB> b = {{T(L"ENTENDI"), L"ENTER", B_OK}};
    if (!gHaveGame) b = {{T(L"ESCOLHER PASTA"), L"ENTER", B_OTHER_FOLDER}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}; else if (d.modId.empty() && (!d.pkg.error.empty() || d.ev.st == mm::St::Unsupported)) b.push_back({T(L"ABRIR A PASTA DE MODS"), L"A", B_INBOX});
    openModal(M_INFO, T(L"NÃO DÁ PARA INSTALAR AINDA"), d.title + L"\n\n" + dynDesc(d), b);
}
static void askForever() {
    mm::Inventory inv = mm::inventory(gL, gS, gCur); int files = 0; for (auto& it : inv.items) if (!it.dir) ++files;
    std::wstring t = F(L"Vai apagar:\n· {} arquivo(s) de mods gerenciados na pasta do jogo", {std::to_wstring(files)});
    if (!gS.mods.empty()) t += F(L"\n· {} mod(s) baixado(s) instalado(s), ligados ou desligados", {std::to_wstring(gS.mods.size())});
    if (mm::hasSnapshot(gL)) t += F(L"\n· a cópia de restauração guardada em {}", {W8(gS.savedAt)});
    t += T(L"\nFicam: o jogo, seus saves, a Pasta de mods, a sessão privada e o que não é do gerenciador.\n\nAs configurações e a cópia de restauração serão apagadas. Esta ação não pode ser desfeita.");
    openModal(M_FOREVER, T(L"DESINSTALAR PARA SEMPRE"), t, {{T(L"CANCELAR"), L"ENTER", B_CANCEL}, {T(L"DESINSTALAR PARA SEMPRE"), L"P", B_FOREVER_GO}});
}
static void doRestore(bool accept, std::function<void(bool)> after = nullptr) {
    if (!ensureGameWritable()) return;
    runCore(T(L"Restaurar mods"), [accept]() { mm::Layout L = gL; mm::State s; mm::loadState(L, s);
        if (!accept) { mm::RestoreCheck c = mm::checkRestore(L, s); if (c.ok && c.gameChanged) { mm::Result r; r.msg = "#JOGO_MUDOU"; return r; } }
        return mm::restore(L, s, accept); }, after);
}
static void select(int i, bool animate);
static void showAdded() {   // chamada quando a lista de mods baixados muda
    if (gJustAdded.empty() || gTab != TAB_MODS) return;
    for (int i = 0; i < NITEMS; ++i) { if (ITEMS[i].kind != K_DYN) continue; const Dyn& d = gDyn[ITEMS[i].dyn]; bool hit = gJustAdded.count(d.pkg.srcName) != 0; for (auto& n : d.dups) hit = hit || gJustAdded.count(n); if (hit) { gJustAdded.clear(); select(i, false); return; } }
}
static void addMods(const std::vector<fs::path>& v) {
    if (v.empty()) return; auto names = std::make_shared<std::set<std::string>>(); fs::path inbox = gL.inbox; std::wstring one = v.size() == 1 ? F(L"Adicionar {}", {v[0].filename().wstring()}) : F(L"Adicionar {} mods", {std::to_wstring(v.size())});
    if (gRunning) return; gJustAdded.clear(); gAddedNames = names;
    runCore(one, [v, names, inbox]() {
        mm::Result all; all.ok = true; for (auto& p : v) { std::vector<fs::path> got; mm::Result r = mm::addMod(p, inbox, got); all.ok = all.ok && r.ok; if (all.msg.empty()) all.msg = r.msg; else if (!r.ok && r.msg != all.msg) { all.lines.push_back(all.msg); all.msg = r.msg; } else all.lines.push_back(r.msg); for (auto& g : got) names->insert(mm::u8(g.filename())); }
        return all; });
}
static void chooseMods() {
    IFileOpenDialog* d = nullptr; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    COMDLG_FILTERSPEC t[] = {{T(L"Mods"), L"*.zip;*.7z;*.rar;*.asi;install.xml"}}; d->SetFileTypes(1, t); d->SetTitle(T(L"Escolha o arquivo do mod"));
    DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_ALLOWMULTISELECT | FOS_DONTADDTORECENT); std::vector<fs::path> v; IShellItemArray* l = nullptr;
    if (SUCCEEDED(d->Show(gWnd)) && SUCCEEDED(d->GetResults(&l))) { DWORD n = 0; l->GetCount(&n); for (DWORD k = 0; k < n; ++k) { IShellItem* it = nullptr; if (FAILED(l->GetItemAt(k, &it))) continue; PWSTR p = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { v.push_back(p); CoTaskMemFree(p); } it->Release(); } l->Release(); }
    d->Release(); addMods(v);
}
// devolve true se a op era do gerenciador (tratada aqui)
static bool managerOp(int item, const char* op) {
    if (op[0] != '#') return false;
    if (tabOp(op)) return true;
    if (!strcmp(op, "#inbox")) { std::error_code ec; fs::create_directories(gL.inbox, ec); ShellExecuteW(gWnd, L"open", gL.inbox.c_str(), nullptr, nullptr, SW_SHOWNORMAL); return true; }
    if (!strcmp(op, "#trocarjogo")) { if (gRunning) return true; gLog.clear(); gLog.push_back(T(L" Procurando o jogo...")); gSearching = true; HANDLE th = CreateThread(nullptr, 0, discoverThread, nullptr, 0, nullptr); if (th) CloseHandle(th); kick(); return true; }
    if (gRunning) return true;
    if (!strcmp(op, "#adicionar")) { chooseMods(); return true; } if (gShotMode && !strncmp(op, "#adicionar:", 11)) { addMods({mm::P(op + 11)}); return true; }   // com o caminho: so no modo de teste
    if (!strcmp(op, "#remover")) { askRemoveAll(); return true; }
    if (!strcmp(op, "#restaurar")) { if (gameRunning()) { info(T(L"O JOGO ESTÁ ABERTO"), T(L"Feche o Red Dead Redemption 2 antes de restaurar os mods.")); return true; } doRestore(false); return true; }
    Dyn* d = dynAt(op); if (!d) return true;
    std::string id = d->modId; std::wstring title = d->title;
    if (!strncmp(op, "#p:", 3)) {
        std::vector<std::wstring> l; for (auto& s : d->ev.plan) l.push_back(C8(s));
        if (d->variant >= 0 && d->ev.plan.empty()) for (auto& f : d->pkg.variants[d->variant].files) l.push_back(W8(f.src + "  ->  " + f.dst));
        openModal(M_PLAN, T(L"PLANO DE INSTALAÇÃO"), F(L"{}: {} arquivo(s), origem -> destino na pasta do jogo.", {title, std::to_wstring(l.size())}) + (d->ev.reason.empty() ? L"" : L"\n" + C8(d->ev.reason)), {{T(L"FECHAR"), L"ENTER", B_OK}}, l, 0);
        return true;
    }
    if (!strncmp(op, "#v:", 3)) { std::vector<std::wstring> l; for (auto& v : d->pkg.variants) { std::wstring s = F(L"{}  ({} arquivos)", {W8(v.label), std::to_wstring(v.files.size())}); l.push_back(s); }
        gModalItem = item; openModal(M_VARIANT, T(L"ESCOLHA A VARIANTE"), T(L"Este pacote traz versões que não podem ser instaladas juntas."), {{T(L"USAR ESTA"), L"ENTER", B_VARIANT}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}, l, d->variant < 0 ? 0 : d->variant); return true; }
    if (!ensureGameWritable()) return true;
    if (gameRunning()) { info(T(L"O JOGO ESTÁ ABERTO"), T(L"Feche o Red Dead Redemption 2 antes.")); return true; }
    if (!strncmp(op, "#i:", 3)) { mm::Package pk = d->pkg; int v = d->variant; runCore(F(L"Instalar {}", {title}), [pk, v]() { mm::Layout L = gL; mm::State s; mm::loadState(L, s); return mm::install(L, s, pk, v, gCur); }); return true; }
    if (!strncmp(op, "#on:", 4) || !strncmp(op, "#off:", 5)) { bool on = op[2] == 'n'; runCore(F(on ? L"Ligar {}" : L"Desligar {}", {title}), [id, on]() { mm::Layout L = gL; mm::State s; mm::loadState(L, s); return mm::setEnabled(L, s, id, on); }, nullptr, true); return true; }
    if (!strncmp(op, "#u:", 3)) { gModalAct = 0; gModalItem = item;
        openModal(M_UNINST, T(L"DESINSTALAR"), title + T(L"\n\nAs configurações ficam guardadas para uma próxima instalação."), {{T(L"DESINSTALAR"), L"ENTER", B_UNINST_KEEP}, {T(L"APAGAR AS CONFIGURAÇÕES TAMBÉM"), L"A", B_UNINST_DEL}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); return true; }
    return true;
}
static void writePrivateSession();
static void modalButton(int bid) {
    ModalKind k = gModal; int item = gModalItem;
    if (k == M_PASSWORD && bid == B_CREATE_PWD && gPwdInput.size() < 4) return;
    if (bid == B_GENPWD) { genPassword(); return; }   // continua na mesma janela
    if (bid == B_ADDGUEST) { std::wstring n = gPwdInput; while (!n.empty() && n.back() == L' ') n.pop_back(); while (!n.empty() && n[0] == L' ') n.erase(0, 1); if (n.empty()) return;
        gModal = M_NONE; aModal.go(aModal.val(), 0, .16); gGuests.push_back(n); saveGuests(); rebuildAll(); kick(); return; }
    int sel = gMSel;
    gModal = M_NONE; aModal.go(aModal.val(), 0, .16); kick();
    switch (bid) {
        case B_CONTINUE: if (k == M_CLOTH) startOp(item, gModalAct); break;
        case B_CREATE_PWD: writePrivateSession(); if (gLastRc == 0) roomTouched(); break;
        case B_ROOM_NEW: newRoomInvite(); break; case B_ROOM_JOIN: acceptInvite(); break; case B_ROOM_KICK: kickNow(); break;
        case B_UNFRIEND: unfriendNow(); break;
        case B_SAVE_REMOVE: runCore(T(L"Salvar dados e desinstalar"), []() { mm::Layout L = gL; mm::State s; mm::loadState(L, s); return mm::saveAndRemove(L, s, gCur); }); break;
        case B_SAVE_REST: runCore(T(L"Salvar dados e desinstalar"), []() { mm::Layout L = gL; mm::State s; mm::loadState(L, s); return mm::saveLeftovers(L, s, gCur); }); break;
        case B_INBOX: managerOp(-1, "#inbox"); break;
        case B_FOREVER: askForever(); break;
        case B_FOREVER_GO: runCore(T(L"Desinstalar para sempre"), []() { mm::Layout L = gL; mm::State s; mm::loadState(L, s); return mm::removeForever(L, s, gCur); }); break;
        case B_RESTORE_ANYWAY: doRestore(true); break;
        case B_ADMIN: relaunchAdmin(); break;
        case B_RETRY: {
            fs::path g; if (mm::loadConfig(gL.app, g)) { std::string why; if (mm::isGameRoot(g, &why)) { bindGame(g); rebuildAll(); toast(T(L"PASTA DO JOGO"), T(L"Encontrada de novo"), false); } else { gMissingWhy = W8(why); ensureGameWritable(); } }
            else { managerOp(-1, "#trocarjogo"); }
            break; }
        case B_USE_FOLDER: {
            if (sel < 0 || sel >= (int)gFound.size()) break;
            fs::path g = gFound[gFound.size() == 1 ? 0 : sel].path; std::string why;
            if (!mm::isGameRoot(g, &why)) { info(T(L"PASTA INVÁLIDA"), C8(why)); break; }
            mm::saveConfig(gL.app, g); bindGame(g); gCur.build(fs::path(gDir) / L"arquivos"); rebuildAll(); SetEvent(gScanEvt);
            toast(T(L"PASTA DO JOGO"), T(L"Confirmada"), false); break; }
        case B_OTHER_FOLDER: chooseFolderDialog(); break;
        case B_VARIANT: if (item >= 0 && item < (int)gItems.size() && gItems[item].dyn >= 0) { Dyn& d = gDyn[gItems[item].dyn]; gVariant[d.pkg.fingerprint] = sel; rebuildAll(); } break;
        case B_UNINST_KEEP: case B_UNINST_DEL: {
            if (item < 0 || item >= (int)gItems.size() || gItems[item].dyn < 0) break;
            std::string mid = gDyn[gItems[item].dyn].modId; bool wipe = bid == B_UNINST_DEL; std::wstring title = gDyn[gItems[item].dyn].title;
            if (mid.empty()) break;
            runCore(F(L"Desinstalar {}", {title}), [mid, wipe]() { mm::Layout L = gL; mm::State s; mm::loadState(L, s); return mm::uninstall(L, s, mid, wipe); });
            break; }
        default: break;
    }
}
