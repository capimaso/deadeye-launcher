// ============================================================ telas da conta
// A mesma lista dos mods: a pincelada vermelha desliza ate o item escolhido, o texto dele fica claro e a explicacao aparece ao lado.
// Campo de texto tambem e uma linha da lista. Incluido depois do idioma.inc.
enum Tela { CT_FECHADA, CT_INICIO, CT_CRIAR, CT_CODIGO, CT_NOVO_PERFIL, CT_ENTRAR, CT_ESQUECI, CT_SENHA_NOVA, CT_PERFIL, CT_APELIDO, CT_TROCAR_SENHA, CT_APAGAR };
enum { F_EMAIL, F_PASS, F_NEW, F_CODE, F_NICK, F_N };
struct Field { std::wstring s; size_t cur = 0, from = 0; };   // from..cur = trecho selecionado
struct CRow { std::wstring label, desc; int field = -1; const char* op = ""; std::wstring mark; bool gold = false; };

static mm::Cloud gCloud; static CRITICAL_SECTION gCloudCs;    // gCloud so dentro das tarefas; a janela usa a copia gMe
static mm::Account gMe;
static Tela gTela = CT_FECHADA; static bool gCtFirst = false;
static Field gF[F_N]; static int gCtSel = 0, gCtHover = -1; static bool gShowPass = false, gCodeOk = false;
static std::vector<CRow> gCR; static std::vector<RECT> gCRR; static RECT gCtFoot[3]; static int gCtLabelW = 0;
static std::wstring gCtMsg; static bool gCtBad = false; static const wchar_t* gCtBusy = nullptr; static double gCtResend = -1000;
static std::string gPhotoNew; static HBITMAP gPhotoBmp = nullptr, gPhotoNewBmp = nullptr, gPhotoMini = nullptr;
static const int PHOTO_SIDE = 132;
static const double RESEND_WAIT = 60;   // o servidor so aceita outro e-mail depois de 1 minuto

static bool contaOpen() { return gTela != CT_FECHADA; }
static bool contaBusy() { return gCtBusy != nullptr; }
static std::wstring contaMark() { return gMe.refresh.empty() ? L"" : gMe.nick.empty() ? T(L"SEM PERFIL") : W8(gMe.nick); }

// ------------------------------------------------------------ tarefas de rede: uma por vez, fora da janela
#define WM_APP_CONTA (WM_APP + 7)
struct CtJob { std::function<std::string()> fn; std::function<void(const std::string&)> done; std::string err; mm::Account me; bool front, quiet; };   // quiet = quem pediu refaz a lista, se precisar
static DWORD WINAPI ctThread(LPVOID p) {
    CtJob* j = (CtJob*)p; EnterCriticalSection(&gCloudCs);
    try { j->err = j->fn(); } catch (...) { j->err = "server"; }
    j->me = gCloud.me; PostMessageW(gWnd, WM_APP_CONTA, 0, (LPARAM)j);   // dentro da trava: a janela recebe na ordem certa
    LeaveCriticalSection(&gCloudCs); return 0;
}
static void friendsSync();
static void contaDone(CtJob* j) { bool out = gMe.refresh != "" && j->me.refresh == ""; gMe = j->me; if (j->front) gCtBusy = nullptr; j->done(j->err); friendsSync(); if (!j->quiet || out) rebuildAll(); delete j; kick(); }
static void ctRun(const wchar_t* label, std::function<std::string()> fn, std::function<void(const std::string&)> done, bool quiet = false) {   // label nullptr = em segundo plano, sem travar a tela
    if (label && gCtBusy) return;
    CtJob* j = new CtJob{std::move(fn), std::move(done), "", {}, label != nullptr, quiet}; if (label) { gCtBusy = label; gRunStart = now(); gCtMsg.clear(); }
    if (gShotMode) { ctThread(j); MSG m; while (PeekMessageW(&m, gWnd, WM_APP_CONTA, WM_APP_CONTA, PM_REMOVE)) DispatchMessageW(&m); return; }
    HANDLE th = CreateThread(nullptr, 0, ctThread, j, 0, nullptr); if (th) CloseHandle(th); else { j->err = "server"; contaDone(j); } kick();
}
static std::wstring ctError(const std::string& e) {
    if (e == "offline") return T(L"Sem conexão com o servidor. Confira a internet e tente de novo.");
    if (e == "wait") return T(L"Muitos pedidos seguidos. Espere um minuto e tente de novo.");
    if (e == "bad_email") return T(L"Confira o e-mail: ele não parece completo.");
    if (e == "email_taken") return T(L"Este e-mail já tem conta. Volte e escolha \"Já tenho conta\".");
    if (e == "bad_login") return gTela == CT_ENTRAR ? T(L"E-mail ou senha incorretos.") : T(L"Senha incorreta.");
    if (e == "not_confirmed") return T(L"Falta confirmar o e-mail. Mandamos um código novo.");
    if (e == "weak_password") return T(L"A senha precisa ter pelo menos 8 caracteres.");
    if (e == "same_password") return T(L"A senha nova é igual à atual. Escolha outra.");
    if (e == "invite_gone") return T(L"Este convite não vale mais: a sessão terminou ou ele foi cancelado."); if (e == "own_session" || e == "not_owner") return T(L"Você já está em outra sessão. Use VOLTAR AO PÚBLICO na aba SESSÃO e tente de novo.");
    if (e == "bad_session_code") return T(L"O código da sessão precisa ter de 4 a 32 letras minúsculas ou números. Troque o código e tente de novo.");
    if (e == "bad_code") return T(L"Código errado ou vencido. Confira os 8 números ou peça outro.");
    if (e == "bad_nick") return T(L"O apelido precisa ter de 3 a 20 letras sem acento, números ou _.");
    if (e == "nick_taken") return T(L"Esse apelido já está em uso. Escolha outro.");
    if (e == "signed_out") return T(L"A sua sessão terminou. Entre de novo.");
    if (e == "password_not_set") return T(L"O e-mail foi confirmado, mas a senha não foi salva. Peça um código para escolher a senha.");
    if (e == "others_still_in") return T(L"A senha foi trocada, mas os outros computadores podem continuar na conta. Troque a senha de novo para tirar todos.");
    if (e == "no_such_nick") return T(L"Ninguém usa esse apelido.");
    if (e == "too_many") return T(L"Você tem pedidos demais sem resposta. Cancele algum na aba PEDIDOS antes de mandar outro.");
    if (e == "gone") return T(L"Esse pedido não existe mais.");
    if (e == "blocked") return T(L"Esta conta está bloqueada.");
    if (e == "photo_too_big") return T(L"A foto ficou grande demais. Escolha outra.");
    return T(L"O servidor não respondeu como esperado. Tente de novo daqui a pouco.");
}
static void ctSay(const std::wstring& m, bool bad) { gCtMsg = m; gCtBad = bad; kick(); }
static void setBmp(HBITMAP& b, HBITMAP n) { if (b) DeleteObject(b); b = n; }

