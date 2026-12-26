// ============================================================ abas AMIGOS e PEDIDOS
// A mesma lista e o mesmo painel da aba MODS. Quem fala com o servidor e o gCloud (conta.inc); sem conta, nada sai do PC.
// Incluido depois do conta.inc.
#define TIMER_BEAT 3   // "estou aqui", amigos, sessao e convites, a cada 30 s
#define TIMER_FIND 4   // procura quando a pessoa para de digitar
struct Shown { mm::Person p; std::wstring mark; bool gold; };
static std::vector<mm::Person> gPeople, gFound2; static std::vector<Shown> gShown;   // amigos e pedidos; resultado da busca; linhas da aba
static std::map<std::string, HBITMAP> gFaces; static std::set<std::string> gFaceAsked;
static std::string gPeopleOf, gPeopleErr, gFindErr, gAskId; static bool gPeopleRead = false, gFindDone = false; static double gBeatAt = -1000;
static std::wstring gFind;

static bool inFriendsTab() { return gTab == TAB_AMIGOS || gTab == TAB_PEDIDOS || gTab == TAB_CONVITES; }
static int friendAsks() { int n = 0; for (auto& p : gPeople) n += p.relation == "received"; return n; }
static bool findActive() { return gTab == TAB_AMIGOS && !gModal && gSel >= 0 && gSel < NITEMS && ITEMS[gSel].kind == K_FIND; }
static bool personOnline(int i) { return i >= 0 && i < (int)gShown.size() && gShown[i].p.relation == "friend" && gShown[i].p.online; }

// sessao em que estou, convites recebidos e o que ja foi avisado (o resto esta no convites.inc)
static mm::GameSession gRoom; static std::vector<mm::Invite> gInv; static bool gRoomRead = false, gRoomStale = false, gSeenRead = false; static std::set<std::string> gSeen;
static std::wstring gTestNotice; static int gTestCount = -1;
static void syncRoom(); static void newsCheck(bool invOk); static bool roomOp(const std::string& verb, const std::string& id, const std::wstring& n); static std::string roomLink(const std::string& id); static void openNotice(int kind); static void noticeForReal();

