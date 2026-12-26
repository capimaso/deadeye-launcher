// ============================================================ convites para a sessao privada e notificacoes do Windows
// O codigo so vai para o servidor quando o dono convida alguem. Quem aceita recebe o codigo e o app grava o startup.meta.
// Incluido depois do amigos.inc.
static bool writeStartup(const std::string& pwd);   // main.cpp
static std::string gRoomTarget;   // pessoa ou convite da pergunta aberta
static bool roomMine() { return !gRoom.id.empty() && gRoom.owner == gMe.id; }
static bool playing() { return !gShotMode && gameRunning(); }

// ------------------------------------------------------------ o codigo do servidor e o do jogo andam juntos
// sessao-convite.txt: conta, sessao e um resumo do ultimo codigo igual nos dois lados. Diz quem mudou depois: o servidor ou este PC.
static fs::path linkFile() { return gL.app / "sessao-convite.txt"; }
static std::string codeSum(const std::string& s) { uint64_t h = 1469598103934665603ull; for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; } char b[24]; snprintf(b, sizeof b, "%016llx", (unsigned long long)h); return b; }
static void saveLink() { std::string t = gMe.id + "\t" + gRoom.id + "\t" + codeSum(gRoom.code); if (readBin(linkFile()) != t) writeBin(linkFile(), t); }
static void clearLink() { std::error_code ec; fs::remove(linkFile(), ec); }
static void roomAct(const wchar_t* label, std::function<std::string()> fn, std::function<void(const std::string&)> done) {   // muda no servidor e le tudo de novo no mesmo pedido
    auto p = std::make_shared<Pulse>(); auto read = std::make_shared<std::string>("server");
    ctRun(label, [=] { std::string e = fn(); *read = readPulse(*p); return e; }, [=](const std::string& e) { done(e); pulseDone(*read, *p); }, true);
}
static void syncRoom() {
    gRoomStale = false; if (!gRoomRead || !gHaveGame || gMe.id.empty()) return; refreshStatus();
    std::string t = readBin(linkFile()), acc, room, sum; { size_t a = t.find('\t'), b = a == std::string::npos ? a : t.find('\t', a + 1); if (b != std::string::npos) { acc = t.substr(0, a); room = t.substr(a + 1, b - a - 1); sum = t.substr(b + 1); } }
    bool linked = acc == gMe.id && !room.empty(), untouched = linked && gPrivate && codeSum(N8(gPrivatePwd)) == sum;   // untouched = neste PC ninguem trocou o codigo
    if (gRoom.id.empty()) {   // a sessao acabou, ou me tiraram dela
        if (!linked) return; if (untouched) { if (playing() || !DeleteFileW(privateFile().c_str())) return; refreshStatus(); toast(T(L"A SESSÃO TERMINOU"), T(L"O Online voltou para as sessões públicas"), false); }
        clearLink(); return;
    }
    if (gPrivate && N8(gPrivatePwd) == gRoom.code) { saveLink(); return; }
    if (untouched && room == gRoom.id) {   // alguem saiu ou o dono trocou o codigo
        if (!playing() && writeStartup(gRoom.code)) { refreshStatus(); saveLink(); toast(T(L"CÓDIGO ATUALIZADO"), F(L"Código: {}", {gPrivatePwd}), false); } else gRoomStale = true; return;
    }
    if (linked && room == gRoom.id) {   // mudou neste PC: codigo novo do dono, ou voltou ao publico
        bool own = roomMine(), priv = gPrivate; std::string code = N8(gPrivatePwd);
        roomAct(nullptr, [=] { return own && priv ? gCloud.setCode(code) : own ? gCloud.endSession() : gCloud.leaveSession(); }, [](const std::string&) {}); return;
    }
    gRoomStale = true;   // entrou por outro PC: este ainda nao tem o codigo
}
static void roomTouched() { if (gRoomRead && !gRoom.id.empty()) { syncRoom(); rebuildAll(); } }   // o codigo deste PC acabou de mudar