// ------------------------------------------------------------ o que cada tela mostra
static const wchar_t* ctTitle() {
    switch (gTela) {
        case CT_CRIAR: return T(L"CRIAR CONTA"); case CT_CODIGO: return T(L"CÓDIGO DO E-MAIL"); case CT_NOVO_PERFIL: return T(L"SEU PERFIL"); case CT_ENTRAR: return T(L"ENTRAR");
        case CT_ESQUECI: case CT_SENHA_NOVA: return T(L"SENHA NOVA"); case CT_PERFIL: return T(L"PERFIL"); case CT_APELIDO: return T(L"APELIDO");
        case CT_TROCAR_SENHA: return T(L"TROCAR SENHA"); case CT_APAGAR: return T(L"APAGAR CONTA"); default: return T(L"CONTA"); }
}
static void ctBuild() {
    std::vector<CRow> v;
    auto act = [&](const wchar_t* l, const char* op, const std::wstring& d, const std::wstring& mark = L"", bool gold = false) { CRow r; r.label = l; r.op = op; r.desc = d; r.mark = mark; r.gold = gold; v.push_back(r); };
    auto field = [&](const wchar_t* l, int f, const std::wstring& d) { CRow r; r.label = l; r.field = f; r.desc = d; v.push_back(r); };
    auto show = [&] { act(T(L"Mostrar senha"), "ver", T(L"Mostra na tela as letras da senha."), gShowPass ? T(L"LIGADO") : T(L"DESLIGADO"), gShowPass); };
    auto again = [&] { int left = (int)ceil(RESEND_WAIT - (now() - gCtResend)); act(T(L"Mandar outro código"), "reenviar", T(L"O código novo substitui o anterior."), left > 0 ? std::to_wstring(left) + L" s" : L""); };
    const std::wstring nickRule = T(L"De 3 a 20 letras sem acento, números ou _. É por ele que os seus amigos vão achar você."), newPass = T(L"Pelo menos 8 caracteres. Use uma senha que você não usa em outros sites."),
        photoText = T(L"A foto é cortada em um quadrado e reduzida. Ela é pública: quem tiver o endereço dela consegue ver."), mail = W8(N8(gF[F_EMAIL].s)),
        codeText = F(L"Mandamos um código de 8 números para {}. Ele vale por 1 hora.\n\nSe não chegar em alguns minutos, olhe a caixa de spam.", {mail});
    switch (gTela) {
        case CT_INICIO:
            act(T(L"Criar conta"), "criar", T(L"Escolha um apelido e uma foto. Com a conta você adiciona amigos e vê quem está online.\n\nEla é opcional: os mods e a sessão privada funcionam sem conta."));
            act(T(L"Já tenho conta"), "entrar", T(L"Entre com o e-mail e a senha da sua conta do DeadEye Launcher."));
            if (gCtFirst) act(T(L"Continuar sem conta"), "pular", T(L"O app continua sem usar a internet. Dá para criar a conta depois, clicando em ENTRAR, acima das abas."));
            break;
        case CT_CRIAR:
            field(T(L"E-mail"), F_EMAIL, T(L"Serve para entrar e recuperar a senha. As outras pessoas não veem o seu e-mail.")); field(T(L"Senha"), F_PASS, newPass); show();
            act(T(L"Criar conta"), "criar!", T(L"Mandamos um código para o seu e-mail, para confirmar que ele é seu. A senha não fica guardada neste computador.")); break;
        case CT_CODIGO: field(T(L"Código"), F_CODE, codeText); act(T(L"Confirmar"), "confirmar", codeText); again(); break;
        case CT_NOVO_PERFIL:
            field(T(L"Apelido"), F_NICK, nickRule); act(T(L"Escolher foto"), "foto", photoText, gPhotoNew.empty() ? T(L"OPCIONAL") : T(L"ESCOLHIDA"), !gPhotoNew.empty());
            act(T(L"Salvar perfil"), "perfil!", T(L"Dá para trocar o apelido e a foto depois.")); break;
        case CT_ENTRAR:
            field(T(L"E-mail"), F_EMAIL, T(L"O e-mail da sua conta.")); field(T(L"Senha"), F_PASS, T(L"A senha do DeadEye Launcher, não a da Rockstar.")); show();
            act(T(L"Entrar"), "entrar!", T(L"Você continua conectado neste computador até sair da conta.")); act(T(L"Esqueci a senha"), "esqueci", T(L"Mandamos um código para o seu e-mail e você escolhe outra senha.")); break;
        case CT_ESQUECI: field(T(L"E-mail"), F_EMAIL, T(L"O e-mail da sua conta.")); act(T(L"Mandar código"), "recuperar", T(L"Se este e-mail tiver conta, o código chega em alguns minutos.")); break;
        case CT_SENHA_NOVA:
            if (!gCodeOk) field(T(L"Código"), F_CODE, codeText); field(T(L"Senha nova"), F_NEW, newPass); show();
            act(T(L"Salvar senha"), "senha!", T(L"Os outros computadores saem da conta.")); if (!gCodeOk) again(); break;
        case CT_PERFIL:
            act(T(L"Apelido"), "apelido", nickRule, W8(gMe.nick), true); act(T(L"Foto"), "foto", photoText); act(T(L"Senha"), "senha", T(L"Para trocar a senha, você confirma a atual."));
            act(T(L"Sair da conta"), "sair", T(L"A conta continua existindo. Para voltar, entre com o e-mail e a senha.")); act(T(L"Apagar conta"), "apagar", T(L"Apaga do servidor o e-mail, o apelido, a foto e a lista de amigos. Os seus mods não mudam.")); break;
        case CT_APELIDO: field(T(L"Apelido"), F_NICK, nickRule); act(T(L"Salvar apelido"), "apelido!", T(L"O apelido antigo fica livre para outra pessoa usar.")); break;
        case CT_TROCAR_SENHA: field(T(L"Senha atual"), F_PASS, T(L"A senha que você usa hoje para entrar.")); field(T(L"Senha nova"), F_NEW, newPass); show(); act(T(L"Salvar senha"), "senha!", T(L"Os outros computadores saem da conta.")); break;
        case CT_APAGAR: field(T(L"Senha"), F_PASS, T(L"Digite a senha para confirmar que a conta é sua.")); act(T(L"Apagar para sempre"), "apagar!", T(L"Apaga do servidor o e-mail, o apelido, a foto e a lista de amigos. Não dá para desfazer.")); break;
        default: break;
    }
    gCR = std::move(v); if (gCtSel >= (int)gCR.size()) gCtSel = std::max(0, (int)gCR.size() - 1);
    gCRR.assign(gCR.size(), RECT{}); int y = P(HEADER_RULE_Y + 34);
    for (size_t k = 0; k < gCR.size(); ++k) { if (k && gCR[k - 1].field >= 0 && gCR[k].field < 0) y += P(12); gCRR[k] = {P(62), y, P(538), y + gRowH}; y += gRowH; }   // um respiro entre os campos e os comandos
}
static void ctAim(bool slide) { if (gCRR.empty()) return; float t = (float)gCRR[gCtSel].top; if (slide) aConta.go(aConta.val(), t, 0.17); else aConta.go(t, t, 0.001); }
static void ctSelect(int k) { if (k < 0 || k >= (int)gCR.size() || k == gCtSel) return; gCtSel = k; if (gCR[k].field >= 0) { Field& f = gF[gCR[k].field]; f.from = 0; f.cur = f.s.size(); } ctAim(true); kick(); }
static void wipe(int f) { if (!gF[f].s.empty()) SecureZeroMemory(&gF[f].s[0], gF[f].s.size() * sizeof(wchar_t)); gF[f] = Field(); }
static void ctGo(Tela t) {
    if (t != CT_CODIGO) { wipe(F_PASS); gShowPass = false; }
    wipe(F_NEW); wipe(F_CODE); gCodeOk = false; if (t == CT_NOVO_PERFIL || t == CT_APELIDO) { gF[F_NICK] = Field(); gF[F_NICK].s = W8(gMe.nick); gF[F_NICK].cur = gF[F_NICK].s.size(); }
    if (t == CT_INICIO || t == CT_PERFIL) { gPhotoNew.clear(); setBmp(gPhotoNewBmp, nullptr); }
    gTela = t; gCtSel = 0; gCtHover = -1; gHoverBtn = -1; gCtMsg.clear(); ctBuild();
    if ((t == CT_ENTRAR || t == CT_CRIAR) && !gF[F_EMAIL].s.empty()) gCtSel = 1;   // o e-mail ja veio da tela anterior
    if (!gCR.empty() && gCR[gCtSel].field == F_EMAIL) gF[F_EMAIL].cur = gF[F_EMAIL].from = gF[F_EMAIL].s.size();
    ctAim(false); kick();
}
static void openConta(bool first) { gCtFirst = first; gTip.clear(); gHoverRow = -1; ctGo(gMe.refresh.empty() ? CT_INICIO : gMe.nick.empty() ? CT_NOVO_PERFIL : CT_PERFIL); if (first) aOpen.go(0, 1, 0.3); }
// Sem conta neste PC, o app abre na tela da conta, ate a pessoa entrar ou escolher continuar sem conta.
static fs::path skipFile() { return gL.app / "sem-conta.txt"; }
static bool contaAsk() { return gMe.refresh.empty() && !exists(skipFile().wstring()); }
static void ctClose() {
    if (gCtFirst && gMe.refresh.empty()) writeBin(skipFile(), "O app nao pergunta mais sobre a conta. Ela continua acima das abas, em ENTRAR.\r\n");
    bool first = gCtFirst; ctGo(CT_INICIO); gF[F_EMAIL] = Field(); gTela = CT_FECHADA; gCtFirst = false; KillTimer(gWnd, 2);
    rebuildAll(); kick(); if (first) { aOpen.go(0, 1, 0.3); kick(); firstRun(); }
}
static void ctEnter() { if (gMe.nick.empty()) ctGo(CT_NOVO_PERFIL); else if (gCtFirst) ctClose(); else ctGo(CT_PERFIL); }   // entrou na conta
static void ctCountdown() { gCtResend = now(); SetTimer(gWnd, 2, 1000, nullptr); }
static void ctFail(const std::string& e) {
    if (e == "signed_out" && gTela >= CT_PERFIL) ctGo(CT_ENTRAR);
    ctSay(ctError(e), true);
}

