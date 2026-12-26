#include "conta.hpp"
#include "mmcore.hpp"
#include <cstdio>

namespace mm {
// ------------------------------------------------------------------ texto
std::string jsonStr(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t";
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    return o + "\"";
}
bool validEmail(const std::string& s) {   // so o basico: quem confirma de verdade e o codigo
    size_t at = s.find('@'); if (at == std::string::npos || at == 0 || s.find('@', at + 1) != std::string::npos || s.size() > 254) return false;
    for (unsigned char c : s) if (c <= 32 || c == 127) return false;
    std::string d = s.substr(at + 1); size_t dot = d.find('.');
    return dot != std::string::npos && dot > 0 && d.back() != '.' && d.find("..") == std::string::npos;
}
bool validNick(const std::string& s) {
    if (s.size() < 3 || s.size() > 20) return false;
    for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}
std::string onlyDigits(const std::string& s) { std::string o; for (char c : s) if (c >= '0' && c <= '9') o += c; return o; }

// ------------------------------------------------------------------ erros
std::string apiError(const HttpRes& r) {
    if (r.status == 0) return "offline";
    if (r.status >= 200 && r.status < 300) return "";
    Json j = parseJson(r.body); std::string c = j["error_code"].str(); if (c.empty()) c = j["code"].str();
    if (c == "P0001") c = j["message"].str();   // erro de uma funcao do banco: o texto e o codigo
    static const std::map<std::string, std::string> M = {
        {"invalid_credentials", "bad_login"}, {"email_not_confirmed", "not_confirmed"}, {"user_already_exists", "email_taken"}, {"email_exists", "email_taken"},
        {"weak_password", "weak_password"}, {"same_password", "same_password"}, {"otp_expired", "bad_code"}, {"over_email_send_rate_limit", "wait"}, {"over_request_rate_limit", "wait"},
        {"email_address_invalid", "bad_email"}, {"user_banned", "blocked"}, {"23505", "nick_taken"}, {"23514", "bad_nick"}, {"NICK_NOT_FOUND", "no_such_nick"}, {"INVITE_NOT_FOUND", "invite_gone"}, {"END_YOUR_SESSION_FIRST", "own_session"}, {"NOT_A_MEMBER", "invite_gone"}, {"NO_SESSION", "invite_gone"}, {"TOO_MANY_REQUESTS", "too_many"}, {"TOO_MANY_SEARCHES", "wait"},
        {"refresh_token_not_found", "signed_out"}, {"refresh_token_already_used", "signed_out"}, {"session_not_found", "signed_out"}, {"session_expired", "signed_out"}, {"user_not_found", "signed_out"},
        {"bad_jwt", "signed_out"}, {"no_authorization", "signed_out"}, {"PGRST301", "signed_out"}, {"PGRST302", "signed_out"}, {"PGRST303", "signed_out"}};
    auto it = M.find(c); if (it != M.end()) return it->second;
    return r.status == 429 ? "wait" : "server";
}

// ------------------------------------------------------------------ o que fica guardado
std::string packAccount(const Account& a) {
    return "{\"id\":" + jsonStr(a.id) + ",\"email\":" + jsonStr(a.email) + ",\"nick\":" + jsonStr(a.nick) + ",\"avatar\":" + jsonStr(a.avatar) + ",\"refresh\":" + jsonStr(a.refresh) + "}";
}
bool unpackAccount(const std::string& s, Account& a) {
    bool ok = false; Json j = parseJson(s, &ok); if (!ok || j["refresh"].str().empty() || j["id"].str().empty()) return false;
    a = {j["id"].str(), j["email"].str(), j["nick"].str(), j["avatar"].str(), j["refresh"].str()}; return true;
}

// ------------------------------------------------------------------ pedidos
HttpRes Cloud::send(const std::string& method, const std::string& path, const std::string& body, bool auth, std::map<std::string, std::string> h) {
    h["apikey"] = key; if (auth) h["Authorization"] = "Bearer " + access;
    if (!body.empty() && !h.count("Content-Type")) h["Content-Type"] = "application/json";
    return http({method, path, h, body});
}
HttpRes Cloud::authed(const std::string& method, const std::string& path, const std::string& body, std::map<std::string, std::string> h) {
    const HttpRes out = {401, "{\"code\":\"no_authorization\"}"};
    if (!signedIn()) return out;
    bool fresh = access.empty() || clock() > accessUntil - 60;
    auto renew = [&](HttpRes& r) { std::string e = refreshNow(); if (e.empty()) return true; r = e == "offline" ? HttpRes{} : e == "signed_out" ? out : HttpRes{503, ""}; return false; };
    HttpRes r; if (fresh && !renew(r)) return r;
    r = send(method, path, body, true, h);
    if (!fresh && apiError(r) == "signed_out") { if (!renew(r)) return r; r = send(method, path, body, true, h); }
    return r;
}
std::string Cloud::adopt(const HttpRes& r) {
    std::string e = apiError(r); if (!e.empty()) return e;
    Json j = parseJson(r.body); std::string a = j["access_token"].str(), f = j["refresh_token"].str(), id = j["user"]["id"].str();
    if (a.empty() || f.empty() || id.empty()) return "server";   // ex.: pagina de login de um wifi publico
    if (id != me.id) me = {};
    access = a; accessUntil = clock() + (int64_t)j["expires_in"].num(); me.id = id; me.refresh = f; if (!j["user"]["email"].str().empty()) me.email = j["user"]["email"].str();
    changed(); return "";   // guarda ja: o token anterior deixou de valer
}
void Cloud::forget() { hold = false; me = {}; access.clear(); accessUntil = 0; changed(); }
std::string Cloud::refreshNow() {
    if (!signedIn()) return "signed_out";
    std::string e = adopt(send("POST", "/auth/v1/token?grant_type=refresh_token", "{\"refresh_token\":" + jsonStr(me.refresh) + "}", false));
    if (e == "signed_out" || e == "blocked") forget();
    return e;
}
std::string Cloud::loadProfile() {
    HttpRes r = authed("GET", "/rest/v1/profiles?select=nickname,avatar_path&id=eq." + me.id, ""); std::string e = apiError(r); if (!e.empty()) return e;
    bool ok = false; Json j = parseJson(r.body, &ok); if (!ok || j.t != Json::Arr) return "server";
    me.nick = j[0]["nickname"].str(); me.avatar = j[0]["avatar_path"].str(); changed(); return "";
}

// ------------------------------------------------------------------ criar e entrar
std::string Cloud::signUp(const std::string& email, const std::string& pass, const std::string& lang) {
    if (!validEmail(email)) return "bad_email";
    if (pass.size() < PASS_MIN) return "weak_password";
    HttpRes r = send("POST", "/auth/v1/signup", "{\"email\":" + jsonStr(email) + ",\"password\":" + jsonStr(pass) + ",\"data\":{\"lang\":" + jsonStr(lang) + "}}", false);
    std::string e = apiError(r); if (!e.empty()) return e;
    bool ok = false; Json j = parseJson(r.body, &ok); if (!ok || j["id"].str().empty()) return "server";
    return j["identities"].t == Json::Arr && j["identities"].a.empty() ? "email_taken" : "";   // o servidor nao manda e-mail neste caso
}
std::string Cloud::resendSignUp(const std::string& email) { return apiError(send("POST", "/auth/v1/resend", "{\"type\":\"signup\",\"email\":" + jsonStr(email) + "}", false)); }
std::string Cloud::verify(const std::string& type, const std::string& email, const std::string& code) {
    std::string d = onlyDigits(code); if (d.size() != CODE_LEN) return "bad_code";
    return adopt(send("POST", "/auth/v1/verify", "{\"type\":" + jsonStr(type) + ",\"email\":" + jsonStr(email) + ",\"token\":" + jsonStr(d) + "}", false));
}
std::string Cloud::confirmSignUp(const std::string& email, const std::string& code, const std::string& pass) {
    if (pass.size() < PASS_MIN) return "weak_password";
    // O servidor guarda a senha da primeira tentativa de criar a conta, que pode ter sido de outra pessoa usando este e-mail.
    // So entra depois de gravar a senha digitada agora; ate la, nada fica salvo no PC (se o app fechar no meio, nao volta conectado).
    hold = true; std::string e = verify("signup", email, code); if (!e.empty()) { hold = false; return e; }
    std::string p = setPassword(pass); if (p == "offline" || p == "server") p = setPassword(pass);
    if (p == "same_password") p.clear();
    if (!p.empty() && p != "others_still_in") { authed("POST", "/auth/v1/logout?scope=global", ""); forget(); return "password_not_set"; }   // o codigo ja foi gasto: o caminho agora e "esqueci a senha"
    hold = false; changed(); e = loadProfile(); return e.empty() ? p : e;
}
std::string Cloud::signIn(const std::string& email, const std::string& pass) {
    if (!validEmail(email)) return "bad_email";
    std::string e = adopt(send("POST", "/auth/v1/token?grant_type=password", "{\"email\":" + jsonStr(email) + ",\"password\":" + jsonStr(pass) + "}", false));
    return e.empty() ? loadProfile() : e;
}

// ------------------------------------------------------------------ senha
std::string Cloud::recover(const std::string& email) { return validEmail(email) ? apiError(send("POST", "/auth/v1/recover", "{\"email\":" + jsonStr(email) + "}", false)) : "bad_email"; }
std::string Cloud::confirmRecover(const std::string& email, const std::string& code) {   // depois disto, so setPassword ou signOut
    hold = true; std::string e = verify("recovery", email, code); if (!e.empty()) { hold = false; return e; }
    return loadProfile();
}
std::string Cloud::setPassword(const std::string& pass) {
    if (pass.size() < PASS_MIN) return "weak_password";
    std::string e = apiError(authed("PUT", "/auth/v1/user", "{\"password\":" + jsonStr(pass) + "}"));
    if (!e.empty()) return e;
    hold = false; changed();
    for (int k = 0; k < 2; ++k) if (apiError(authed("POST", "/auth/v1/logout?scope=others", "")).empty()) return "";
    return "others_still_in";
}
std::string Cloud::changePassword(const std::string& current, const std::string& pass) {
    if (pass.size() < PASS_MIN) return "weak_password";
    std::string e = signIn(me.email, current); return e.empty() ? setPassword(pass) : e;
}

// ------------------------------------------------------------------ perfil
std::string Cloud::resume() { std::string e = refreshNow(); return e.empty() ? loadProfile() : e; }
std::string Cloud::saveNick(const std::string& nick) {
    if (!validNick(nick)) return "bad_nick";
    std::string body = "{\"nickname\":" + jsonStr(nick) + "}"; HttpRes r; bool create = me.nick.empty();
    if (create) { r = authed("POST", "/rest/v1/profiles", body, {{"Prefer", "return=minimal"}}); create = r.body.find("profiles_pkey") == std::string::npos; }   // ja existe: criado em outro PC
    if (!create) r = authed("PATCH", "/rest/v1/profiles?id=eq." + me.id, body, {{"Prefer", "return=minimal"}});
    std::string e = apiError(r); if (e.empty()) { me.nick = nick; changed(); } return e;
}
std::string Cloud::savePhoto(const std::string& jpeg) {
    if (jpeg.size() > PHOTO_MAX) return "photo_too_big";
    if (!signedIn()) return "signed_out";
    std::string path = me.id + "/avatar.jpg", e = apiError(authed("POST", "/storage/v1/object/avatars/" + path, jpeg, {{"Content-Type", "image/jpeg"}, {"x-upsert", "true"}}));
    if (e.empty()) e = apiError(authed("PATCH", "/rest/v1/profiles?id=eq." + me.id, "{\"avatar_path\":" + jsonStr(path) + "}", {{"Prefer", "return=minimal"}}));
    if (e.empty()) { me.avatar = path; changed(); } return e;
}
std::string Cloud::fetchPhoto(std::string& jpeg) {
    if (me.avatar.empty()) return "";
    HttpRes r = send("GET", "/storage/v1/object/public/avatars/" + me.avatar + "?v=" + std::to_string(clock()), "", false);
    std::string e = apiError(r); if (e.empty()) jpeg = r.body; return e;
}
std::string Cloud::setLang(const std::string& lang) { return apiError(authed("PUT", "/auth/v1/user", "{\"data\":{\"lang\":" + jsonStr(lang) + "}}")); }

// ------------------------------------------------------------------ amigos
static bool validId(const std::string& s) { if (s.size() != 36) return false; for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == '-')) return false; return true; }
std::string Cloud::people(const HttpRes& r, std::vector<Person>& out) {
    std::string e = apiError(r); if (!e.empty()) return e;
    bool ok = false; Json j = parseJson(r.body, &ok); if (!ok || j.t != Json::Arr) return "server";
    std::vector<Person> v;
    for (auto& x : j.a) {
        Person p; p.id = x["user_id"].str(); p.nick = x["nickname"].str(); if (!validId(p.id) || !validNick(p.nick)) continue;
        std::string a = x["avatar_path"].str(); if (a == p.id + "/avatar.jpg" || a == p.id + "/avatar.png") p.avatar = a;
        p.relation = x["relation"].str(); if (p.relation.empty()) p.relation = x["status"].str() == "accepted" ? "friend" : x["incoming"].b ? "received" : "sent";
        p.online = x["online"].b; p.mode = x["mode"].str(); p.inPrivate = x["in_private"].b; v.push_back(p);
    }
    out = std::move(v); return "";
}
std::string Cloud::friends(std::vector<Person>& out) { return people(authed("POST", "/rest/v1/rpc/my_friends", "{}"), out); }
std::string Cloud::search(const std::string& prefix, std::vector<Person>& out) {
    if (!signedIn()) return "signed_out";
    if (prefix.size() < FIND_MIN) { out.clear(); return ""; }
    return people(authed("POST", "/rest/v1/rpc/search_people", "{\"prefix\":" + jsonStr(prefix) + "}"), out);
}
std::string Cloud::askFriend(const std::string& nick, bool& accepted) {
    HttpRes r = authed("POST", "/rest/v1/rpc/request_friend", "{\"nick\":" + jsonStr(nick) + "}"); std::string e = apiError(r); accepted = e.empty() && r.body.find("accepted") != std::string::npos; return e;
}
std::string Cloud::acceptFriend(const std::string& id) {
    if (!validId(id)) return "server";
    HttpRes r = authed("PATCH", "/rest/v1/friendships?requester=eq." + id + "&addressee=eq." + me.id + "&select=status", "{\"status\":\"accepted\"}", {{"Prefer", "return=representation"}});
    std::string e = apiError(r); if (!e.empty()) return e; Json j = parseJson(r.body); return j.t == Json::Arr && !j.a.empty() ? "" : "gone";
}
std::string Cloud::dropFriend(const std::string& id) {
    if (!validId(id)) return "server";
    return apiError(authed("DELETE", "/rest/v1/friendships?or=(and(requester.eq." + id + ",addressee.eq." + me.id + "),and(requester.eq." + me.id + ",addressee.eq." + id + "))", ""));
}
std::string Cloud::beat(bool playing, bool inPrivate) { return apiError(authed("POST", "/rest/v1/rpc/heartbeat", std::string("{\"new_mode\":\"") + (playing ? "jogando" : "app") + "\",\"is_private\":" + (inPrivate ? "true" : "false") + "}")); }
std::string Cloud::fetchFace(const Person& p, std::string& jpeg) {
    if (p.avatar.empty()) return "";
    HttpRes r = send("GET", "/storage/v1/object/public/avatars/" + p.avatar + "?v=" + std::to_string(clock()), "", false);
    std::string e = apiError(r); if (e.empty() && r.body.size() <= PHOTO_MAX) jpeg = r.body; return e;
}

