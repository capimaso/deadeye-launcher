// Testes da conta (core/conta.cpp) com respostas prontas no formato do Supabase. Nao usa a rede.
#include "../core/conta.hpp"
#include "../core/mmcore.hpp"
#include <iostream>
#include <vector>
using namespace mm;
static int pass = 0, fail = 0;
#define CHECK(c, m) do { if (c) { ++pass; } else { ++fail; std::cout << "  FALHOU (" << __LINE__ << "): " << m << "\n"; } } while (0)

static std::string session(const std::string& refresh, const std::string& id = "u1") {
    return "{\"access_token\":\"acc-" + refresh + "\",\"expires_in\":3600,\"refresh_token\":\"" + refresh + "\",\"user\":{\"id\":\"" + id + "\",\"email\":\"ana@exemplo.com\"}}";
}
static HttpRes err(int st, const std::string& code) { return {st, "{\"code\":" + std::to_string(st) + ",\"error_code\":\"" + code + "\",\"msg\":\"x\"}"}; }

// servidor de mentira: responde pela rota e anota os pedidos
struct Fake {
    std::map<std::string, std::vector<HttpRes>> routes;   // "METODO /rota" (sem ?...) -> respostas na ordem; a ultima se repete
    std::vector<HttpReq> log; std::vector<Account> saved; int64_t t = 1000; Cloud c;
    Fake() {
        c.key = "chave"; c.clock = [this] { return t; }; c.save = [this](const Account& a) { saved.push_back(a); };
        c.http = [this](const HttpReq& q) { log.push_back(q); auto it = routes.find(q.method + " " + q.path.substr(0, q.path.find('?')));
            if (it == routes.end()) return HttpRes{404, "{}"};
            HttpRes r = it->second.front(); if (it->second.size() > 1) it->second.erase(it->second.begin()); return r; };
    }
    void on(const std::string& r, std::vector<HttpRes> v) { routes[r] = std::move(v); }
    int count(const std::string& path) { int n = 0; for (auto& q : log) n += q.path.find(path) != std::string::npos; return n; }
    const HttpReq* last(const std::string& path) { for (size_t k = log.size(); k--;) if (log[k].path.find(path) != std::string::npos) return &log[k]; return nullptr; }
    void login(const std::string& nick = "Ana") { on("POST /auth/v1/token", {{200, session("r1")}}); on("GET /rest/v1/profiles", {{200, nick.empty() ? "[]" : "[{\"nickname\":\"" + nick + "\",\"avatar_path\":null}]"}}); c.signIn("ana@exemplo.com", "senha1234"); }
};

