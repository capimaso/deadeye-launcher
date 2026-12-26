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
        {"email_address_invalid", "bad_email"}, {"user_banned", "blocked"}, {"23505", "nick_taken"}, {"23514", "bad_nick"}, {"NICK_NOT_FOUND", "no_such_nick"}, {"TOO_MANY_REQUESTS", "too_many"}, {"TOO_MANY_SEARCHES", "wait"},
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