// ------------------------------------------------------------ comandos
static void loadPhoto() { std::string j = gMe.avatar.empty() ? "" : readBin(photoFile()); setBmp(gPhotoBmp, j.empty() ? nullptr : jpegBitmap(j, P(PHOTO_SIDE))); setBmp(gPhotoMini, j.empty() ? nullptr : jpegBitmap(j, P(PROF_SIDE))); }
static std::string pullPhoto() { std::string b; std::error_code ec; if (gCloud.me.avatar.empty()) fs::remove(photoFile(), ec); else if (gCloud.fetchPhoto(b).empty()) writeBin(photoFile(), b); return ""; }   // sem a foto o resto funciona igual
static void ctPhoto(const std::wstring& path) {
    std::string j; if (!photoToJpeg(path, j)) { ctSay(T(L"Não consegui abrir essa imagem. Escolha um arquivo JPG ou PNG."), true); return; }
    if (gTela == CT_NOVO_PERFIL) { gPhotoNew = j; setBmp(gPhotoNewBmp, jpegBitmap(j, P(PHOTO_SIDE))); gCtMsg.clear(); kick(); return; }
    ctRun(T(L"Enviando a foto..."), [j] { std::string e = gCloud.savePhoto(j); if (e.empty()) writeBin(photoFile(), j); return e; }, [](const std::string& e) { if (!e.empty()) { ctFail(e); return; } loadPhoto(); ctSay(T(L"Foto trocada."), false); });
}
static void ctOp(const std::string& op) {
    if (gCtBusy) return;
    std::string mail = N8(gF[F_EMAIL].s), pass = N8(gF[F_PASS].s), fresh = N8(gF[F_NEW].s), code = N8(gF[F_CODE].s), nick = N8(gF[F_NICK].s), lang = LANG_CODE[gLang];
    if (op == "criar") ctGo(CT_CRIAR); else if (op == "entrar") ctGo(CT_ENTRAR); else if (op == "esqueci") ctGo(CT_ESQUECI); else if (op == "pular") ctClose();
    else if (op == "apelido") ctGo(CT_APELIDO); else if (op == "senha") ctGo(CT_TROCAR_SENHA); else if (op == "apagar") ctGo(CT_APAGAR);
    else if (op == "ver") { gShowPass = !gShowPass; kick(); }
    else if (op == "foto") { std::wstring p; if (choosePhoto(p)) ctPhoto(p); }
    else if (op == "criar!") ctRun(T(L"Mandando o código..."), [=] { return gCloud.signUp(mail, pass, lang); }, [](const std::string& e) { if (!e.empty()) { ctFail(e); return; } ctGo(CT_CODIGO); ctCountdown(); });
    else if (op == "confirmar") ctRun(T(L"Conferindo o código..."), [=] { std::string e = gCloud.confirmSignUp(mail, code, pass); if (e.empty()) pullPhoto(); return e; },
        [](const std::string& e) { if (e == "password_not_set") { ctGo(CT_ESQUECI); ctFail(e); return; } if (!e.empty() && gMe.refresh.empty()) { ctFail(e); return; } loadPhoto(); ctEnter(); if (contaOpen() && e == "others_still_in") ctFail(e); });
    else if (op == "reenviar") {
        if (now() - gCtResend < RESEND_WAIT) return; bool sign = gTela == CT_CODIGO;
        ctRun(T(L"Mandando o código..."), [=] { return sign ? gCloud.resendSignUp(mail) : gCloud.recover(mail); }, [](const std::string& e) { if (!e.empty()) { ctFail(e); return; } ctCountdown(); wipe(F_CODE); ctSay(T(L"Mandamos outro código."), false); }); }
    else if (op == "entrar!") ctRun(T(L"Entrando..."), [=] {
            std::string e = gCloud.signIn(mail, pass); if (e == "not_confirmed") { std::string r = gCloud.resendSignUp(mail); return r.empty() || r == "wait" ? e : r; }
            if (e.empty()) pullPhoto(); return e; },
        [](const std::string& e) { if (e == "not_confirmed") { ctGo(CT_CODIGO); ctCountdown(); ctSay(ctError(e), false); return; } if (!e.empty()) { ctFail(e); return; } loadPhoto(); ctEnter(); });
    else if (op == "recuperar") ctRun(T(L"Mandando o código..."), [=] { return gCloud.recover(mail); }, [](const std::string& e) { if (!e.empty()) { ctFail(e); return; } ctGo(CT_SENHA_NOVA); ctCountdown(); });
    else if (op == "senha!") {
        bool forgot = gTela == CT_SENHA_NOVA, ok = gCodeOk; if (gF[F_NEW].s.size() < mm::PASS_MIN) { ctFail("weak_password"); return; }   // antes de gastar o codigo
        ctRun(T(L"Salvando a senha..."), [=] {
            if (!forgot) return gCloud.changePassword(pass, fresh);
            if (!ok) { std::string e = gCloud.confirmRecover(mail, code); if (!gCloud.signedIn()) return e; }
            std::string e = gCloud.setPassword(fresh); if (e.empty() || e == "others_still_in") pullPhoto(); return e; },
        [forgot](const std::string& e) {
            bool others = e == "others_still_in";
            if (!e.empty() && !others) { if (forgot && !gMe.refresh.empty() && !gCodeOk) { gCodeOk = true; gCtSel = 0; ctBuild(); ctAim(false); } ctFail(e); return; }   // o codigo ja valeu: so falta a senha
            loadPhoto(); ctEnter(); if (others) { if (!contaOpen()) openConta(false); ctFail(e); } else if (contaOpen() && gTela == CT_PERFIL) ctSay(T(L"Senha trocada."), false); }); }
    else if (op == "perfil!") { std::string ph = gPhotoNew; ctRun(T(L"Salvando o perfil..."), [=] { std::string e = gCloud.saveNick(nick); if (!e.empty() || ph.empty()) return e; e = gCloud.savePhoto(ph); if (e.empty()) writeBin(photoFile(), ph); return e; },
        [](const std::string& e) { if (!e.empty() && gMe.nick.empty()) { ctFail(e); return; } loadPhoto(); if (e.empty()) { ctEnter(); return; } ctGo(CT_PERFIL); ctSay(std::wstring(T(L"O apelido foi salvo, mas a foto não.")) + L" " + ctError(e), true); }); }
    else if (op == "apelido!") ctRun(T(L"Salvando o apelido..."), [=] { return gCloud.saveNick(nick); }, [](const std::string& e) { if (!e.empty()) { ctFail(e); return; } ctGo(CT_PERFIL); ctSay(T(L"Apelido trocado."), false); });
    else if (op == "sair") ctRun(T(L"Saindo..."), [] { gCloud.signOut(); return std::string(); }, [](const std::string&) { loadPhoto(); gF[F_EMAIL] = Field(); ctGo(CT_INICIO); ctSay(T(L"Você saiu da conta."), false); });
    else if (op == "apagar!") ctRun(T(L"Apagando a conta..."), [=] { return gCloud.deleteAccount(pass); }, [](const std::string& e) { if (!e.empty()) { ctFail(e); return; } loadPhoto(); gF[F_EMAIL] = Field(); ctGo(CT_INICIO); ctSay(T(L"A conta foi apagada."), false); });
}
static void ctEsc() {
    if (gCtBusy) return;
    switch (gTela) {
        case CT_CRIAR: case CT_ENTRAR: ctGo(CT_INICIO); break; case CT_CODIGO: ctGo(CT_CRIAR); break; case CT_ESQUECI: ctGo(CT_ENTRAR); break;
        case CT_SENHA_NOVA:   // com o codigo aceito e sem senha nova, desistir sai da conta: a senha antiga pode ser de outra pessoa
            if (gCodeOk) ctRun(T(L"Saindo..."), [] { gCloud.signOut(); return std::string(); }, [](const std::string&) { ctGo(CT_ENTRAR); }); else ctGo(CT_ESQUECI); break;
        case CT_APELIDO: case CT_TROCAR_SENHA: case CT_APAGAR: ctGo(CT_PERFIL); break; default: ctClose(); }
}
static void contaStart() {   // abertura do app: so usa a internet se ja existe conta neste PC
    InitializeCriticalSection(&gCloudCs); gCloud.http = cloudHttp; gCloud.key = CLOUD_KEY; gCloud.save = saveAccount; gCloud.clock = [] { return (int64_t)time(nullptr); };
    if (!mm::unpackAccount(dpapi(readBin(accountFile()), false), gCloud.me)) return;
    gMe = gCloud.me; loadPhoto();
}
static void contaResume() {
    if (gMe.refresh.empty()) return;
    ctRun(nullptr, [] { std::string e = gCloud.resume(); if (e.empty()) pullPhoto(); return e; }, [](const std::string& e) { loadPhoto(); if (e == "signed_out" && gTela >= CT_PERFIL) ctFail(e); });
}
static void contaLang() { if (gMe.refresh.empty()) return; std::string l = LANG_CODE[gLang]; ctRun(nullptr, [l] { return gCloud.setLang(l); }, [](const std::string&) {}); }   // idioma dos proximos e-mails