// ------------------------------------------------------------------ sessao privada com convite
bool validCode(const std::string& s) { if (s.size() < 4 || s.size() > 32) return false; for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) return false; return true; }
std::string Cloud::session(GameSession& out) {   // as regras do banco so mostram a sessao de quem esta nela
    HttpRes r = authed("GET", "/rest/v1/sessions?select=id,owner,code,boss:profiles!sessions_owner_fkey(nickname,avatar_path),session_members(user_id,profiles(nickname,avatar_path)),invites(to_user,status)", "");
    std::string e = apiError(r); if (!e.empty()) return e; bool ok = false; Json j = parseJson(r.body, &ok); if (!ok || j.t != Json::Arr) return "server";
    GameSession s; if (j.a.empty()) { out = s; return ""; }
    const Json& x = j.a[0]; s.id = x["id"].str(); s.owner = x["owner"].str(); s.code = x["code"].str(); s.boss = x["boss"]["nickname"].str(); if (!validId(s.id) || !validCode(s.code)) return "server"; if (!validNick(s.boss)) s.boss.clear();
    for (auto& m : x["session_members"].a) { Person p; p.id = m["user_id"].str(); p.nick = m["profiles"]["nickname"].str(); std::string a = m["profiles"]["avatar_path"].str(); if (a == p.id + "/avatar.jpg" || a == p.id + "/avatar.png") p.avatar = a; if (validId(p.id) && validNick(p.nick)) s.members.push_back(p); }
    for (auto& i : x["invites"].a) if (validId(i["to_user"].str())) s.invited[i["to_user"].str()] = i["status"].str();
    out = std::move(s); return "";
}
std::string Cloud::invites(std::vector<Invite>& out) {
    HttpRes r = authed("GET", "/rest/v1/invites?select=id,from_user&to_user=eq." + me.id + "&status=eq.pending&order=created_at.desc", ""); std::string e = apiError(r); if (!e.empty()) return e;
    bool ok = false; Json j = parseJson(r.body, &ok); if (!ok || j.t != Json::Arr) return "server";
    std::vector<Invite> v; for (auto& x : j.a) if (validId(x["id"].str()) && validId(x["from_user"].str())) v.push_back({x["id"].str(), x["from_user"].str()}); out = std::move(v); return "";
}
std::string Cloud::setCode(const std::string& code) { return validCode(code) ? apiError(authed("PATCH", "/rest/v1/sessions?owner=eq." + me.id, "{\"code\":" + jsonStr(code) + "}", {{"Prefer", "return=minimal"}})) : "bad_session_code"; }
std::string Cloud::invite(const std::string& id, const std::string& code) {
    if (!signedIn()) return "signed_out"; if (!validId(id)) return "server"; if (!validCode(code)) return "bad_session_code";
    GameSession s; std::string e = session(s); if (!e.empty()) return e;
    if (s.id.empty()) {
        HttpRes r = authed("POST", "/rest/v1/sessions?select=id", "{\"code\":" + jsonStr(code) + "}", {{"Prefer", "return=representation"}}); e = apiError(r); if (!e.empty()) return e == "nick_taken" ? "server" : e;
        s.id = parseJson(r.body)[0]["id"].str(); if (!validId(s.id)) return "server";
    } else if (s.owner != me.id) return "not_owner";   // codigo diferente do deste PC: nao mexe. O servidor pode ter trocado porque alguem saiu, e quem saiu conhece o antigo
    e = uninvite(id); if (!e.empty()) return e;   // um convite recusado antes ocuparia o lugar
    e = apiError(authed("POST", "/rest/v1/invites", "{\"session_id\":" + jsonStr(s.id) + ",\"to_user\":" + jsonStr(id) + "}", {{"Prefer", "return=minimal"}})); return e == "nick_taken" ? "" : e;   // convidado ao mesmo tempo por outro PC meu
}
std::string Cloud::uninvite(const std::string& id) { return validId(id) ? apiError(authed("DELETE", "/rest/v1/invites?from_user=eq." + me.id + "&to_user=eq." + id, "")) : "server"; }
std::string Cloud::answerInvite(const std::string& id, bool accept, std::string& code) {
    code.clear(); if (!signedIn()) return "signed_out"; if (!validId(id)) return "server";
    HttpRes r = authed("POST", "/rest/v1/rpc/answer_invite", "{\"invite\":" + jsonStr(id) + ",\"accept\":" + (accept ? "true" : "false") + "}"); std::string e = apiError(r); if (!e.empty() || !accept) return e;
    std::string c = parseJson(r.body).str(); if (!validCode(c)) return "server"; code = c; return "";
}
std::string Cloud::kick(const std::string& id, const std::string& newCode) { return !validId(id) ? "server" : !validCode(newCode) ? "bad_session_code" : apiError(authed("POST", "/rest/v1/rpc/kick_member", "{\"member\":" + jsonStr(id) + ",\"new_code\":" + jsonStr(newCode) + "}")); }
std::string Cloud::endSession() { return apiError(authed("DELETE", "/rest/v1/sessions?owner=eq." + me.id, "")); }
std::string Cloud::leaveSession() { return apiError(authed("DELETE", "/rest/v1/session_members?user_id=eq." + me.id, "")); }

// ------------------------------------------------------------------ sair
void Cloud::signOut() { if (signedIn()) authed("POST", "/auth/v1/logout?scope=local", ""); forget(); }
std::string Cloud::deleteAccount(const std::string& pass) {
    std::string e = signIn(me.email, pass); if (!e.empty()) return e;
    e = apiError(authed("DELETE", "/storage/v1/object/avatars", "{\"prefixes\":[" + jsonStr(me.id + "/avatar.jpg") + "," + jsonStr(me.id + "/avatar.png") + "]}"));   // o banco nao apaga o arquivo da foto
    if (e.empty()) e = apiError(authed("POST", "/rest/v1/rpc/delete_my_account", "{}"));
    if (e.empty()) forget();
    return e;
}
}  // namespace mm