int main() {
    std::cout << "== conta: texto\n";
    CHECK(jsonStr("a\"b\\c\n\x01") == "\"a\\\"b\\\\c\\n\\u0001\"", "escapes: " << jsonStr("a\"b\\c\n\x01"));
    CHECK(parseJson(jsonStr("ção \"x\"\t")).s == "ção \"x\"\t", "ida e volta");
    CHECK(validEmail("ana@exemplo.com") && validEmail("a.b+c@x.co"), "e-mails bons");
    for (auto s : {"", "ana", "ana@", "@x.com", "a@b", "a b@x.com", "a@x..com", "a@x.com.", "a@@x.com"}) CHECK(!validEmail(s), "e-mail ruim aceito: " << s);
    CHECK(validNick("Ana_99") && validNick("abc") && validNick(std::string(20, 'a')), "apelidos bons");
    for (auto s : {"", "ab", "com espaco", "a-b-c", "joão"}) CHECK(!validNick(s), "apelido ruim aceito: " << s);
    CHECK(!validNick(std::string(21, 'a')), "apelido longo aceito");
    CHECK(onlyDigits(" 1234 5678\r\n") == "12345678", "codigo colado com espacos");
    { Account a{"u1", "ana@exemplo.com", "Ana", "u1/avatar.jpg", "r\"1"}, b; CHECK(unpackAccount(packAccount(a), b) && b.id == a.id && b.email == a.email && b.nick == a.nick && b.avatar == a.avatar && b.refresh == a.refresh, "guarda e le a conta");
      CHECK(!unpackAccount("lixo", b) && !unpackAccount("{}", b), "arquivo estragado e recusado"); }

    std::cout << "== conta: erros do servidor\n";
    struct { int st; const char *code, *want; } e[] = {{400, "invalid_credentials", "bad_login"}, {400, "email_not_confirmed", "not_confirmed"}, {422, "user_already_exists", "email_taken"}, {422, "weak_password", "weak_password"},
        {422, "same_password", "same_password"}, {403, "otp_expired", "bad_code"}, {429, "over_email_send_rate_limit", "wait"}, {429, "over_request_rate_limit", "wait"}, {400, "email_address_invalid", "bad_email"},
        {400, "refresh_token_not_found", "signed_out"}, {403, "session_not_found", "signed_out"}, {403, "bad_jwt", "signed_out"}, {400, "user_banned", "blocked"}, {500, "unexpected_failure", "server"}};
    for (auto& x : e) CHECK(apiError(err(x.st, x.code)) == x.want, x.code << " -> " << apiError(err(x.st, x.code)));
    CHECK(apiError({0, ""}) == "offline", "sem internet"); CHECK(apiError({200, ""}).empty() && apiError({204, ""}).empty(), "sucesso");
    CHECK(apiError({429, "<html>"}) == "wait" && apiError({502, "<html>"}) == "server", "resposta que nao e JSON");
    CHECK(apiError({409, "{\"code\":\"23505\",\"message\":\"duplicate key value violates unique constraint \\\"profiles_nickname\\\"\"}"}) == "nick_taken", "apelido em uso");
    CHECK(apiError({400, "{\"code\":\"23514\"}"}) == "bad_nick", "apelido fora da regra");
    CHECK(apiError({401, "{\"code\":\"PGRST303\"}"}) == "signed_out", "token vencido");
    CHECK(apiError({400, "{\"code\":\"invalid_credentials\",\"message\":\"x\"}"}) == "bad_login", "formato novo do erro");

    std::cout << "== conta: criar\n";
    { Fake f; f.on("POST /auth/v1/signup", {{200, "{\"id\":\"u1\",\"identities\":[{\"id\":\"1\"}]}"}});
      CHECK(f.c.signUp("ana@exemplo.com", "senha1234", "pt").empty() && !f.c.signedIn(), "envia o codigo e ainda nao entra");
      auto q = f.last("signup"); Json j = parseJson(q->body);
      CHECK(j["email"].s == "ana@exemplo.com" && j["password"].s == "senha1234" && j["data"]["lang"].s == "pt", "corpo do pedido: " << q->body);
      CHECK(q->headers.at("apikey") == "chave" && !q->headers.count("Authorization"), "chave publica no lugar certo");
      f.on("POST /auth/v1/verify", {err(403, "otp_expired"), {200, session("r1")}}); f.on("PUT /auth/v1/user", {err(422, "same_password")}); f.on("GET /rest/v1/profiles", {{200, "[]"}});
      CHECK(f.c.confirmSignUp("ana@exemplo.com", "00000000", "senha1234") == "bad_code" && !f.c.signedIn(), "codigo errado");
      CHECK(f.c.confirmSignUp("ana@exemplo.com", "12345678", "senha1234").empty() && f.c.signedIn() && f.c.me.nick.empty(), "codigo certo entra, sem perfil ainda");
      CHECK(parseJson(f.last("verify")->body)["type"].s == "signup", "tipo do codigo"); CHECK(!f.saved.empty() && f.saved.back().refresh == "r1" && f.saved.back().email == "ana@exemplo.com", "guarda a sessao");
      CHECK(parseJson(f.last("auth/v1/user")->body)["password"].s == "senha1234", "a senha que vale e a digitada por ultimo"); }
    // outra pessoa pode ter cadastrado este e-mail antes, com a senha dela: sem trocar a senha, ninguem entra
    for (HttpRes bad : {HttpRes{0, ""}, HttpRes{500, ""}, err(429, "over_request_rate_limit"), err(422, "weak_password")}) {
      Fake f; f.on("POST /auth/v1/verify", {{200, session("r1")}}); f.on("PUT /auth/v1/user", {bad}); f.on("GET /rest/v1/profiles", {{200, "[]"}}); f.on("POST /auth/v1/logout", {{204, ""}});
      std::string e = f.c.confirmSignUp("ana@exemplo.com", "12345678", "senha1234"); bool kept = false; for (auto& a : f.saved) kept |= !a.refresh.empty();
      CHECK(e == "password_not_set" && !f.c.signedIn() && !kept, "senha nao salva (" << bad.status << "): nao entra nem guarda a sessao, veio '" << e << "'"); }
    { Fake f; f.on("POST /auth/v1/verify", {{200, session("r1")}}); f.on("PUT /auth/v1/user", {{0, ""}, {200, "{}"}}); f.on("GET /rest/v1/profiles", {{200, "[]"}}); f.on("POST /auth/v1/logout", {{204, ""}});
      CHECK(f.c.confirmSignUp("ana@exemplo.com", "12345678", "senha1234").empty() && f.c.signedIn() && f.saved.back().refresh == "r1", "a internet piscou: tenta de novo e entra");
      CHECK(f.last("logout") && f.last("logout")->path.find("scope=others") != std::string::npos, "senha trocada tira quem entrou com a antiga"); }
    { Fake f; CHECK(f.c.confirmSignUp("ana@exemplo.com", "12345678", "") == "weak_password" && f.log.empty(), "sem senha nao gasta o codigo"); }
    { Fake f; f.on("POST /auth/v1/signup", {{200, "{\"id\":\"x\",\"identities\":[]}"}}); CHECK(f.c.signUp("ana@exemplo.com", "senha1234", "pt") == "email_taken", "e-mail que ja tem conta"); }
    { Fake f; CHECK(f.c.signUp("ana", "senha1234", "pt") == "bad_email" && f.c.signUp("ana@exemplo.com", "1234567", "pt") == "weak_password" && f.log.empty(), "confere antes de usar a rede"); }
    { Fake f; CHECK(f.c.confirmSignUp("ana@exemplo.com", "1234", "senha1234") == "bad_code" && f.log.empty(), "codigo incompleto nem sai"); }

    std::cout << "== conta: entrar\n";
    { Fake f; f.login(); CHECK(f.c.signedIn() && f.c.me.nick == "Ana" && f.c.me.id == "u1", "entra e le o perfil");
      CHECK(f.last("profiles")->path.find("id=eq.u1") != std::string::npos && f.last("profiles")->headers.at("Authorization") == "Bearer acc-r1", "le so o proprio perfil"); }
    { Fake f; f.on("POST /auth/v1/token", {err(400, "invalid_credentials")}); CHECK(f.c.signIn("ana@exemplo.com", "errada12") == "bad_login" && !f.c.signedIn() && f.saved.empty(), "senha errada"); }
    { Fake f; f.on("POST /auth/v1/token", {{200, "<html>portal do wifi</html>"}}); CHECK(f.c.signIn("ana@exemplo.com", "senha1234") == "server" && !f.c.signedIn(), "pagina de login do wifi nao e sessao"); }
    { Fake f; f.on("POST /auth/v1/token", {{200, session("r1")}}); f.on("GET /rest/v1/profiles", {{0, ""}}); CHECK(f.c.signIn("ana@exemplo.com", "senha1234") == "offline" && f.c.signedIn(), "caiu a internet depois de entrar: a sessao fica"); }

    std::cout << "== conta: senha esquecida e troca\n";
    { Fake f; f.on("POST /auth/v1/recover", {{200, "{}"}}); f.on("POST /auth/v1/verify", {{200, session("r5")}}); f.on("GET /rest/v1/profiles", {{200, "[]"}}); f.on("PUT /auth/v1/user", {err(422, "same_password"), {200, "{}"}}); f.on("POST /auth/v1/logout", {{204, ""}});
      CHECK(f.c.recover("ana@exemplo.com").empty(), "pede o codigo"); CHECK(f.c.confirmRecover("ana@exemplo.com", "1234 5678").empty() && parseJson(f.last("verify")->body)["type"].s == "recovery" && parseJson(f.last("verify")->body)["token"].s == "12345678", "confirma o codigo");
      CHECK(f.c.setPassword("senha1234") == "same_password" && f.count("logout") == 0, "senha repetida"); CHECK(f.c.setPassword("outra1234").empty() && f.last("logout")->path.find("scope=others") != std::string::npos, "troca e sai dos outros PCs"); }
    { Fake f; f.on("POST /auth/v1/verify", {{200, session("r5")}}); f.on("GET /rest/v1/profiles", {{200, "[]"}}); f.on("PUT /auth/v1/user", {{0, ""}, {200, "{}"}}); f.on("POST /auth/v1/logout", {{204, ""}});
      auto kept = [&] { for (auto& a : f.saved) if (!a.refresh.empty()) return true; return false; };
      f.c.confirmRecover("ana@exemplo.com", "12345678"); CHECK(!kept(), "codigo aceito sem senha nova: nada fica guardado no PC");
      CHECK(f.c.setPassword("outra1234") == "offline" && !kept(), "senha que nao salvou tambem nao guarda"); CHECK(f.c.setPassword("outra1234").empty() && kept() && f.saved.back().refresh == "r5", "com a senha nova salva, guarda a sessao"); }
    { Fake f; f.on("POST /auth/v1/verify", {{200, session("r5")}}); f.on("GET /rest/v1/profiles", {{200, "[]"}}); f.on("POST /auth/v1/logout", {{204, ""}}); f.on("POST /auth/v1/token", {{200, session("r6")}});
      f.c.confirmRecover("ana@exemplo.com", "12345678"); f.c.signOut(); CHECK(!f.c.signedIn(), "desistir sai da conta"); f.c.signIn("ana@exemplo.com", "senha1234"); CHECK(f.saved.back().refresh == "r6", "depois disso, entrar volta a guardar"); }
    { Fake f; f.login(); f.on("PUT /auth/v1/user", {{200, "{}"}}); f.on("POST /auth/v1/logout", {{500, ""}}); CHECK(f.c.setPassword("outra1234") == "others_still_in" && f.c.signedIn() && f.count("logout") == 2, "avisa quando nao tirou os outros PCs"); }
    { Fake f; f.login(); f.on("POST /auth/v1/token", {err(400, "invalid_credentials")}); f.on("PUT /auth/v1/user", {{200, "{}"}});
      CHECK(f.c.changePassword("errada12", "outra1234") == "bad_login" && f.count("auth/v1/user") == 0 && f.c.signedIn(), "senha atual errada nao troca nem sai"); }

    std::cout << "== conta: sessao guardada\n";
    { Fake f; f.c.me = {"u1", "ana@exemplo.com", "Ana", "", "r1"}; f.on("POST /auth/v1/token", {{200, session("r2")}}); f.on("GET /rest/v1/profiles", {{200, "[{\"nickname\":\"Ana2\",\"avatar_path\":\"u1/avatar.jpg\"}]"}});
      CHECK(f.c.resume().empty() && f.c.me.refresh == "r2" && f.c.me.nick == "Ana2" && f.c.me.avatar == "u1/avatar.jpg", "renova e atualiza o perfil"); CHECK(f.saved.front().refresh == "r2", "guarda o token novo antes de qualquer outra coisa"); }
    { Fake f; f.c.me = {"u1", "ana@exemplo.com", "Ana", "", "r1"}; f.on("POST /auth/v1/token", {{0, ""}}); CHECK(f.c.resume() == "offline" && f.c.signedIn() && f.c.me.nick == "Ana" && f.saved.empty(), "sem internet continua conectado"); }
    { Fake f; f.c.me = {"u1", "ana@exemplo.com", "Ana", "", "r1"}; f.on("POST /auth/v1/token", {{503, ""}}); CHECK(f.c.resume() == "server" && f.c.signedIn(), "servidor fora do ar nao desconecta"); }
    { Fake f; f.c.me = {"u1", "ana@exemplo.com", "Ana", "", "r1"}; f.on("POST /auth/v1/token", {err(400, "refresh_token_not_found")}); CHECK(f.c.resume() == "signed_out" && !f.c.signedIn() && f.saved.back().refresh.empty(), "sessao encerrada: apaga do PC"); }
    { Fake f; CHECK(f.c.resume() == "signed_out" && f.log.empty(), "sem conta nao usa a rede"); }
    { Fake f; f.login(); f.t += 3590; f.on("POST /auth/v1/token", {{200, session("r2")}}); f.on("PATCH /rest/v1/profiles", {{204, ""}}); CHECK(f.c.saveNick("Bia").empty() && f.last("profiles")->headers.at("Authorization") == "Bearer acc-r2", "renova o token perto de vencer"); }
    { Fake f; f.login(); f.on("POST /auth/v1/token", {{200, session("r2")}}); f.on("PATCH /rest/v1/profiles", {{401, "{\"code\":\"PGRST303\"}"}, {204, ""}}); CHECK(f.c.saveNick("Bia").empty() && f.c.me.refresh == "r2", "token recusado: renova e tenta mais uma vez"); }

    std::cout << "== conta: perfil\n";
    { Fake f; f.login(""); f.on("POST /rest/v1/profiles", {{409, "{\"code\":\"23505\",\"message\":\"profiles_nickname\"}"}, {201, ""}});
      CHECK(f.c.saveNick("a b") == "bad_nick" && f.c.saveNick("Ana") == "nick_taken" && f.c.me.nick.empty(), "apelido ruim ou em uso"); CHECK(f.c.saveNick("Ana9").empty() && f.c.me.nick == "Ana9" && f.saved.back().nick == "Ana9", "cria o perfil"); }
    { Fake f; f.login(""); f.on("POST /rest/v1/profiles", {{409, "{\"code\":\"23505\",\"message\":\"duplicate key value violates unique constraint \\\"profiles_pkey\\\"\"}"}}); f.on("PATCH /rest/v1/profiles", {{204, ""}});
      CHECK(f.c.saveNick("Ana9").empty() && f.c.me.nick == "Ana9", "perfil ja criado em outro PC: so atualiza"); }
    { Fake f; f.login(); f.on("POST /storage/v1/object/avatars/u1/avatar.jpg", {{200, "{}"}}); f.on("PATCH /rest/v1/profiles", {{204, ""}});
      CHECK(f.c.savePhoto(std::string(PHOTO_MAX + 1, 'x')) == "photo_too_big" && f.count("storage") == 0, "foto grande nem sai");
      CHECK(f.c.savePhoto("jpeg").empty() && f.c.me.avatar == "u1/avatar.jpg", "envia a foto"); auto q = f.last("storage"); CHECK(q->body == "jpeg" && q->headers.at("Content-Type") == "image/jpeg" && q->headers.at("x-upsert") == "true", "troca a foto antiga"); }
    { Fake f; f.login(); f.c.me.avatar = "u1/avatar.jpg"; f.on("GET /storage/v1/object/public/avatars/u1/avatar.jpg", {{200, "bytes"}}); std::string b; CHECK(f.c.fetchPhoto(b).empty() && b == "bytes" && !f.last("storage")->headers.count("Authorization"), "baixa a foto"); }

    std::cout << "== amigos\n";
    const std::string A = "00000000-0000-4000-8000-00000000000a", B = "00000000-0000-4000-8000-00000000000b", R = "/rest/v1/rpc/";
    { Fake f; f.login(); f.on("POST " + R + "my_friends", {{200, "[{\"user_id\":\"" + A + "\",\"nickname\":\"Dutch\",\"avatar_path\":\"" + A + "/avatar.jpg\",\"status\":\"accepted\",\"incoming\":false,\"online\":true,\"mode\":\"jogando\",\"in_private\":true},"
          "{\"user_id\":\"" + B + "\",\"nickname\":\"Micah\",\"avatar_path\":\"../outra/coisa\",\"status\":\"pending\",\"incoming\":true,\"online\":false,\"mode\":null,\"in_private\":false},{\"user_id\":\"x&y\",\"nickname\":\"Mau\"}]"}});
      std::vector<Person> v; CHECK(f.c.friends(v).empty() && v.size() == 2, "le a lista e descarta id estranho"); if (v.size() == 2) {
      CHECK(v[0].nick == "Dutch" && v[0].relation == "friend" && v[0].online && v[0].mode == "jogando" && v[0].inPrivate && v[0].avatar == A + "/avatar.jpg", "amigo online"); CHECK(v[1].relation == "received" && !v[1].online && v[1].avatar.empty(), "pedido recebido; foto fora do lugar e ignorada"); } }
    { Fake f; f.login(); f.on("POST " + R + "my_friends", {{0, ""}, {200, "<html>"}}); std::vector<Person> v = {{A, "Dutch"}}; CHECK(f.c.friends(v) == "offline" && v.size() == 1, "sem internet nao apaga a lista"); CHECK(f.c.friends(v) == "server" && v.size() == 1, "resposta estranha nao apaga a lista"); }
    { Fake f; f.login(); f.on("POST " + R + "search_people", {{200, "[{\"user_id\":\"" + A + "\",\"nickname\":\"Dutch\",\"avatar_path\":null,\"relation\":\"none\"}]"}, {400, "{\"code\":\"P0001\",\"message\":\"TOO_MANY_SEARCHES\"}"}});
      std::vector<Person> v; CHECK(f.c.search("du", v).empty() && v.empty() && f.count("search_people") == 0, "menos de 3 letras nao gasta pedido"); CHECK(f.c.search("dut", v).empty() && v.size() == 1 && v[0].relation == "none" && f.last("search_people")->body == "{\"prefix\":\"dut\"}", "procura pelo comeco");
      CHECK(f.c.search("dut", v) == "wait", "freio das buscas"); }
    { Fake f; f.login(); f.on("POST " + R + "request_friend", {{200, "\"pending\""}, {200, "\"accepted\""}, {400, "{\"code\":\"P0001\",\"message\":\"NICK_NOT_FOUND\"}"}, {400, "{\"code\":\"P0001\",\"message\":\"TOO_MANY_REQUESTS\"}"}}); bool now = true;
      CHECK(f.c.askFriend("Dutch", now).empty() && !now && f.last("request_friend")->body == "{\"nick\":\"Dutch\"}", "manda o pedido"); CHECK(f.c.askFriend("Dutch", now).empty() && now, "pedido cruzado ja vira amizade"); CHECK(f.c.askFriend("Dutch", now) == "no_such_nick", "apelido que nao existe"); CHECK(f.c.askFriend("Dutch", now) == "too_many", "pedidos demais"); }
    { Fake f; f.login(); f.on("PATCH /rest/v1/friendships", {{200, "[{\"status\":\"accepted\"}]"}, {200, "[]"}}); CHECK(f.c.acceptFriend(A).empty(), "aceita"); auto q = f.last("friendships"); CHECK(q->path.find("requester=eq." + A) != std::string::npos && q->path.find("addressee=eq.u1") != std::string::npos && q->body == "{\"status\":\"accepted\"}", "aceita so o pedido dessa pessoa para mim");
      CHECK(f.c.acceptFriend(A) == "gone", "pedido cancelado enquanto isso"); CHECK(f.c.acceptFriend("x&y=1") == "server" && f.count("friendships") == 2, "id estranho nao vira pedido"); }
    { Fake f; f.login(); f.on("DELETE /rest/v1/friendships", {{204, ""}}); CHECK(f.c.dropFriend(A).empty(), "recusa, cancela ou desfaz"); CHECK(f.last("friendships")->path == "/rest/v1/friendships?or=(and(requester.eq." + A + ",addressee.eq.u1),and(requester.eq.u1,addressee.eq." + A + "))", "so a amizade entre os dois"); CHECK(f.c.dropFriend("") == "server" && f.count("friendships") == 1, "sem id nao apaga nada"); }
    { Fake f; f.login(); f.on("POST " + R + "heartbeat", {{204, ""}}); CHECK(f.c.beat(true, false).empty() && f.last("heartbeat")->body == "{\"new_mode\":\"jogando\",\"is_private\":false}", "avisa que esta jogando"); f.c.beat(false, true); CHECK(f.last("heartbeat")->body == "{\"new_mode\":\"app\",\"is_private\":true}", "avisa que esta no app"); }
    { Fake f; f.login(); f.on("GET /storage/v1/object/public/avatars/" + A + "/avatar.jpg", {{200, "bytes"}}); std::string b; Person p{A, "Dutch"}; CHECK(f.c.fetchFace(p, b).empty() && b.empty() && f.count("storage") == 0, "sem foto nao pede nada"); p.avatar = A + "/avatar.jpg"; CHECK(f.c.fetchFace(p, b).empty() && b == "bytes", "foto do amigo"); }
    { Fake f; std::vector<Person> v; bool now; CHECK(f.c.friends(v) == "signed_out" && f.c.search("dut", v) == "signed_out" && f.c.askFriend("Dutch", now) == "signed_out" && f.c.beat(false, false) == "signed_out" && f.log.empty(), "sem conta nada sai do PC"); }

    std::cout << "== conta: convites\n";
    { const std::string S = "33333333-3333-3333-3333-333333333333", I = "44444444-4444-4444-4444-444444444444", RS = "/rest/v1/sessions", RI = "/rest/v1/invites", B = "22222222-2222-2222-2222-222222222222";
      auto sess = [&](const std::string& owner, const std::string& code) { return "[{\"id\":\"" + S + "\",\"owner\":\"" + owner + "\",\"code\":\"" + code + "\",\"boss\":{\"nickname\":\"Dutch\",\"avatar_path\":null},\"session_members\":[{\"user_id\":\"" + A + "\",\"profiles\":{\"nickname\":\"John\",\"avatar_path\":null}}],\"invites\":[{\"to_user\":\"" + B + "\",\"status\":\"pending\"}]}]"; };
      { Fake f; f.login(); f.on("GET " + RS, {{200, sess(A, "abcd1234")}, {200, "[]"}, {0, ""}, {200, "[{\"id\":\"" + S + "\",\"owner\":\"" + A + "\",\"code\":\"../x\"}]"}}); GameSession s;
        CHECK(f.c.session(s).empty() && s.id == S && s.owner == A && s.code == "abcd1234" && s.boss == "Dutch" && s.members.size() == 1 && s.members[0].nick == "John" && s.invited.at(B) == "pending", "le a sessao, quem esta nela e os convites mandados");
        GameSession old = s; CHECK(f.c.session(s).empty() && s.id.empty(), "sem sessao"); s = old; CHECK(f.c.session(s) == "offline" && s.id == S, "sem internet nao esquece a sessao"); CHECK(f.c.session(s) == "server" && s.id == S, "codigo fora do formato nao vai para o jogo"); }
      { Fake f; f.login(); f.on("GET " + RI, {{200, "[{\"id\":\"" + I + "\",\"from_user\":\"" + A + "\"},{\"id\":\"x\",\"from_user\":\"y\"}]"}}); std::vector<Invite> v; CHECK(f.c.invites(v).empty() && v.size() == 1 && v[0].id == I && v[0].from == A, "le os convites e descarta id estranho"); CHECK(f.last("invites")->path.find("to_user=eq.u1") != std::string::npos && f.last("invites")->path.find("status=eq.pending") != std::string::npos, "so os recebidos e sem resposta"); }
      { Fake f; f.login(); f.on("GET " + RS, {{200, "[]"}, {200, sess("u1", "abcd1234")}, {200, sess("u1", "velho123")}, {200, sess(A, "abcd1234")}}); f.on("POST " + RS, {{201, "[{\"id\":\"" + S + "\"}]"}}); f.on("PATCH " + RS, {{204, ""}}); f.on("DELETE " + RI, {{204, ""}}); f.on("POST " + RI, {{201, ""}});
        CHECK(f.c.invite(B, "abcd1234").empty() && f.last("sessions")->body == "{\"code\":\"abcd1234\"}" && f.last("invites")->body == "{\"session_id\":\"" + S + "\",\"to_user\":\"" + B + "\"}", "o primeiro convite abre a sessao com o codigo");
        int n = f.count("sessions"); CHECK(f.c.invite(B, "abcd1234").empty() && f.count("sessions") == n + 1, "com a sessao aberta e o mesmo codigo, so convida"); CHECK(f.c.invite(B, "abcd1234").empty() && f.last("sessions")->method == "PATCH" && f.last("sessions")->body == "{\"code\":\"abcd1234\"}", "o codigo mudou no PC: atualiza antes de convidar");
        n = f.count("v1/invites"); CHECK(f.c.invite(B, "abcd1234") == "not_owner" && f.count("v1/invites") == n, "quem entrou na sessao de outra pessoa nao convida"); CHECK(f.c.invite(B, "AB") == "bad_session_code" && f.c.invite("x", "abcd1234") == "server", "codigo ou pessoa fora do formato nao vira pedido"); }
      { Fake f; f.login(); f.on("POST " + R + "answer_invite", {{200, "\"novo9999\""}, {200, "null"}, {400, "{\"code\":\"P0001\",\"message\":\"INVITE_NOT_FOUND\"}"}, {400, "{\"code\":\"P0001\",\"message\":\"END_YOUR_SESSION_FIRST\"}"}, {200, "\"<x>\""}}); std::string c;
        CHECK(f.c.answerInvite(I, true, c).empty() && c == "novo9999" && f.last("answer")->body == "{\"invite\":\"" + I + "\",\"accept\":true}", "aceitar devolve o codigo"); CHECK(f.c.answerInvite(I, false, c).empty() && c.empty(), "recusar nao devolve nada"); CHECK(f.c.answerInvite(I, true, c) == "invite_gone", "convite cancelado"); CHECK(f.c.answerInvite(I, true, c) == "own_session", "tem sessao propria"); CHECK(f.c.answerInvite(I, true, c) == "server" && c.empty(), "codigo estranho nao vai para o jogo"); }
      { Fake f; f.login(); f.on("DELETE " + RS, {{204, ""}}); f.on("DELETE /rest/v1/session_members", {{204, ""}}); f.on("DELETE " + RI, {{204, ""}}); f.on("POST " + R + "kick_member", {{204, ""}});
        CHECK(f.c.endSession().empty() && f.last("sessions")->path == RS + "?owner=eq.u1", "encerra so a propria"); CHECK(f.c.leaveSession().empty() && f.last("session_members")->path == "/rest/v1/session_members?user_id=eq.u1", "sai so eu"); CHECK(f.c.uninvite(B).empty() && f.last("invites")->path == RI + "?from_user=eq.u1&to_user=eq." + B, "cancela o convite dessa pessoa"); CHECK(f.c.kick(B, "novo1234").empty() && f.last("kick")->body == "{\"member\":\"" + B + "\",\"new_code\":\"novo1234\"}", "tira da sessao com codigo novo"); }
      { Fake f; GameSession s; std::vector<Invite> v; std::string c; CHECK(f.c.session(s) == "signed_out" && f.c.invites(v) == "signed_out" && f.c.invite(B, "abcd1234") == "signed_out" && f.c.answerInvite(I, true, c) == "signed_out" && f.log.empty(), "sem conta nada sai do PC"); } }

    std::cout << "== conta: sair e apagar\n";
    { Fake f; f.login(); f.on("POST /auth/v1/logout", {{0, ""}}); f.c.signOut(); CHECK(!f.c.signedIn() && f.c.me.email.empty() && f.saved.back().refresh.empty() && f.last("logout")->path.find("scope=local") != std::string::npos, "sai mesmo sem internet"); }
    { Fake f; f.login(); f.on("DELETE /storage/v1/object/avatars", {{200, "[]"}}); f.on("POST /rest/v1/rpc/delete_my_account", {{204, ""}});
      f.on("POST /auth/v1/token", {err(400, "invalid_credentials"), {200, session("r3")}}); CHECK(f.c.deleteAccount("errada12") == "bad_login" && f.count("delete_my_account") == 0 && f.c.signedIn(), "senha errada nao apaga nada");
      CHECK(f.c.deleteAccount("senha1234").empty() && !f.c.signedIn() && f.count("delete_my_account") == 1, "apaga a conta"); CHECK(f.last("object/avatars")->body.find("u1/avatar.jpg") != std::string::npos && f.last("object/avatars")->body.find("u1/avatar.png") != std::string::npos, "a foto vai junto"); }
    { Fake f; f.login(); f.on("DELETE /storage/v1/object/avatars", {{500, ""}}); f.on("POST /rest/v1/rpc/delete_my_account", {{204, ""}}); CHECK(f.c.deleteAccount("senha1234") == "server" && f.c.signedIn() && f.count("delete_my_account") == 0, "se a foto nao sair, a conta fica"); }

    std::cout << "\nconta: " << pass << " ok, " << fail << " falha(s)\n"; return fail ? 1 : 0;
}