// ------------------------------------------------------------ convidar, aceitar, recusar
static std::wstring nickOf(const std::string& id) { for (auto* v : {&gPeople, &gRoom.members}) for (auto& p : *v) if (p.id == id) return W8(p.nick); return id == gRoom.owner ? W8(gRoom.boss) : L""; }
static bool roomReady() {   // vale para criar e para aceitar: pasta do jogo, jogo fechado e permissao
    if (!gHaveGame) { ensureGameWritable(); return false; }
    if (gPirate.pirate) { info(T(L"CÓPIA PIRATA"), pirateText()); return false; }   // com mods, tudo bem: o JOGAR guarda eles antes de abrir o Online
    if (playing()) { info(T(L"O JOGO ESTÁ ABERTO"), T(L"Feche o Red Dead Redemption 2 antes de mudar a sessão do Online.")); return false; }
    return ensureGameWritable();
}
static void sendInvite(const std::string& id) {
    std::string code = N8(gPrivatePwd); std::wstring n = nickOf(id);
    roomAct(L"", [=] { return gCloud.invite(id, code); }, [=](const std::string& e) { if (!e.empty()) info(T(L"NÃO DEU CERTO"), ctError(e)); else toast(T(L"CONVITE ENVIADO"), n, false); });
}
static void newRoomInvite() { if (!roomReady()) return; genPassword(); writePrivateSession(); if (gLastRc == 0) sendInvite(gRoomTarget); }
static void acceptInvite() {
    if (!roomReady()) return; std::string id = gRoomTarget; bool own = roomMine(); auto code = std::make_shared<std::string>();
    roomAct(L"", [=] { std::string e = own ? gCloud.endSession() : ""; return e.empty() ? gCloud.answerInvite(id, true, *code) : e; }, [=](const std::string& e) {
        if (!e.empty()) { info(T(L"NÃO DEU CERTO"), ctError(e)); return; }
        if (!writeStartup(*code)) { info(T(L"NÃO DEU CERTO"), T(L"Você entrou na sessão, mas o app não conseguiu gravar o código no jogo. Use Atualizar código no painel da sessão.")); return; }
        refreshStatus(); switchTab(TAB_SESSAO); toast(T(L"VOCÊ ENTROU NA SESSÃO"), F(L"Código: {}", {gPrivatePwd}), false); });
}
static void kickNow() { genPassword(); std::string id = gRoomTarget, code = N8(gPwdInput); gPwdInput.clear(); roomAct(L"", [=] { return gCloud.kick(id, code); }, [](const std::string& e) { if (!e.empty()) info(T(L"NÃO DEU CERTO"), ctError(e)); }); }
static bool roomOp(const std::string& verb, const std::string& id, const std::wstring& n) {
    if (verb == "chamar") {
        if (!gRoom.id.empty() && !roomMine()) { info(T(L"CONVIDAR"), F(L"Você está na sessão de {}. Só quem criou a sessão pode convidar.", {W8(gRoom.boss)})); return true; }
        gRoomTarget = id; if (gPrivate) { if (gPirate.pirate) info(T(L"CÓPIA PIRATA"), pirateText()); else sendInvite(id); return true; }
        if (roomReady()) openModal(M_ROOM, T(L"CRIAR SESSÃO E CONVIDAR"), F(L"Você ainda não tem uma sessão privada. O app cria uma com um código sorteado e manda o convite para {}.", {n}), {{T(L"CRIAR E CONVIDAR"), L"ENTER", B_ROOM_NEW}, {T(L"CANCELAR"), L"ESC", B_CANCEL}});
    } else if (verb == "deschamar") roomAct(L"", [=] { return gCloud.uninvite(id); }, [](const std::string& e) { if (!e.empty()) info(T(L"NÃO DEU CERTO"), ctError(e)); });
    else if (verb == "entrar" || verb == "negar") {
        std::string inv; for (auto& i : gInv) if (i.from == id) inv = i.id; if (inv.empty()) return true; gRoomTarget = inv;
        if (verb == "negar") roomAct(L"", [=] { std::string c; return gCloud.answerInvite(inv, false, c); }, [](const std::string& e) { if (!e.empty()) info(T(L"NÃO DEU CERTO"), ctError(e)); });
        else if (!roomReady()) return true;
        else if (gPrivate) openModal(M_ROOM, T(L"TROCAR DE SESSÃO"), F(L"Você já está em uma sessão privada. Se aceitar, o código dela é trocado pelo da sessão de {}.", {n}), {{T(L"ACEITAR"), L"ENTER", B_ROOM_JOIN}, {T(L"CANCELAR"), L"ESC", B_CANCEL}});
        else acceptInvite();
    } else if (verb == "expulsar") { gRoomTarget = id; openModal(M_ROOM, T(L"TIRAR DA SESSÃO"), F(L"Tirar {} da sessão? O código muda. Quem fica recebe o novo sozinho.", {n}), {{T(L"TIRAR"), L"T", B_ROOM_KICK}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); }
    else return false;
    return true;
}
static void roomUpdateCode() { if (!roomReady() || gRoom.id.empty()) return; if (writeStartup(gRoom.code)) { refreshStatus(); saveLink(); toast(T(L"CÓDIGO ATUALIZADO"), F(L"Código: {}", {gPrivatePwd}), false); } else info(T(L"NÃO DEU CERTO"), T(L"O app não conseguiu gravar o código no jogo.")); gRoomStale = false; syncRoom(); rebuildAll(); }

// ------------------------------------------------------------ linhas
static std::string roomLink(const std::string& id) {   // o que a pessoa tem com a minha sessao
    if (gRoom.id.empty()) return ""; if (gRoom.owner == id) return "boss"; for (auto& m : gRoom.members) if (m.id == id) return "in"; auto i = gRoom.invited.find(id); return !roomMine() || i == gRoom.invited.end() ? "" : i->second;
}
static void pushRoom() {   // no painel da sessao: codigo atrasado e quem esta nela
    gShown.clear(); if (gRoom.id.empty()) return;
    if (gRoomStale) pushNote(nullptr, T(L"Código desatualizado"), T(L"A sessão trocou de código e este PC ainda não tem o novo. Feche o jogo antes."), T(L"Atualizar"), "#sala:codigo");
    auto add = [&](mm::Person p) { p.relation = p.id == gRoom.owner ? "boss" : "mate"; pushPerson(nullptr, p); };
    if (!roomMine()) { mm::Person b; b.id = gRoom.owner; b.nick = gRoom.boss; for (auto& p : gPeople) if (p.id == b.id) b = p; if (!b.nick.empty()) add(b); }
    for (auto& m : gRoom.members) if (m.id != gMe.id) add(m);
}

// ------------------------------------------------------------ notificacao do Windows
enum { NT_ASK = 1, NT_INVITE = 2, NT_TRAY = 3 };   // NT_TRAY: icone de quando a janela esta escondida
#define WM_APP_NOTICE (WM_APP + 8)
static bool gTray[4], gNoticeOk = false; static int gTrayNews = 0;   // aviso que o icone da janela escondida ainda guarda
static std::string gNoticeAsk;   // icones perto do relogio enquanto ha aviso para ver; quem mandou o pedido mais novo
static void dropNotices() { for (int k = 1; k < 3; ++k) if (gTray[k]) { NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = gWnd; n.uID = k; Shell_NotifyIconW(NIM_DELETE, &n); gTray[k] = false; } }
static void notice(int kind, const std::wstring& title, const std::wstring& body) {
    if (gInTray) gTrayNews = kind;
    if (gShotMode) { gTestNotice = std::to_wstring(kind) + L" " + title + L": " + body; return; }
    if (gInTray) kind = NT_TRAY;   // com a janela escondida ja existe um icone: o aviso sai dele
    static HICON small1 = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED), big = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
    NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = gWnd; n.uID = kind; n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP; n.uCallbackMessage = WM_APP_NOTICE; n.hIcon = small1; wcsncpy(n.szTip, title.c_str(), ARRAYSIZE(n.szTip) - 1);
    if (!gTray[kind]) { gTray[kind] = Shell_NotifyIconW(NIM_ADD, &n) != FALSE; n.uVersion = NOTIFYICON_VERSION_4; Shell_NotifyIconW(NIM_SETVERSION, &n); }
    n.uFlags = NIF_INFO | NIF_TIP | NIF_SHOWTIP; n.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON; n.hBalloonIcon = big; wcsncpy(n.szInfoTitle, title.c_str(), ARRAYSIZE(n.szInfoTitle) - 1); wcsncpy(n.szInfo, body.c_str(), ARRAYSIZE(n.szInfo) - 1); gNoticeOk = Shell_NotifyIconW(NIM_MODIFY, &n) != FALSE;
}
static void newsCheck(bool invOk) {   // o que ja estava la quando o app abriu so aparece no numero ao lado de AMIGOS
    std::set<std::string> now1; std::vector<std::wstring> asks, invs; std::string who;
    for (auto& p : gPeople) if (p.relation == "received") { now1.insert("p" + p.id); if (!gSeen.count("p" + p.id)) { asks.push_back(W8(p.nick)); who = p.id; } }
    if (invOk) for (auto& i : gInv) { now1.insert("c" + i.id); if (!gSeen.count("c" + i.id)) invs.push_back(nickOf(i.from)); } else for (auto& s : gSeen) if (s[0] == 'c') now1.insert(s);
    bool first = !gSeenRead; gSeen = now1; gSeenRead = true; if (first) return;
    if (!asks.empty()) { gNoticeAsk = who; notice(NT_ASK, T(L"Pedido de amizade"), asks.size() == 1 ? F(L"{} quer ser seu amigo.", {asks[0]}) : F(L"Você recebeu {} pedidos.", {std::to_wstring(asks.size())})); }
    if (!invs.empty()) notice(NT_INVITE, T(L"Convite para a sessão"), invs.size() == 1 ? F(L"{} chamou você para jogar.", {invs[0]}) : F(L"Você recebeu {} convites.", {std::to_wstring(invs.size())}));
}
// ------------------------------------------------------------ janela escondida: o X guarda o app perto do relogio
static bool trayIcon() {   // false: o Windows nao aceitou o icone
    if (gShotMode) return gTray[NT_TRAY] = true;
    NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = gWnd; n.uID = NT_TRAY; n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP; n.uCallbackMessage = WM_APP_NOTICE; wcscpy(n.szTip, L"DeadEye Launcher");
    n.hIcon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    if (!Shell_NotifyIconW(NIM_ADD, &n) && !Shell_NotifyIconW(NIM_MODIFY, &n)) return gTray[NT_TRAY] = false;   // ja existe: o Windows refez a barra sem apagar o icone
    n.uVersion = NOTIFYICON_VERSION_4; Shell_NotifyIconW(NIM_SETVERSION, &n); return gTray[NT_TRAY] = true;
}
static void noTrayIcon() { gInTray = false; gTrayNews = 0; if (!gTray[NT_TRAY]) return; gTray[NT_TRAY] = false; if (gShotMode) return; NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = gWnd; n.uID = NT_TRAY; Shell_NotifyIconW(NIM_DELETE, &n); }
static void fadeOut();
static void hideWindow() {   // o app continua: devolve os mods, avisa de pedidos e convites
    if (gInTray) return; int news = gTray[NT_INVITE] ? NT_INVITE : gTray[NT_ASK] ? NT_ASK : 0;
    if (!trayIcon()) { ShowWindow(gWnd, SW_MINIMIZE); return; }   // sem icone nao daria para voltar
    fadeOut(); gInTray = true; dropNotices(); gTrayNews = news; if (!gShotMode) ShowWindow(gWnd, SW_HIDE); SetWindowLongW(gWnd, GWL_EXSTYLE, GetWindowLongW(gWnd, GWL_EXSTYLE) & ~WS_EX_LAYERED);
    if (gAway) { if (gModal) modalButton(B_CANCEL); if (contaOpen() && !contaBusy() && !gCtFirst) ctClose(); }   // uma janela aberta seguraria a volta dos mods
    const fs::path said = gL.app / "bandeja.txt"; std::error_code ec; if (fs::exists(said, ec)) return;   // explica so na primeira vez
    { std::ofstream f(said, std::ios::binary); f << "avisado\r\n"; } notice(NT_TRAY, T(L"O DeadEye continua aberto"), T(L"Para fechar, clique com o botão direito no ícone perto do relógio."));
}
static void showWindow() {
    const bool was = gInTray; noTrayIcon(); if (gShotMode) return;
    if (was && !gStill) { SetWindowLongW(gWnd, GWL_EXSTYLE, GetWindowLongW(gWnd, GWL_EXSTYLE) | WS_EX_LAYERED); SetLayeredWindowAttributes(gWnd, 0, 0, LWA_ALPHA); aOpen.go(0, 1, 0.2); }
    if (was || IsIconic(gWnd)) ShowWindow(gWnd, SW_RESTORE); SetForegroundWindow(gWnd); kick();
}
static void quitApp() {
    if (gRunning) { showWindow(); toast(T(L"AGUARDE"), T(L"Espere a operação terminar antes de fechar"), true); kick(); return; }
    fadeOut(); if (gShotMode) { noTrayIcon(); gTestTarget = L"fechou"; } else DestroyWindow(gWnd);
}
static void trayMenu(int x, int y) {
    HMENU m = CreatePopupMenu(); if (!m) return; AppendMenuW(m, MF_STRING, 1, T(L"Abrir")); AppendMenuW(m, MF_STRING, 2, T(L"Fechar")); SetMenuDefaultItem(m, 1, FALSE);
    SetForegroundWindow(gWnd); int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | (GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN), x, y, 0, gWnd, nullptr);
    PostMessageW(gWnd, WM_NULL, 0, 0); DestroyMenu(m); if (c == 1) showWindow(); else if (c == 2) quitApp();   // a mensagem vazia faz o menu abrir direito na segunda vez
}
static void backNotice(bool ok) {   // os mods voltaram (ou nao) com a janela escondida
    if (!gInTray) return; if (ok) notice(NT_TRAY, T(L"Seus mods voltaram"), T(L"Tudo pronto para jogar a História.")); else notice(NT_TRAY, T(L"Seus mods não voltaram"), T(L"Abra o DeadEye para ver o motivo."));
}
static void openNotice(int kind) {   // clicou no aviso: a janela vem para a frente, ja no pedido ou no convite
    dropNotices(); showWindow(); if (kind != NT_ASK && kind != NT_INVITE) return;
    if (pickerOpen()) return; if (gModal) modalButton(B_CANCEL); if (contaOpen() && !contaBusy() && !gCtFirst) ctClose(); if (contaOpen()) return;
    switchTab(TAB_AMIGOS); int to = -1; for (int i = NITEMS; i--;) { if (ITEMS[i].kind != K_PERSON || gShown[ITEMS[i].dyn].found || hiddenRow(i)) continue; const mm::Person& p = gShown[ITEMS[i].dyn].p; if (kind == NT_ASK ? p.relation == "received" && (to < 0 || p.id == gNoticeAsk) : p.relation == "invite") to = i; } if (to >= 0) select(to, false); kick();
}
static void noticeMsg(WPARAM wp, LPARAM lp) {
    int ev = LOWORD(lp), id = HIWORD(lp);
    if (id == NT_TRAY) { if (!gInTray) return; if (ev == WM_CONTEXTMENU) trayMenu(GET_X_LPARAM(wp), GET_Y_LPARAM(wp)); else if (ev == NIN_BALLOONUSERCLICK || ev == NIN_SELECT || ev == NIN_KEYSELECT) openNotice(gTrayNews); return; }
    if (ev == NIN_BALLOONUSERCLICK || ev == NIN_SELECT || ev == NIN_KEYSELECT) openNotice(id); else if (ev == NIN_BALLOONTIMEOUT && GetForegroundWindow() == gWnd) dropNotices();
}
static void noticeForReal() {   // teste: mostra o aviso no Windows de verdade, confere se ele aceitou e devolve o clique pela mensagem da janela
    notice(NT_INVITE, T(L"Convite para a sessão"), F(L"{} chamou você para jogar.", {L"John_Marston"})); bool shown = gTray[NT_INVITE]; Sleep(1500);
    SendMessageW(gWnd, WM_APP_NOTICE, 0, MAKELPARAM(NIN_BALLOONUSERCLICK, NT_INVITE)); gTestNotice = shown && gNoticeOk && !gTray[NT_INVITE] ? L"windows ok" : L"windows falhou";
}