// ------------------------------------------------------------ campo de texto
static Field* ctField() { return contaOpen() && gCtSel < (int)gCR.size() && gCR[gCtSel].field >= 0 ? &gF[gCR[gCtSel].field] : nullptr; }
static bool isPass(int f) { return f == F_PASS || f == F_NEW; }
static std::wstring ctShown(int f) { return isPass(f) && !gShowPass ? std::wstring(gF[f].s.size(), L'\u2022') : gF[f].s; }
static void ctInsert(const std::wstring& t) {   // digitado ou colado: so entra o que cabe no campo
    Field* f = ctField(); if (!f || gCtBusy) return; int id = gCR[gCtSel].field; std::wstring add;
    for (wchar_t c : t) { if (c < 32 || c == 127) continue;
        if (id == F_CODE && !(c >= L'0' && c <= L'9')) continue; if (id == F_EMAIL && (c == L' ' || c == 0xA0)) continue;
        if (id == F_NICK && !mm::validNick("aa" + N8(std::wstring(1, c)))) continue; add += c; }
    size_t a = std::min(f->cur, f->from), b = std::max(f->cur, f->from), max = id == F_CODE ? mm::CODE_LEN : id == F_NICK ? 20 : id == F_EMAIL ? 254 : 72, room = max - std::min(max, f->s.size() - (b - a));
    if (add.size() > room) add.resize(room); if (add.empty()) return;
    f->s.replace(a, b - a, add); f->cur = f->from = a + add.size(); gCtMsg.clear(); kick();
}
static void ctErase(bool back) { Field* f = ctField(); if (!f || gCtBusy) return; size_t a = std::min(f->cur, f->from), b = std::max(f->cur, f->from); if (a == b) { if (back) { if (!a) return; --a; } else { if (b >= f->s.size()) return; ++b; } } f->s.erase(a, b - a); f->cur = f->from = a; gCtMsg.clear(); kick(); }
static void ctPaste() {
    ctInsert(pasteText().substr(0, 400));
}
static RECT ctValueRect(int k) { RECT r = gCRR[k]; return {r.left + P(14) + gCtLabelW + P(22), r.top, r.right - P(18), r.bottom}; }
static int ctScroll(HDC dc, int k) { int f = gCR[k].field; RECT v = ctValueRect(k); int x = textSize(dc, fItem, ctShown(f).substr(0, gF[f].cur)).cx, w = v.right - v.left - P(3); return k == gCtSel && x > w ? x - w : 0; }
static size_t ctCharAt(int k, int x) { HDC dc = gBack; std::wstring s = ctShown(gCR[k].field); x -= ctValueRect(k).left - ctScroll(dc, k); size_t n = 0; while (n < s.size() && (textSize(dc, fItem, s.substr(0, n)).cx + textSize(dc, fItem, s.substr(0, n + 1)).cx) / 2 < x) ++n; return n; }