// ------------------------------------------------------------ servidor
struct Pulse { std::vector<mm::Person> people; mm::GameSession room; std::vector<mm::Invite> inv; bool roomOk = false, invOk = false; };
static std::string readPulse(Pulse& p) { std::string e = gCloud.friends(p.people); if (!e.empty()) return e; p.roomOk = gCloud.session(p.room).empty(); p.invOk = gCloud.invites(p.inv).empty(); return e; }
static void pullFaces() {   // fotos que ainda faltam, depois que a lista ja apareceu
    std::vector<mm::Person> want; for (auto* v : {&gPeople, &gFound2}) for (auto& p : *v) if (!p.avatar.empty() && want.size() < 12 && gFaceAsked.insert(p.id).second) want.push_back(p);
    if (want.empty()) return; auto got = std::make_shared<std::map<std::string, std::string>>();
    ctRun(nullptr, [want, got] { for (auto& p : want) { std::string b; if (gCloud.fetchFace(p, b) == "offline") return std::string("offline"); if (!b.empty()) (*got)[p.id] = b; } return std::string(); },
        [want, got](const std::string& e) { if (!e.empty()) for (auto& p : want) if (!got->count(p.id)) gFaceAsked.erase(p.id);   // tenta de novo na proxima vez
            for (auto& g : *got) setBmp(gFaces[g.first], jpegBitmap(g.second, P(PHOTO_SIDE))); if (e.empty()) pullFaces(); }, true);
}
static void peopleDone(const std::string& e, const std::vector<mm::Person>& v) {
    gPeopleErr = e; if (e.empty()) { gPeople = v; gPeopleRead = true; } else for (auto& p : gPeople) p.online = false;   // sem resposta, nao da para dizer quem esta online
    if (inFriendsTab()) rebuildAll(); kick(); if (e.empty()) pullFaces();
}
static void pulseDone(const std::string& e, const Pulse& p) {
    if (e.empty() && p.invOk) gInv = p.inv; if (e.empty() && p.roomOk) { gRoom = p.room; gRoomRead = true; }
    peopleDone(e, p.people); if (!e.empty()) return; if (p.roomOk) syncRoom(); newsCheck(p.invOk); if (gTab == TAB_SESSAO || inFriendsTab()) rebuildAll();
}
static void friendsBeat() {
    if (gPeopleOf.empty()) return; gBeatAt = now(); bool play = !gShotMode && gameRunning(), priv = gPrivate; auto v = std::make_shared<Pulse>();
    ctRun(nullptr, [=] { std::string e = gCloud.beat(play, priv); return e == "offline" ? e : readPulse(*v); }, [v](const std::string& e) { pulseDone(e, *v); }, true);
}
static void friendsSync() {   // chamada sempre que a conta muda: entrou, saiu, criou o apelido
    std::string id = gMe.refresh.empty() || gMe.nick.empty() ? "" : gMe.id; if (id == gPeopleOf) return;
    gPeopleOf = id; gPeople.clear(); gFound2.clear(); gPeopleErr.clear(); gFindErr.clear(); gPeopleRead = gFindDone = false; gFind.clear(); gRoom = {}; gInv.clear(); gSeen.clear(); gRoomRead = gRoomStale = gSeenRead = false;
    for (auto& f : gFaces) if (f.second) DeleteObject(f.second); gFaces.clear(); gFaceAsked.clear();
    KillTimer(gWnd, TIMER_BEAT); KillTimer(gWnd, TIMER_FIND); if (id.empty()) return;
    SetTimer(gWnd, TIMER_BEAT, 30000, nullptr); friendsBeat();
}
static void friendsTabOpened() { if ((inFriendsTab() || gTab == TAB_SESSAO) && now() - gBeatAt > 10) friendsBeat(); }
static void findNow() {
    KillTimer(gWnd, TIMER_FIND); std::string q = N8(gFind); if (gPeopleOf.empty() || q.size() < mm::FIND_MIN) return;
    auto v = std::make_shared<std::vector<mm::Person>>();
    ctRun(nullptr, [=] { return gCloud.search(q, *v); }, [=](const std::string& e) { if (q != N8(gFind)) return; gFindErr = e; gFindDone = true; gFound2 = *v; if (gTab == TAB_AMIGOS) rebuildAll(); if (e.empty()) pullFaces(); }, true);
}
static void findEdit(const std::wstring& s) {
    if (s == gFind) return; gFind = s; KillTimer(gWnd, TIMER_FIND);
    if (gFind.size() < mm::FIND_MIN) { if (gFindDone) { gFound2.clear(); gFindErr.clear(); gFindDone = false; rebuildAll(); } } else SetTimer(gWnd, TIMER_FIND, 500, nullptr);
    kick();
}
static void findType(const std::wstring& t) { std::wstring s = gFind; for (wchar_t c : t) if (s.size() < 20 && mm::validNick("aa" + N8(std::wstring(1, c)))) s += c; findEdit(s); }
static bool findKey(WPARAM k) {   // o campo de procurar e uma linha da lista: letras (inclusive Q, E e P) vao para ele
    bool ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0, shift = GetKeyState(VK_SHIFT) < 0;
    if ((ctrl && k == 'V') || (shift && k == VK_INSERT)) { findEdit(L""); findType(pasteText().substr(0, 200)); }
    else if (ctrl && (k == 'C' || k == 'X')) { if (!gFind.empty()) copyText(gFind); if (k == 'X') findEdit(L""); }
    else if (k == VK_BACK) findEdit(gFind.substr(0, gFind.empty() ? 0 : gFind.size() - 1)); else if (k == VK_DELETE) findEdit(L""); else if (k == VK_RETURN) findNow();
    else return (k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || k == VK_SPACE;
    return true;
}
static void personAct(std::function<std::string()> fn, std::function<void()> ok) {   // muda a amizade e le a lista de novo no mesmo pedido
    auto v = std::make_shared<std::vector<mm::Person>>(); auto read = std::make_shared<std::string>("server");
    ctRun(L"", [=] { std::string e = fn(); *read = gCloud.friends(*v); return e; }, [=](const std::string& e) { if (read->empty()) peopleDone("", *v); if (!e.empty()) { info(T(L"NÃO DEU CERTO"), ctError(e)); return; } ok(); });
}
static bool friendOp(const char* op) {   // "#gente:verbo:id"
    std::string s = op; if (s.compare(0, 7, "#gente:")) return false; s.erase(0, 7); size_t c = s.find(':'); std::string verb = s.substr(0, c), id = c == std::string::npos ? "" : s.substr(c + 1);
    if (gCtBusy) return true; if (verb == "mods") return roomOp(verb, id, L""); if (verb == "atualizar") { friendsBeat(); return true; }
    const mm::Person* who = nullptr; for (auto& x : gShown) if (x.p.id == id) who = &x.p; if (!who) return true; std::wstring n = W8(who->nick); std::string nick = who->nick; if (roomOp(verb, id, n)) return true;
    if (verb == "pedir") { auto now2 = std::make_shared<bool>(false); personAct([=] { return gCloud.askFriend(nick, *now2); }, [=] { toast(*now2 ? T(L"AGORA VOCÊS SÃO AMIGOS") : T(L"PEDIDO ENVIADO"), n, false); }); }
    else if (verb == "aceitar") personAct([=] { return gCloud.acceptFriend(id); }, [=] { toast(T(L"AGORA VOCÊS SÃO AMIGOS"), n, false); });
    else if (verb == "tirar") personAct([=] { return gCloud.dropFriend(id); }, [] {});
    else if (verb == "remover") { gAskId = id; openModal(M_UNFRIEND, T(L"REMOVER AMIGO"), F(L"Remover {} dos seus amigos? Vocês deixam de ver quando o outro está online.", {n}), {{T(L"REMOVER"), L"R", B_UNFRIEND}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); }
    return true;
}
static void unfriendNow() { std::string id = gAskId; personAct([=] { return gCloud.dropFriend(id); }, [] {}); }

// ------------------------------------------------------------ linhas
static const wchar_t* personStatus(int i) {
    if (i < 0 || i >= (int)gShown.size()) return nullptr; const mm::Person& p = gShown[i].p;
    if (p.relation == "friend") return !p.online ? T(L"OFFLINE") : p.mode == "jogando" ? T(L"JOGANDO") : T(L"NO APP");
    return p.relation == "sent" ? T(L"PEDIDO ENVIADO") : p.relation == "received" ? T(L"PEDIDO RECEBIDO") : p.relation == "invite" ? T(L"CONVITE RECEBIDO") : p.relation == "invited" ? T(L"CONVITE ENVIADO") : p.relation == "boss" ? T(L"CRIOU A SESSÃO") : p.relation == "mate" ? T(L"NA SESSÃO") : nullptr;
}
static void pushPerson(const wchar_t* section, const mm::Person& p, const std::wstring& mark, bool gold) {
    std::wstring n = W8(p.nick), d; Item x{}; x.section = section; x.name = WP(n); x.kind = K_PERSON; x.dyn = (int)gShown.size(); auto op = [&](const char* v) { return AP("#gente:" + std::string(v) + ":" + p.id); };
    if (p.relation == "friend") {
        d = !p.online ? F(L"{} não está com o DeadEye Launcher aberto agora.", {n}) : p.mode != "jogando" ? F(L"{} está com o DeadEye Launcher aberto.", {n}) : F(L"{} está com o jogo aberto.", {n});
        if (p.online && p.inPrivate) d += L"\n\n" + F(L"A sessão privada está ligada. Você só entra se {} convidar ou mandar o código.", {n});
        std::string r = roomLink(p.id); int k = 0; if (r == "boss") d += L"\n\n" + F(L"Você está na sessão de {}.", {n}); else if (r == "in") d += L"\n\n" + F(L"{} está na sua sessão.", {n}); else if (r == "pending") d += L"\n\n" + F(L"{} ainda não respondeu ao convite.", {n}); else if (r == "declined") d += L"\n\n" + F(L"{} recusou o convite.", {n});
        if (r == "in" && gRoom.owner == gMe.id) x.acts[k++] = {T(L"TIRAR DA SESSÃO"), op("expulsar")}; else if (r == "pending") x.acts[k++] = {T(L"CANCELAR CONVITE"), op("deschamar")}; else if (r != "boss" && r != "in") x.acts[k++] = {T(L"CONVIDAR PARA A SESSÃO"), op("chamar")};
        x.acts[k] = {T(L"REMOVER AMIGO"), op("remover")};
    } else if (p.relation == "received") { d = F(L"{} mandou um pedido de amizade. Se você aceitar, vocês passam a ver quando o outro está online.", {n}); x.acts[0] = {T(L"ACEITAR"), op("aceitar")}; x.acts[1] = {T(L"RECUSAR"), op("tirar")}; }
    else if (p.relation == "invite") {   // so da para aceitar com o jogo pronto para o Online
        d = F(L"{} chamou você para uma sessão privada no Red Dead Online. Se você aceitar, o app grava o código no jogo.", {n});
        if (!gHaveGame) { d += L"\n\n" + std::wstring(T(L"Escolha a pasta do jogo primeiro.")); x.acts[0] = {T(L"ESCOLHER PASTA"), "#trocarjogo"}; x.acts[1] = {T(L"RECUSAR"), op("negar")}; }
        else if (sessionBlocked()) { d += L"\n\n" + (gPirate.pirate ? pirateText() : F(L"Você está com mods no jogo. Para aceitar, use \"Desinstalar todos\" na aba MODS: dá para guardar tudo e restaurar depois.", {})); int k = 0; if (!gPirate.pirate) x.acts[k++] = {T(L"IR PARA MODS"), "#gente:mods"}; x.acts[k] = {T(L"RECUSAR"), op("negar")}; }
        else { x.acts[0] = {T(L"ACEITAR"), op("entrar")}; x.acts[1] = {T(L"RECUSAR"), op("negar")}; } }
    else if (p.relation == "invited") { d = F(L"{} ainda não respondeu ao convite.", {n}); x.acts[0] = {T(L"CANCELAR CONVITE"), op("deschamar")}; }
    else if (p.relation == "boss") d = F(L"Você está na sessão de {}. Para sair, use VOLTAR AO PÚBLICO em \"Sessão privada\".", {n});
    else if (p.relation == "mate") { d = gRoom.owner == gMe.id ? F(L"{} está na sua sessão.", {n}) : F(L"{} está na mesma sessão que você.", {n}); d += L"\n\n" + std::wstring(T(L"A lista mostra quem aceitou o convite, não quem está com o jogo aberto.")); if (gRoom.owner == gMe.id) x.acts[0] = {T(L"TIRAR DA SESSÃO"), op("expulsar")}; }
    else if (p.relation == "sent") { d = F(L"{} ainda não respondeu ao seu pedido.", {n}); x.acts[0] = {T(L"CANCELAR PEDIDO"), op("tirar")}; }
    else { d = F(L"Se {} aceitar o seu pedido, vocês passam a ver quando o outro está online.", {n}); x.acts[0] = {T(L"ADICIONAR AMIGO"), op("pedir")}; }
    x.desc = WP(d); gItems.push_back(x); gShown.push_back({p, mark, gold});
}
static void pushNote(const wchar_t* section, const wchar_t* name, const std::wstring& desc, const wchar_t* label = nullptr, const char* op = nullptr) { Item x{section, name, WP(desc), K_NOTE, nullptr, {}, false, nullptr}; if (label) x.acts[0] = {label, op}; gItems.push_back(x); }
static void pushOffline(const wchar_t* section) { pushNote(section, T(L"Sem conexão"), ctError(gPeopleErr), T(L"TENTAR DE NOVO"), "#gente:atualizar"); }
static bool friendsNeedAccount() {
    gShown.clear(); if (!gPeopleOf.empty()) return false;
    if (gMe.refresh.empty()) pushNote(nullptr, T(L"Entrar ou criar conta"), T(L"Para adicionar amigos é preciso ter uma conta. Ela é opcional: sem ela, o app não usa a internet."), T(L"ENTRAR OU CRIAR CONTA"), "#conta");
    else pushNote(nullptr, T(L"Criar perfil"), T(L"Escolha um apelido. É por ele que os seus amigos vão achar você."), T(L"CRIAR PERFIL"), "#conta");
    return true;
}
static void buildFriendItems() {
    if (friendsNeedAccount()) return;
    gItems.push_back(Item{T(L"PROCURAR PESSOAS"), T(L"Apelido"), T(L"Digite o começo do apelido, com pelo menos 3 letras.\n\nA busca mostra só o apelido e a foto."), K_FIND, nullptr, {}, false, nullptr});
    if (gFindDone) {
        if (!gFindErr.empty()) pushNote(nullptr, T(L"Não deu para procurar"), ctError(gFindErr)); else if (gFound2.empty()) pushNote(nullptr, T(L"Ninguém com esse apelido"), T(L"Confira com a pessoa como o apelido dela está escrito. Ela precisa ter conta no DeadEye Launcher."));
        for (auto p : gFound2) { if (gPeopleRead) { std::string rel = "none"; for (auto& k : gPeople) if (k.id == p.id) p = k, rel = k.relation; p.relation = rel; }   // o pedido pode ter mudado depois da busca
            pushPerson(nullptr, p, p.relation == "friend" ? T(L"AMIGO") : p.relation == "sent" ? T(L"PEDIDO ENVIADO") : p.relation == "received" ? T(L"PEDIDO RECEBIDO") : T(L"ADICIONAR"), p.relation == "none" || p.relation == "received"); }
    }
    if (!gPeopleErr.empty()) pushOffline(T(L"AMIGOS")); else if (!gPeopleRead) { pushNote(T(L"AMIGOS"), T(L"Carregando..."), L""); return; }
    int n = 0; for (int on = 1; on >= 0; --on) { bool first = true;
        for (auto& p : gPeople) if (p.relation == "friend" && p.online == (on == 1)) { pushPerson(first ? on ? T(L"amigo|ONLINE") : T(L"OFFLINE") : nullptr, p, on ? p.mode == "jogando" ? T(L"JOGANDO") : T(L"NO APP") : L"", true); first = false; ++n; } }
    if (!n && gPeopleErr.empty()) pushNote(T(L"AMIGOS"), T(L"Nenhum amigo ainda"), T(L"Procure uma pessoa pelo apelido e mande um pedido. Quando ela aceitar, aparece aqui."));
}
static void buildAskItems() {
    if (friendsNeedAccount()) return;
    if (!gPeopleErr.empty()) pushOffline(T(L"RECEBIDOS")); else if (!gPeopleRead) { pushNote(T(L"RECEBIDOS"), T(L"Carregando..."), L""); return; }
    bool first = gPeopleErr.empty(); for (auto& p : gPeople) if (p.relation == "received") { pushPerson(first ? T(L"RECEBIDOS") : nullptr, p, L"", false); first = false; }
    if (first && gPeopleErr.empty()) pushNote(T(L"RECEBIDOS"), T(L"Nenhum pedido recebido"), T(L"Quando alguém mandar um pedido de amizade, ele aparece aqui."));
    first = true; for (auto& p : gPeople) if (p.relation == "sent") { pushPerson(first ? T(L"ENVIADOS") : nullptr, p, L"", false); first = false; }
}

// ------------------------------------------------------------ desenho
static const wchar_t* personMark(int i) { return i >= 0 && i < (int)gShown.size() && !gShown[i].mark.empty() ? gShown[i].mark.c_str() : nullptr; }
static bool personGold(int i) { return i >= 0 && i < (int)gShown.size() && gShown[i].gold; }
static void drawFindField(HDC dc, const RECT& r, int ty, bool sel, int nameW) {   // a mesma linha de escrever das telas da conta
    RECT v = {r.left + P(14) + nameW + P(22), r.top, r.right - P(18), r.bottom}; int w = textSize(dc, fItem, gFind).cx, off = std::max(0, w - (int)(v.right - v.left) + P(3));
    fillAlpha(dc, RECT{v.left, v.bottom - P(7), v.right, v.bottom - P(7) + std::max(1, P(1))}, C_WHITE, sel ? 150 : 50);
    int st = SaveDC(dc); IntersectClipRect(dc, v.left - P(1), v.top, v.right + P(2), v.bottom); text(dc, fItem, v.left - off, ty - P(2), gFind, sel ? RGB(255, 250, 242) : C_WHITE);
    if (sel) fillAlpha(dc, RECT{v.left - off + w, v.top + P(7), v.left - off + w + std::max(1, P(1.5f)), v.bottom - P(9)}, C_WHITE, 255); RestoreDC(dc, st);
}
static int drawPersonHead(HDC m, int i, int y, int w) {   // foto, apelido e estado; devolve onde o painel continua
    const Shown& s = gShown[i]; std::wstring n = W8(s.p.nick); auto f = gFaces.find(s.p.id); drawFace(m, 0, y + P(4), PHOTO_SIDE, f == gFaces.end() ? nullptr : f->second, n);
    int x = P(PHOTO_SIDE + 24); HFONT hf = textSize(m, fH2, n).cx > w - x ? fTab : fH2; text(m, hf, x, y + (hf == fH2 ? 0 : P(10)), n, C_WHITE); checkFit(L"apelido", textSize(m, hf, n).cx, w - x);
    if (const wchar_t* st = personStatus(i)) { textCapsV(m, fSection, x, y + P(56), P(24), st, personOnline(i) ? C_GOLD : C_DIM, P(2)); checkFit(L"estado da pessoa", x + textW(m, fSection, st, P(2)), w); }
    return y + P(PHOTO_SIDE + 24);
}

// ------------------------------------------------------------ teste: --conta "passo" (varias vezes), sem janela na tela
static void askCode(); static void select(int i, bool animate); static void requestAct(int item, int act); 
static void contaTest(const std::wstring& step, const std::wstring& shot) {
    size_t c = step.find(L':'); std::wstring a = step.substr(0, c), b = c == std::wstring::npos ? L"" : step.substr(c + 1);
    auto key = [](WPARAM k) { SendMessageW(gWnd, WM_KEYDOWN, k, 0); };
    auto ctrl = [&](WPARAM k) { BYTE ks[256] = {}; ks[VK_CONTROL] = 0x80; SetKeyboardState(ks); key(k); ks[VK_CONTROL] = 0; SetKeyboardState(ks); };
    if (a == L"abrir") openConta(b == L"primeira"); else if (a == L"inicio") { if (contaAsk()) openConta(true); } else if (a == L"digita") for (wchar_t ch : b) SendMessageW(gWnd, WM_CHAR, ch, 0);
    else if (a == L"aba") { switchTab(b == L"sessao" ? TAB_SESSAO : b == L"ajustes" ? TAB_AJUSTES : b == L"amigos" ? TAB_AMIGOS : b == L"pedidos" ? TAB_PEDIDOS : b == L"convites" ? TAB_CONVITES : TAB_MODS); rebuildAll(); aTab.go((float)tabTop(gTab), (float)tabTop(gTab), 0.001); aDetail.go(1, 1, 0.001); }
    else if (a == L"perfil") { render(); SendMessageW(gWnd, WM_LBUTTONDOWN, 0, MAKELPARAM((gProfRect.left + gProfRect.right) / 2, (gProfRect.top + gProfRect.bottom) / 2)); }
    else if (a == L"senha") { gPwdInput.clear(); askCode(); } else if (a == L"anotar") tabOp("#addconv"); else if (a == L"colar") { gTestClip = b; ctrl('V'); } else if (a == L"ctrl") ctrl(b[0]);
    else if (a == L"tecla") key(b == L"ENTER" ? VK_RETURN : b == L"ESC" ? VK_ESCAPE : b == L"CIMA" ? VK_UP : b == L"APAGA" ? VK_BACK : b.size() == 1 ? (WPARAM)b[0] : b == L"DEL" ? VK_DELETE : b == L"ESQUERDA" ? VK_LEFT : b == L"INICIO" ? VK_HOME : VK_DOWN);
    else if (a == L"clica") { ctBuild(); int k = _wtoi(b.c_str()); if (k < (int)gCRR.size()) contaInput(WM_LBUTTONDOWN, 0, MAKELPARAM(gCRR[k].right - P(30), (gCRR[k].top + gCRR[k].bottom) / 2)); }
    else if (a == L"foto") ctPhoto(b); else if (a == L"ocupado") { gCtBusy = T(L"Entrando..."); gRunStart = now() - 0.6; }
    else if (a == L"tela") { gMe = {"u1", "arthur@exemplo.com", "Arthur_Morgan", "", "x"}; gF[F_EMAIL].s = L"arthur@exemplo.com"; ctGo((Tela)_wtoi(b.c_str())); }
    else if (a == L"aviso") { if (!gTestNotice.empty()) openNotice(gTestNotice[0] - L'0'); } else if (a == L"pulso") friendsBeat(); else if (a == L"windows") { gShotMode = false; noticeForReal(); gShotMode = true; } else if (a == L"jogar" || a == L"mouse") SendMessageW(gWnd, a == L"mouse" ? WM_MOUSEMOVE : WM_LBUTTONDOWN, 0, MAKELPARAM(playRect().left + P(20), playRect().top + P(20))); else if (a == L"adm") gTestAdm = b == L"1"; else if (a == L"rockstar") gTestRock = b; else if (a == L"protegida") gTestProt = b == L"1"; else if (a == L"launcher") gTestRgl = b; else if (a == L"registro") { size_t q = b.find(L'|'); gTestTarget = regStr(HKEY_LOCAL_MACHINE, b.substr(0, q).c_str(), q == std::wstring::npos ? L"" : b.c_str() + q + 1); } else if (a == L"abre") { gShotMode = false; playGame(); gShotMode = true; } else if (a == L"jogo") { gTestGame = b == L"1"; gameLook(); } else if (a == L"numero") gTestCount = _wtoi(b.c_str());
    else if (a == L"espera") gCtResend = -1000; else if (a == L"mensagem") ctSay(ctError(N8(b)), true);
    else if (a == L"tempo") { double t0 = now(); MSG m; while (now() - t0 < _wtoi(b.c_str()) / 1000.0) { while (PeekMessageW(&m, gWnd, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(10); } }
    else if (a == L"procura") SendMessageW(gWnd, WM_TIMER, 4, 0); else if (a == L"seleciona") { for (int k = NITEMS; k--;) if (b == ITEMS[k].name) { select(k, false); break; } } else if (a == L"acao") { int v[3], n = visibleActs(gSel, v), k = _wtoi(b.c_str()); if (k < n) requestAct(gSel, v[k]); }
    if (contaOpen()) { ctBuild(); ctAim(false); } aOpen.go(1, 1, 0.001); aDetail.go(1, 1, 0.001); if (gModal) aModal.go(1, 1, 0.001);
    FILE* f = _wfopen((shot + L".conta.txt").c_str(), L"ab"); if (!f) return;
    auto line = [](std::wstring t) { for (auto& c : t) if (c == L'\r' || c == L'\n' || c == L'|') c = L' '; return N8(t); }; std::wstring names; for (auto& it : gItems) names += std::wstring(names.empty() ? L"" : L";") + it.name;
    std::wstring marks; for (size_t k = 0; k < gItems.size(); ++k) { const wchar_t* m = gItems[k].kind == K_PERSON ? personMark(gItems[k].dyn) : nullptr; marks += std::wstring(k ? L";" : L"") + (m ? m : L""); }
    std::wstring btns; if (gSel >= 0 && gSel < NITEMS) { int v[3], n = visibleActs(gSel, v); for (int k = 0; k < n; ++k) btns += (k ? L";" : L"") + std::wstring(ITEMS[gSel].acts[v[k]].label); }
    fprintf(f, "%s|tela=%d|sel=%d|apelido=%s|entrou=%d|foto=%d|ruim=%d|%s|campo=%s|copiado=%s|itens=%s|marcas=%s|procura=%s|pedidos=%d|sel2=%d|estado=%s|aviso=%s|convites=%d|aba=%d|modal=%s|toast=%s|codigo=%s|botoes=%s|rostos=%d|jogar=%s|abriu=%d %s\n", line(step).c_str(), (int)gTela, gCtSel, gMe.nick.c_str(), !gMe.refresh.empty(), gPhotoBmp != nullptr, gCtBad && !gCtMsg.empty(), line(gCtMsg).c_str(), line(gModal ? gPwdInput : L"").c_str(), line(gTestClip).c_str(), line(names).c_str(), line(marks).c_str(), line(gFind).c_str(), friendAsks(), gSel, line(modsStateText(modsState())).c_str(), line(gTestNotice).c_str(), (int)gInv.size(), (int)gTab, line(gModal ? gModalText : L"").c_str(), line(now() - gToastStart < 60 ? gToastTitle : L"").c_str(), line(gPrivatePwd).c_str(), line(btns).c_str(), (int)std::count_if(gFaces.begin(), gFaces.end(), [](auto& x) { return x.second; }), line(playText()).c_str(), gTestOpened, line(gTestTarget).c_str()); fclose(f);
}
