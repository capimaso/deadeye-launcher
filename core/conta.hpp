// Conta do DeadEye Launcher no Supabase: criar, confirmar, entrar, perfil e foto.
// Portatil e sem rede propria: quem envia os pedidos e a funcao "http" (WinHTTP no app, respostas prontas nos testes).
// As funcoes devolvem "" quando deu certo ou um codigo curto de erro, que a janela traduz:
//   offline, server, wait, bad_email, email_taken, bad_login, not_confirmed, weak_password, same_password, bad_code,
//   bad_nick, nick_taken, signed_out, blocked, photo_too_big, no_such_nick, too_many (pedidos sem resposta), gone (o pedido nao existe mais)
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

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

struct Person { std::string id, nick, avatar, relation, mode; bool online = false, inPrivate = false; };   // relation: none, sent, received, friend

struct Invite { std::string id, from; };            // convite recebido e sem resposta; "from" e sempre um amigo
struct GameSession { std::string id, owner, code, boss; std::vector<Person> members; std::map<std::string, std::string> invited; };   // sessao em que estou (minha ou de um amigo); id vazio = nenhuma. invited: quem -> pending ou declined
bool validCode(const std::string& s);              // codigo de sessao: 4 a 32 letras minusculas ou numeros

const size_t FIND_MIN = 3, PASS_MIN = 8, CODE_LEN = 8, PHOTO_MAX = 512 * 1024;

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
    // amigos: a lista traz os amigos e os pedidos em aberto. Com erro, "out" fica como estava
    std::string friends(std::vector<Person>& out);
    std::string search(const std::string& prefix, std::vector<Person>& out);   // apelidos que comecam com o texto
    std::string askFriend(const std::string& nick, bool& accepted);            // accepted = a pessoa ja tinha pedido: viraram amigos
    std::string acceptFriend(const std::string& id);
    std::string dropFriend(const std::string& id);                             // recusa, cancela ou desfaz
    std::string beat(bool playing, bool inPrivate);                            // "estou aqui": os amigos veem por 150 s
    std::string fetchFace(const Person& p, std::string& jpeg);
    // sessao privada com convite. O codigo so vai para o servidor quando o dono convida alguem
    std::string session(GameSession& out);
    std::string invites(std::vector<Invite>& out);
    std::string invite(const std::string& friendId, const std::string& code);   // abre a sessao no primeiro convite
    std::string uninvite(const std::string& friendId);
    std::string answerInvite(const std::string& id, bool accept, std::string& code);
    std::string setCode(const std::string& code);
    std::string kick(const std::string& id, const std::string& newCode);
    std::string endSession();                      // a minha
    std::string leaveSession();                    // a de um amigo; o codigo dela muda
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
    std::string people(const HttpRes& r, std::vector<Person>& out);
    std::string verify(const std::string& type, const std::string& email, const std::string& code);
    void forget();
    void changed() { if (save && !hold) save(me); }
};
}  // namespace mm