// ------------------------------------------------------------ desenho
static void drawFace(HDC dc, int x, int y, int side, HBITMAP b, const std::wstring& name, COLORREF frame = RGB(120, 112, 100)) {
    int s = P((float)side); RECT r = {x, y, x + s, y + s};
    if (b) blendBmp(dc, x, y, s, s, b, s, s, 255);
    else {   // sem foto: a primeira letra do apelido; sem conta, um vulto
        fillAlpha(dc, r, RGB(0, 0, 0), 150); std::wstring l = upper(name.substr(0, 1)); HFONT f = side > 100 ? fTitle : fH2;
        if (!l.empty()) { Ink k = inkOf(dc, f, l); text(dc, f, x + (s - (k.r - k.l)) / 2 - k.l, y + (s - (k.b - k.t)) / 2 - k.t, l, C_DIM); }
        else { HRGN clip = CreateRectRgn(x, y, x + s, y + s); SelectClipRgn(dc, clip); int cx = x + s / 2, h = s * 17 / 100, w = s * 31 / 100;
            drawRound(dc, cx - h, y + s * 20 / 100, 2 * h, 2 * h, (float)h, C_FAINT); drawRound(dc, cx - w, y + s * 62 / 100, 2 * w, 2 * w, (float)w, C_FAINT); SelectClipRgn(dc, nullptr); DeleteObject(clip); }
    }
    HPEN pen = CreatePen(PS_SOLID, 1, frame); HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH)); Rectangle(dc, r.left, r.top, r.right, r.bottom); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(pen);
}
static void drawPhoto(HDC dc, int x, int y) { drawFace(dc, x, y, PHOTO_SIDE, gPhotoNewBmp ? gPhotoNewBmp : gPhotoBmp, gTela == CT_NOVO_PERFIL ? gF[F_NICK].s : W8(gMe.nick)); }
static void drawProfile(HDC dc, int x, int y, int w, float open) {   // acima das abas: foto e nome; clique (ou P) abre o perfil
    bool in = !gMe.refresh.empty(), hot = gTabHover == PROF_HOVER && !gModal; std::wstring name = in ? contaMark() : T(L"ENTRAR");
    drawFace(dc, x, y, PROF_SIDE, gPhotoMini, in ? W8(gMe.nick) : L"", hot ? C_WHITE : RGB(120, 112, 100)); if (hot) fillAlpha(dc, RECT{x, y, x + P(PROF_SIDE), y + P(PROF_SIDE)}, C_WHITE, 14);
    drawKeyCap(dc, x + P(PROF_SIDE + 10), y + P(PROF_SIDE - 11), L"P");
    HFONT f = fBtn; int sp = P(1); if (textW(dc, f, name, sp) > w) f = fSection; while (name.size() > 4 && textW(dc, f, name, sp) > w) name = name.substr(0, name.size() - (name.back() == L'\u2026' ? 2 : 1)) + L'\u2026';
    textCapsV(dc, f, x, y + P(PROF_SIDE + 4), P(28), name, mix(RGB(14, 12, 11), hot ? C_WHITE : in ? C_GOLD : RGB(226, 219, 206), open), sp);
}
static void drawConta(HDC dc, float open) {
    ctBuild(); drawWinButtons(dc); int ox = (int)((1 - open) * -P(18));
    const std::wstring title = ctTitle(); text(dc, fTitle, P(46), P(20) + (int)((1 - open) * P(10)), title, C_WHITE, P(2)); ++gHeaderTitleTexts; checkFit(L"titulo: " + title, P(46) + textW(dc, fTitle, title, P(2)), rMin.left - P(20));
    blendBmp(dc, P(48), P(HEADER_RULE_Y), gRuleW, 2, gRule, gRuleW, 2, (int)(255 * open));
    gCtLabelW = 0; for (auto& r : gCR) if (r.field >= 0) gCtLabelW = std::max(gCtLabelW, (int)textSize(dc, fItemB, r.label).cx);
    if (gCtHover >= 0 && gCtHover != gCtSel && gCtHover < (int)gCRR.size()) { RECT r = gCRR[gCtHover]; OffsetRect(&r, ox, 0); fillAlpha(dc, r, C_WHITE, 14); }
    blendBmp(dc, P(62) + ox - P(14), (int)aConta.val() - (gBrushH - gRowH) / 2, gBrushW, gBrushH, gBrushRed, gBrushW, gBrushH, (int)(255 * open));   // a mesma pincelada da lista de mods
    for (int k = 0; k < (int)gCR.size(); ++k) {
        const CRow& c = gCR[k]; RECT r = gCRR[k]; OffsetRect(&r, ox, 0); bool sel = k == gCtSel; int ty = r.top + (gRowH - P(21)) / 2;
        COLORREF col = sel ? RGB(255, 250, 242) : k == gCtHover ? C_WHITE : RGB(206, 199, 186);
        text(dc, sel ? fItemB : fItem, r.left + P(14), ty - P(2), c.label, col);
        if (c.field >= 0) {
            RECT v = ctValueRect(k); OffsetRect(&v, ox, 0); const Field& f = gF[c.field]; std::wstring s = ctShown(c.field); int off = ctScroll(dc, k);
            fillAlpha(dc, RECT{v.left, v.bottom - P(7), v.right, v.bottom - P(7) + std::max(1, P(1))}, C_WHITE, sel ? 150 : 50);   // linha de escrever
            HRGN clip = CreateRectRgn(v.left - P(1), v.top, v.right + P(2), v.bottom); SelectClipRgn(dc, clip);
            if (sel && f.cur != f.from) { int a = textSize(dc, fItem, s.substr(0, std::min(f.cur, f.from))).cx, b = textSize(dc, fItem, s.substr(0, std::max(f.cur, f.from))).cx; fillAlpha(dc, RECT{v.left + a - off, v.top + P(6), v.left + b - off, v.bottom - P(8)}, RGB(0, 0, 0), 110); }
            text(dc, fItem, v.left - off, ty - P(2), s, sel ? RGB(255, 250, 242) : C_WHITE);
            if (sel && !gCtBusy) { int x = v.left - off + textSize(dc, fItem, s.substr(0, f.cur)).cx; fillAlpha(dc, RECT{x, v.top + P(7), x + std::max(1, P(1.5f)), v.bottom - P(9)}, C_WHITE, 255); }
            SelectClipRgn(dc, nullptr); DeleteObject(clip); checkFit(L"campo: " + c.label, P(190), v.right - v.left);
        } else if (!c.mark.empty()) {
            int mw = textW(dc, fSection, c.mark, P(2)) - P(2); textCapsV(dc, fSection, r.right - mw - P(18), r.top, gRowH, c.mark, c.gold ? (sel ? RGB(255, 236, 200) : C_GOLD) : sel ? RGB(240, 220, 214) : C_DIM, P(2));
            checkFit(L"linha: " + c.label, textSize(dc, fItemB, c.label).cx + mw + P(46), r.right - r.left);
        } else checkFit(L"linha: " + c.label, textSize(dc, fItemB, c.label).cx + P(32), r.right - r.left);
    }
    // andamento ou resultado, logo abaixo dos comandos
    int my = (gCRR.empty() ? P(140) : gCRR.back().bottom) + P(22), mx = P(76), mw = P(538) - mx;
    if (gCtBusy) {
        text(dc, fBody, mx, my, gCtBusy, C_WHITE); int ly = my + P(28); fillAlpha(dc, RECT{mx, ly, mx + mw, ly + P(2)}, C_WHITE, 30);
        int seg = mw / 4, sx = (int)((float)fmod((now() - gRunStart) * 0.7, 1.0) * (mw + seg)) - seg; RECT sr = {mx + std::max(0, sx), ly, mx + std::min(mw, sx + seg), ly + P(2)}; if (sr.right > sr.left) fillAlpha(dc, sr, C_WHITE, 200);
    } else if (!gCtMsg.empty()) drawWrapped(dc, fBody, RECT{mx, my, mx + mw, my + P(90)}, gCtMsg, gCtBad ? C_REDHI : C_GOLD);
    // explicacao do item escolhido
    if (!gCR.empty()) {
        int x = P(610), w = P(1232) - x, y = P(HEADER_RULE_Y + 28); const CRow& c = gCR[gCtSel];
        if (gTela == CT_PERFIL || gTela == CT_NOVO_PERFIL) {
            drawPhoto(dc, x, y + P(4)); int tx = x + P(PHOTO_SIDE + 24);
            if (gTela == CT_PERFIL) { text(dc, fH2, tx, y, W8(gMe.nick), C_WHITE); RECT er = {tx, y + P(58), P(1232), y + P(84)}; HGDIOBJ o = SelectObject(dc, fBody); SetTextColor(dc, C_DIM); SetBkMode(dc, TRANSPARENT); DrawTextW(dc, W8(gMe.email).c_str(), -1, &er, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS); SelectObject(dc, o); checkFit(L"apelido", textSize(dc, fH2, W8(gMe.nick)).cx, P(1232) - tx); }
            y += P(PHOTO_SIDE + 30);
        } else { std::wstring n = upper(c.label); int th = wrappedHeight(dc, fH2, w, n); drawWrapped(dc, fH2, RECT{x, y, x + w, y + th}, n, C_WHITE); y += th + P(8); }
        blendBmp(dc, x, y, w, 2, gRule, gRuleW, 2, (int)(255 * open)); y += P(20);
        int dh = wrappedHeight(dc, fBody, w, c.desc); drawWrapped(dc, fBody, RECT{x, y, x + w, y + dh}, c.desc, RGB(214, 207, 194)); checkFit(L"explicacao: " + c.label, y + dh, rFooter.top - P(10));
    }
    blendBmp(dc, P(48), rFooter.top - P(4), gRuleW, 2, gRule, gRuleW, 2, (int)(255 * open));
    bool root = gTela == CT_INICIO || gTela == CT_NOVO_PERFIL || gTela == CT_PERFIL;
    int ym = (rFooter.top + rFooter.bottom) / 2 + P(2), x = rFooter.right;
    const wchar_t* lab[3] = {ctField() ? T(L"AVANÇAR") : T(L"SELECIONAR"), T(L"NAVEGAR"), root && gCtFirst ? T(L"PULAR") : T(L"VOLTAR")}; const wchar_t* key[3] = {L"ENTER", L"UPDN", L"ESC"};
    for (int k = 2; k >= 0; --k) { int pw = promptWidth(dc, lab[k], key[k]); x -= pw; gCtFoot[k] = {x - P(6), ym - P(15), x + pw + P(6), ym + P(15)};
        if (gHoverBtn == 300 + k) fillAlpha(dc, gCtFoot[k], C_RED, 190); drawPrompt(dc, x, ym, lab[k], key[k], C_WHITE); x -= P(26); }
}

