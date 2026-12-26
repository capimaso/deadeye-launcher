// ============================================================ tela AMIGOS: amigos, busca, pedidos e convites
// Aqui ficam as linhas; o desenho esta no telas.inc. Quem fala com o servidor e o gCloud (conta.inc); sem conta, nada sai do PC.
// Incluido depois do conta.inc.
#define TIMER_BEAT 3   // "estou aqui", amigos, sessao e convites, a cada 30 s
#define TIMER_FIND 4   // procura quando a pessoa para de digitar
struct Shown { mm::Person p; bool found; };   // found = veio da busca
static std::vector<mm::Person> gPeople, gFound2; static std::vector<Shown> gShown;   // amigos e pedidos; resultado da busca; linhas da aba
static std::map<std::string, HBITMAP> gFaces; static std::set<std::string> gFaceAsked;
static std::string gPeopleOf, gPeopleErr, gFindErr, gAskId; static bool gPeopleRead = false, gFindDone = false; static double gBeatAt = -1000;
static std::wstring gFind;

static bool inFriendsTab() { return gTab == TAB_AMIGOS; }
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
            for (auto& g : *got) { dropSmall(gFaces[g.first]); setBmp(gFaces[g.first], jpegBitmap(g.second, P(PHOTO_SIDE))); } if (e.empty()) pullFaces(); }, true);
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
    for (auto& f : gFaces) if (f.second) { dropSmall(f.second); DeleteObject(f.second); } gFaces.clear(); gFaceAsked.clear();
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
static std::wstring personSub(int i, COLORREF& c) {   // a linha embaixo do apelido
    c = C_SOFT; if (i < 0 || i >= (int)gShown.size()) return L""; const mm::Person& p = gShown[i].p; const std::string& r = p.relation;
    if (r == "friend") {
        if (gShown[i].found) return T(L"Já é seu amigo"); std::string l = roomLink(p.id); if (l == "boss" || l == "in") c = C_LEAF; else if (l == "pending") c = C_GOLD;
        if (l == "boss") return T(L"Você está na sessão desta pessoa"); if (l == "in") return T(L"Na sua sessão"); if (l == "pending") return T(L"Convite enviado"); if (l == "declined") return T(L"Recusou o convite");
        if (!p.online) return L""; c = C_LEAF; return p.mode == "jogando" ? T(L"Jogando") : T(L"Com o app aberto"); }
    return r == "sent" ? T(L"Pedido enviado") : r == "received" ? T(L"Quer ser seu amigo") : r == "boss" ? T(L"Criou a sessão") : r == "mate" ? T(L"Aceitou o convite") : L"";
}
static std::wstring cardText(const mm::Person& p) { std::wstring n = W8(p.nick); return gPirate.pirate ? F(L"{} chamou você, mas esta cópia parece pirata e o Online não funciona", {n}) : !gHaveGame ? F(L"{} chamou você para jogar. Escolha a pasta do jogo primeiro", {n}) : F(L"{} chamou você para jogar no Red Dead Online", {n}); }
static void pushPerson(const wchar_t* section, const mm::Person& p, bool found = false) {
    Item x{}; x.section = section; x.name = WP(W8(p.nick)); x.desc = L""; x.kind = K_PERSON; x.dyn = (int)gShown.size(); auto op = [&](const char* v) { return AP("#gente:" + std::string(v) + ":" + p.id); };
    if (p.relation == "friend") {
        std::string r = roomLink(p.id); int k = 0;
        if (r == "in" && gRoom.owner == gMe.id) x.acts[k++] = {T(L"Tirar da sessão"), op("expulsar")}; else if (r == "pending") x.acts[k++] = {T(L"Cancelar convite"), op("deschamar")}; else if (r != "boss" && r != "in") x.acts[k++] = {T(L"Convidar"), op("chamar")};
        x.acts[k] = {T(L"Remover"), op("remover")};
    } else if (p.relation == "received") { x.acts[0] = {T(L"Aceitar"), op("aceitar")}; x.acts[1] = {T(L"Recusar"), op("tirar")}; }
    else if (p.relation == "invite") {   // aceitar so grava o codigo; os mods saem quando a pessoa clicar em JOGAR
        int k = 0; if (!gHaveGame) x.acts[k++] = {T(L"Escolher pasta"), "#trocarjogo"}; else if (!gPirate.pirate) x.acts[k++] = {T(L"convite|Entrar"), op("entrar")}; x.acts[k] = {T(L"Recusar"), op("negar")}; }
    else if (p.relation == "mate") { if (gRoom.owner == gMe.id) x.acts[0] = {T(L"Tirar"), op("expulsar")}; }
    else if (p.relation == "sent") x.acts[0] = {T(L"Cancelar pedido"), op("tirar")};
    else if (p.relation == "none") x.acts[0] = {T(L"Adicionar"), op("pedir")};
    gItems.push_back(x); gShown.push_back({p, found});
}
static void pushNote(const wchar_t* section, const wchar_t* name, const std::wstring& desc, const wchar_t* label = nullptr, const char* op = nullptr) { Item x{section, name, WP(desc), K_NOTE, nullptr, {}, false, nullptr}; if (label) x.acts[0] = {label, op}; gItems.push_back(x); }
static void pushOffline(const wchar_t* section) { pushNote(section, T(L"Sem conexão"), ctError(gPeopleErr), T(L"Tentar de novo"), "#gente:atualizar"); }
static bool friendsNeedAccount() {
    gShown.clear(); if (!gPeopleOf.empty()) return false;
    if (gMe.refresh.empty()) pushNote(nullptr, T(L"Entrar ou criar conta"), T(L"Para adicionar amigos é preciso ter uma conta. Ela é opcional: sem ela, o app não usa a internet."), T(L"conta|Entrar"), "#conta");
    else pushNote(nullptr, T(L"Escolha o seu apelido"), T(L"É por ele que os seus amigos vão achar você."), T(L"Criar perfil"), "#conta");
    return true;
}
static void buildFriendItems() {
    if (friendsNeedAccount()) return;
    gItems.push_back(Item{nullptr, T(L"Procurar apelido"), L"", K_FIND, nullptr, {}, false, nullptr});
    const wchar_t* sec = T(L"RESULTADO DA BUSCA"); if (gFindDone) {
        if (!gFindErr.empty()) pushNote(sec, T(L"Não deu para procurar"), ctError(gFindErr)); else if (gFound2.empty()) pushNote(sec, T(L"Ninguém com esse apelido"), T(L"Confira com a pessoa como o apelido dela está escrito. Ela precisa ter conta no DeadEye Launcher."));
        for (auto p : gFound2) { if (gPeopleRead) { std::string rel = "none"; for (auto& k : gPeople) if (k.id == p.id) p = k, rel = k.relation; p.relation = rel; }   // o pedido pode ter mudado depois da busca
            pushPerson(sec, p, true); sec = nullptr; }
    }
    if (!gPeopleErr.empty()) pushOffline(nullptr); else if (!gPeopleRead) { pushNote(nullptr, T(L"Carregando..."), L""); return; }
    int n = 0; for (int on = 1; on >= 0; --on) { sec = on ? T(L"amigo|ONLINE") : T(L"OFFLINE"); for (auto& p : gPeople) if (p.relation == "friend" && p.online == (on == 1)) { pushPerson(sec, p); sec = nullptr; ++n; } }
    if (!n && gPeopleErr.empty()) pushNote(nullptr, T(L"Nenhum amigo ainda"), T(L"Procure uma pessoa pelo apelido e mande um pedido. Quando ela aceitar, aparece aqui."));
    sec = T(L"PEDIDOS ENVIADOS"); for (auto& p : gPeople) if (p.relation == "sent") { pushPerson(sec, p); sec = nullptr; }
    for (auto& i : gInv) for (auto p : gPeople) if (p.id == i.from && p.relation == "friend") { p.relation = "invite"; pushPerson(nullptr, p); }   // coluna da direita
    for (auto& p : gPeople) if (p.relation == "received") pushPerson(nullptr, p);
}
