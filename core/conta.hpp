// Conta do DeadEye Launcher no Supabase: criar, confirmar, entrar, perfil e foto.
// Portatil e sem rede propria: quem envia os pedidos e a funcao "http" (WinHTTP no app, respostas prontas nos testes).
// As funcoes devolvem "" quando deu certo ou um codigo curto de erro, que a janela traduz:
//   offline, server, wait, bad_email, email_taken, bad_login, not_confirmed, weak_password, same_password, bad_code,
//   bad_nick, nick_taken, signed_out, blocked, photo_too_big
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace mm {
struct HttpReq { std::string method, path; std::map<std::string, std::string> headers; std::string body; };
struct HttpRes { int status = 0; std::string body; };   // status 0 = sem conexao
using HttpFn = std::function<HttpRes(const HttpReq&)>;

std::string jsonStr(const std::string& s);        // texto -> "texto" com escapes
bool validEmail(const std::string& s);
bool validNick(const std::string& s);             // 3 a 20 letras sem acento, numeros ou _
std::string onlyDigits(const std::string& s);     // codigo colado com espacos
std::string apiError(const HttpRes& r);

struct Account { std::string id, email, nick, avatar, refresh; };   // o que fica guardado (cifrado) no PC; a senha nunca
std::string packAccount(const Account& a);
bool unpackAccount(const std::string& s, Account& a);

const size_t PASS_MIN = 8, CODE_LEN = 8, PHOTO_MAX = 512 * 1024;

class Cloud {
public:
    HttpFn http;
    std::string key;                               // chave publica do projeto
    std::function<int64_t()> clock;                // segundos
    std::function<void(const Account&)> save;      // chamado sempre que algo guardado muda; conta vazia = apagar
    Account me;
    bool signedIn() const { return !me.refresh.empty(); }

    std::string signUp(const std::string& email, const std::string& pass, const std::string& lang);
    std::string resendSignUp(const std::string& email);
    std::string confirmSignUp(const std::string& email, const std::string& code, const std::string& pass);
    std::string signIn(const std::string& email, const std::string& pass);
    std::string recover(const std::string& email);
    std::string confirmRecover(const std::string& email, const std::string& code);
    std::string setPassword(const std::string& pass);                                  // tira a conta dos outros PCs; "others_still_in" = trocou, mas nao conseguiu tirar
    std::string changePassword(const std::string& current, const std::string& pass);
    std::string resume();                          // abertura do app: renova a sessao guardada e le o perfil
    std::string saveNick(const std::string& nick); // cria o perfil na primeira vez
    std::string savePhoto(const std::string& jpeg);
    std::string fetchPhoto(std::string& jpeg);
    std::string setLang(const std::string& lang);  // idioma dos e-mails
    void signOut();
    std::string deleteAccount(const std::string& pass);

private:
    std::string access; int64_t accessUntil = 0;
    bool hold = false;                             // entrou so com o codigo do e-mail: nada vai para o PC ate a senha ser gravada
    HttpRes send(const std::string& method, const std::string& path, const std::string& body, bool auth, std::map<std::string, std::string> extra = {});
    HttpRes authed(const std::string& method, const std::string& path, const std::string& body, std::map<std::string, std::string> extra = {});
    std::string adopt(const HttpRes& r);           // resposta com sessao -> me
    std::string refreshNow();
    std::string loadProfile();
    std::string verify(const std::string& type, const std::string& email, const std::string& code);
    void forget();
    void changed() { if (save && !hold) save(me); }
};
}  // namespace mm
