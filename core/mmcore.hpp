// Nucleo do gerenciador de mods do RDR2 (portatil: Windows/MinGW e Linux para testes).
// Tudo aqui e operacao de arquivo com std::filesystem + leitura de ZIP pelo miniz.
// Nada de pacote baixado e executado: analise = ler nomes, tamanhos e alguns bytes.
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mm {
namespace fs = std::filesystem;

std::string u8(const fs::path& p);            // caminho -> UTF-8
fs::path P(const std::string& utf8);          // UTF-8 -> caminho
std::string lower(std::string s);             // minusculas ASCII
std::string relKey(const std::string& rel);   // chave de comparacao (minusculas, '/')

// ------------------------------------------------------------------ ganchos
// Os testes usam para simular falhas; a janela usa para ver se o jogo esta aberto.
struct Hooks {
    std::function<bool()> gameRunning;                                   // true = RDR2 aberto
    std::function<void(const std::string& stage, const std::string& rel)> step;  // pode lancar
    std::function<uint64_t(const fs::path&)> freeSpace;                  // bytes livres
    // roda uma ferramenta de arquivo (7z.exe / tar.exe / bsdtar) e devolve a saida
    std::function<int(const std::vector<std::string>& argv, std::string& out)> run;
    std::vector<std::vector<std::string>> archiveTools;   // {"7z"} ou {"tar"} com caminho do exe
};
extern Hooks H;
struct Interrupted { std::string where; };   // lancado pelo gancho para simular queda de energia

// ------------------------------------------------------------------ hash
std::string hashFile(const fs::path& p);      // FNV-1a 64 (arquivos grandes: tamanho+inicio+fim)

// ------------------------------------------------------------------ pasta do jogo
bool isGameRoot(const fs::path& p, std::string* why = nullptr);
std::string instIdFor(const fs::path& game);
std::string gameStamp(const fs::path& game);  // tamanho:data do RDR2.exe (detecta atualizacao)
struct Sources {
    std::vector<fs::path> steamRoots;         // pastas do Steam (do registro)
    std::vector<fs::path> epicManifestDirs;   // ...\Epic\EpicGamesLauncher\Data\Manifests
    std::vector<fs::path> registered;         // InstallFolder do Rockstar Launcher etc.
    std::vector<fs::path> common;             // locais comuns em cada disco
    fs::path rockstar;                        // pasta do Rockstar Games Launcher (do registro)
};
struct Found { fs::path path; std::string source; };
std::vector<Found> discover(const Sources& s);
struct Launch { std::string store, url; fs::path launcher; std::string args; };   // abre o endereco da loja ou o launcher com args; sem os dois, o RDR2.exe da pasta
Launch launchOf(const fs::path& game, const Sources& s);   // por onde abrir o jogo desta pasta
fs::path canonicalDir(const fs::path& p);

// ------------------------------------------------------------------ pastas do app
struct Layout {
    fs::path app;        // %LOCALAPPDATA%\DeadEyeLauncher
    fs::path inbox;      // ...\Mods  (do jogador)
    fs::path lib;        // ...\biblioteca (cache da analise)
    fs::path inst;       // ...\dados\<id da instalacao>
    fs::path game;
    bool init(const fs::path& appRoot, std::string* err = nullptr);
    void bind(const fs::path& game);
    fs::path packages() const { return inst / "pacotes"; }
    fs::path staging() const { return inst / "preparo"; }
    fs::path disabled() const { return inst / "desligados"; }
    fs::path settings() const { return inst / "configuracoes"; }
    fs::path backups() const { return inst / "backups"; }
    fs::path snapshot() const { return inst / "restauracao"; }
    fs::path journal() const { return inst / "operacao.txt"; }
};
// Pasta de dados dentro de base (%LOCALAPPDATA%). Se so existir a do nome antigo (RDR2ModManager), muda o nome dela.
// Se nao der para mudar (arquivo em uso, sem permissao), devolve a antiga, intacta, e explica em why: tenta de novo na proxima vez.
fs::path appDataRoot(const fs::path& base, std::string* why = nullptr);
bool loadConfig(const fs::path& appRoot, fs::path& game);
bool saveConfig(const fs::path& appRoot, const fs::path& game);

// ------------------------------------------------------------------ mods do launcher (catalogo)
// Quem e dono de cada arquivo instalado pelo INSTALAR.bat, a partir dos zips em "arquivos".
struct Curated {
    std::map<std::string, std::string> files;   // nome na raiz (minusculo) -> mod
    std::map<std::string, std::string> dirs;    // pasta na raiz -> mod
    std::map<std::string, std::string> lml;     // pasta dentro de lml -> mod
    std::set<std::string> stems;                // nomes de .asi/.dll do catalogo (para .log/.ini/.off)
    int zips = 0;
    void build(const fs::path& arquivos);
    std::string owner(const std::string& rel) const;   // "" = nao e do catalogo
};

// ------------------------------------------------------------------ pacotes
enum class St { Ready, MissingDep, Conflict, Review, Unsupported, Installed, Off, Update, Waiting };
const char* stName(St s);
struct PFile { std::string src, dst; uint64_t size = 0; };
struct Variant { std::string label; std::vector<PFile> files; std::set<std::string> deps; };
struct Package {
    std::vector<fs::path> sources;   // 1 arquivo, 1 pasta ou .asi solto + companheiros
    std::string srcName;             // nome na Pasta de mods
    std::string format;              // zip, 7z, rar, pasta, asi
    std::string fingerprint, lineage, name, version, kind;
    std::vector<Variant> variants;   // >1 = o jogador escolhe uma
    std::vector<std::string> ignored;
    std::string error;               // pacote recusado / formato sem suporte
    std::string id() const { return "m_" + fingerprint.substr(0, 12); }
};
std::vector<std::vector<fs::path>> inboxGroups(const fs::path& inbox);
// Pasta de mods: so analisa o que parou de mudar (download/copia terminou).
struct InboxScan {
    std::map<std::string, std::string> last;   // assinatura vista na varredura anterior
    // devolve os grupos prontos; 'pending' = ainda tem algo sendo copiado (varrer de novo logo)
    std::vector<std::vector<fs::path>> scan(const fs::path& inbox, bool& pending, int64_t settleSeconds = 2);
};
Package analyze(const std::vector<fs::path>& sources);
std::vector<std::string> peImports(const fs::path& file);

// ------------------------------------------------------------------ estado da instalacao
struct FileRec { std::string rel; uint64_t size = 0; std::string hash; };
struct ModRec {
    std::string id, name, version, fingerprint, lineage, srcName, variant, kind;
    bool on = true; int order = 0;
    std::set<std::string> deps;
    std::vector<FileRec> files;
};
struct State {
    std::string mode = "normal";     // normal | guardado
    std::string game, gameStamp, savedAt;
    std::vector<ModRec> mods;
    int nextOrder = 1;
    ModRec* find(const std::string& id);
    const ModRec* ownerOf(const std::string& relKeyStr) const;
};
bool loadState(const Layout& L, State& s);
bool saveState(const Layout& L, const State& s);

struct Eval { St st = St::Review; std::string reason; std::vector<std::string> plan; const ModRec* installed = nullptr; };
Eval evaluate(const Package& p, int variant, const Layout& L, const State& s, const Curated& c);

struct Result { bool ok = false; std::string msg; std::vector<std::string> lines; };
// "Adicionar mods": copia para a Pasta de mods o pacote escolhido, o .asi com os arquivos dele ou a pasta do install.xml. "added" = o que ficou la.
Result addMod(const fs::path& chosen, const fs::path& inbox, std::vector<fs::path>& added);
Result install(Layout& L, State& s, const Package& p, int variant, const Curated& c);
Result setEnabled(Layout& L, State& s, const std::string& id, bool on);
Result uninstall(Layout& L, State& s, const std::string& id, bool deleteSettings);

// ------------------------------------------------------------------ remover tudo
struct Inventory {
    struct Item { std::string rel; std::string owner; bool dir = false; uint64_t size = 0; };
    std::vector<Item> items;          // arquivos gerenciados dentro do jogo
    std::vector<std::string> unmanaged;  // ficam (nao sao do gerenciador)
    int curatedFiles = 0, importedFiles = 0, offMods = 0;
    std::set<std::string> owners;
    uint64_t bytes = 0;
};
Inventory inventory(const Layout& L, const State& s, const Curated& c);
std::vector<std::string> onlineBlockers(const fs::path& game);   // o que ainda carrega mods e impede a sessao do Online (nomes na raiz do jogo)
Result saveAndRemove(Layout& L, State& s, const Curated& c);     // guarda tambem os mods instalados fora do app
Result saveLeftovers(Layout& L, State& s, const Curated& c);     // ja guardado, mas sobraram mods no jogo: junta tudo em uma copia so
struct RestoreCheck { bool ok = false; bool gameChanged = false; std::vector<std::string> conflicts; std::string error; int files = 0; };
RestoreCheck checkRestore(const Layout& L, const State& s);
Result restore(Layout& L, State& s, bool acceptGameChange);
Result removeForever(Layout& L, State& s, const Curated& c);
Result recover(Layout& L, State& s);      // termina ou desfaz uma operacao interrompida
std::vector<std::string> leftovers(const Layout& L, const State& s, const Curated& c);
bool hasSnapshot(const Layout& L);
}  // namespace mm

// ------------------------------------------------------------------ extras: copia pirata e precos
namespace mm {
struct PirateInfo { bool pirate = false; std::vector<std::string> markers; };
PirateInfo detectPirate(const fs::path& game);   // so arquivos tipicos de crack/emulador na raiz do jogo

// JSON minimo (so leitura) para as respostas das lojas
struct Json {
    enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
    bool b = false; double n = 0; std::string s;
    std::vector<Json> a; std::vector<std::pair<std::string, Json>> o;
    const Json& operator[](const std::string& k) const;
    const Json& operator[](size_t i) const;
    std::string str() const;   // texto ou numero como texto
    double num() const;        // numero ou texto numerico
};
Json parseJson(const std::string& text, bool* ok = nullptr);
struct Price { std::string store, price, regular, link; int discount = 0; double value = 0; std::string currency; };
bool parseSteamPrice(const std::string& json, const std::string& appid, Price& out);
std::map<std::string, std::string> parseStores(const std::string& json);           // storeID -> nome
std::string parseCheapSharkGameId(const std::string& json);
std::vector<Price> parseCheapSharkDeals(const std::string& json, const std::map<std::string, std::string>& stores, std::string* lowestEver);
}  // namespace mm