// ------------------------------------------------------------ mouse e teclado; true = tratado
static void ctActivate() {   // ENTER: num campo, vai para o proximo; no ultimo campo, ja executa o comando da tela
    if (gCR.empty() || gCtBusy) return;
    if (gCR[gCtSel].field < 0) { ctOp(gCR[gCtSel].op); return; }
    int k = gCtSel + 1; if (k < (int)gCR.size() && (gCR[k].field >= 0 || !strcmp(gCR[k].op, "foto"))) { ctSelect(k); return; }
    while (k < (int)gCR.size() && !strcmp(gCR[k].op, "ver")) ++k;
    if (k < (int)gCR.size()) ctOp(gCR[k].op);   // o cursor fica no campo: se der erro, e so corrigir
}
static bool contaInput(UINT msg, WPARAM wp, LPARAM lp) {
    POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; static bool drag = false;
    auto rowAtP = [&] { for (int k = 0; k < (int)gCRR.size(); ++k) if (PtInRect(&gCRR[k], p)) return k; return -1; };
    switch (msg) {
    case WM_TIMER: if (wp != 2) return false; if (now() - gCtResend > RESEND_WAIT) KillTimer(gWnd, 2); kick(); return true;   // contagem do "Mandar outro codigo"
    case WM_MOUSELEAVE: gCtHover = -1; return false;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme{sizeof tme, TME_LEAVE, gWnd, 0}; TrackMouseEvent(&tme);
        if (drag && (wp & MK_LBUTTON) && ctField()) { ctField()->cur = ctCharAt(gCtSel, p.x); kick(); return true; }
        int b = PtInRect(&rMin, p) ? 100 : PtInRect(&rClose, p) ? 101 : -1; for (int k = 0; k < 3; ++k) if (PtInRect(&gCtFoot[k], p)) b = 300 + k;
        int r = rowAtP(); if (b != gHoverBtn || r != gCtHover) { gHoverBtn = b; gCtHover = r; kick(); }
        SetCursor(LoadCursor(nullptr, r >= 0 && gCR[r].field >= 0 ? IDC_IBEAM : b >= 0 || r >= 0 ? IDC_HAND : IDC_ARROW)); return true; }
    case WM_LBUTTONUP: drag = false; return true;
    case WM_LBUTTONDBLCLK: if (rowAtP() == gCtSel && ctField()) { Field* f = ctField(); f->from = 0; f->cur = f->s.size(); kick(); } return true;
    case WM_LBUTTONDOWN: {
        if (PtInRect(&rClose, p)) PostMessageW(gWnd, WM_CLOSE, 0, 0); else if (PtInRect(&rMin, p)) ShowWindow(gWnd, SW_MINIMIZE);
        else if (PtInRect(&gCtFoot[0], p)) ctActivate(); else if (PtInRect(&gCtFoot[1], p)) ctSelect((gCtSel + 1) % (int)gCR.size()); else if (PtInRect(&gCtFoot[2], p)) ctEsc();
        else { int r = rowAtP(); if (r < 0) return true; ctSelect(r); if (Field* f = ctField()) { f->cur = f->from = ctCharAt(r, p.x); drag = true; kick(); } else ctActivate(); }
        return true; }
    case WM_CHAR: { wchar_t c = (wchar_t)wp; if (c >= 32 && c != 127) ctInsert(std::wstring(1, c)); return true; }
    case WM_KEYDOWN: {
        bool shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0; Field* f = ctField(); int n = (int)gCR.size();
        auto to = [&](size_t c) { f->cur = c; if (!shift) f->from = c; kick(); };
        if (wp == VK_ESCAPE) { ctEsc(); return true; } if (gCtBusy || !n) return true;
        if (wp == VK_UP || (wp == VK_TAB && shift)) ctSelect((gCtSel + n - 1) % n); else if (wp == VK_DOWN || wp == VK_TAB) ctSelect((gCtSel + 1) % n);
        else if (wp == VK_RETURN || (wp == VK_SPACE && !f)) ctActivate();
        else if (f) {
            bool pass = isPass(gCR[gCtSel].field); size_t a = std::min(f->cur, f->from), b = std::max(f->cur, f->from);
            if (wp == VK_LEFT) to(!shift && a != b ? a : f->cur ? f->cur - 1 : 0); else if (wp == VK_RIGHT) to(!shift && a != b ? b : std::min(f->s.size(), f->cur + 1)); else if (wp == VK_HOME) to(0); else if (wp == VK_END) to(f->s.size());
            else if (wp == VK_BACK) ctErase(true); else if (wp == VK_DELETE) ctErase(false);
            else if ((ctrl && wp == 'V') || (shift && wp == VK_INSERT)) ctPaste(); else if (ctrl && wp == 'A') { f->from = 0; f->cur = f->s.size(); kick(); }
            else if (ctrl && wp == 'C' && a == b && !pass) { if (!f->s.empty()) copyText(f->s); }   // sem trecho escolhido, copia o campo
            else if (ctrl && (wp == 'C' || wp == 'X') && a != b && !pass) { copyText(f->s.substr(a, b - a)); if (wp == 'X') ctErase(true); }
        }
        return true; }
    case WM_MOUSEWHEEL: return true;
    }
    return false;
}
