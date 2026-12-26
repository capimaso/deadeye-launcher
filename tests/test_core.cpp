// Testes do nucleo com jogo falso, pacotes inofensivos e app data isolado (nunca o jogo de verdade).
#include "../core/mmcore.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
using namespace mm;

static int pass = 0, fail = 0;
#define CHECK(c, msg) do { if (c) { ++pass; } else { ++fail; std::cout << "  FALHOU: " << msg << "  [" << #c << "] linha " << __LINE__ << "\n"; } } while (0)
static std::string FX;
static fs::path T;   // raiz temporaria

static void wr(const fs::path& p, const std::string& s) { fs::create_directories(p.parent_path()); std::ofstream f(p, std::ios::binary); f << s; }
static std::string rd(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); return ss.str(); }
static void mkGame(const fs::path& g) {
    fs::create_directories(g / "x64" / "data"); fs::create_directories(g / "12on7");
    { std::ofstream f(g / "RDR2.exe", std::ios::binary); } fs::resize_file(g / "RDR2.exe", 2u << 20);
    wr(g / "common_0.rpf", "rpf"); wr(g / "data_0.rpf", "rpf"); wr(g / "x64" / "a.rpf", "rpf"); wr(g / "bink2w64.dll", "bink");
}
static std::string envOr(const char* k, const char* d) { const char* v = std::getenv(k); return v && *v ? v : d; }
static const std::string TAR = envOr("BSDTAR", "bsdtar");
#ifdef _WIN32   // cmd.exe: aspas duplas, e um par a mais em volta da linha inteira
static const char* NULO = " 2>nul";
static std::string cmdline(const std::string& c) { return "\"" + c + "\""; }
static std::string q(const fs::path& p) { return "\"" + u8(p) + "\""; }
static int sh(const std::string& c) { return _wsystem(P(cmdline(c)).c_str()); }   // em Unicode, por causa das pastas com acento
static FILE* openCmd(const std::string& c) { return _wpopen(P(cmdline(c)).c_str(), L"rb"); }
#else
static const char* NULO = " 2>/dev/null";
static std::string q(const fs::path& p) { std::string s = p.string(), o = "'"; for (char c : s) { if (c == '\'') o += "'\\''"; else o += c; } return o + "'"; }
static int sh(const std::string& c) { return std::system(c.c_str()); }
static FILE* openCmd(const std::string& c) { return popen(c.c_str(), "r"); }
#endif
static void bat(const fs::path& g, const std::string& zip, const std::string& extra = "") {   // imita o INSTALAR.bat: tar -xf zip -C jogo
    sh(q(TAR) + " -xf " + q(FX + "/arquivos/" + zip) + " " + extra + " -C " + q(g));
}
static std::map<std::string, std::string> tree(const fs::path& d) {   // caminho -> hash (pastas com "D")
    std::map<std::string, std::string> m;
    for (auto& e : fs::recursive_directory_iterator(d)) { std::string r = fs::relative(e.path(), d).generic_string(); m[r] = e.is_directory() ? "D" : hashFile(e.path()); }
    return m;
}
static std::string diffTrees(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b) {
    std::string o; for (auto& kv : a) { auto it = b.find(kv.first); if (it == b.end()) o += " -" + kv.first; else if (it->second != kv.second) o += " ~" + kv.first; }
    for (auto& kv : b) if (!a.count(kv.first)) o += " +" + kv.first; return o;
}
static Package pkg(const std::string& name) { return analyze({fs::path(FX) / "pacotes" / name}); }
struct Env { fs::path game, app; Layout L; State s; Curated c; };
static Env env(const std::string& name, bool curated = true, fs::path appBase = {}) {
    Env e; e.game = T / name / "Jogo Ação"; e.app = (appBase.empty() ? T / name : appBase / name) / "appdata"; fs::remove_all(T / name); if (!appBase.empty()) fs::remove_all(appBase / name);
    mkGame(e.game); e.L.init(e.app); e.L.bind(e.game); loadState(e.L, e.s);
    if (curated) { bat(e.game, "1 Base.zip"); e.c.build(fs::path(FX) / "arquivos"); }
    return e;
}
static fs::path drop(Env& e, const std::string& name) {   // copia o pacote para a Pasta de mods
    fs::path src = fs::path(FX) / "pacotes" / name, dst = e.L.inbox / name;
    fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing); return dst;
}

int main(int argc, char** argv) {
    FX = argc > 1 ? argv[1] : "/tmp/mmfx";
    T = fs::temp_directory_path() / "mmtest"; fs::remove_all(T); fs::create_directories(T);
    H.run = [](const std::vector<std::string>& a, std::string& out) { std::string c; for (auto& x : a) c += q(x) + " "; c += NULO; FILE* p = openCmd(c); if (!p) return -1; char b[4096]; size_t n; out.clear(); while ((n = fread(b, 1, sizeof b, p)) > 0) out.append(b, n); return pclose(p); };
    H.archiveTools = {{TAR}};

    std::cout << "== 1. pasta do jogo\n";
    {
        fs::path a = T / "d1" / "Steam" / "steamapps" / "common" / "Red Dead Redemption 2"; mkGame(a);
        fs::path lib2 = T / "d1" / "Disco D" / "Biblioteca Steam"; fs::path b = lib2 / "steamapps" / "common" / "RDR2 Jogo"; mkGame(b);
        wr(lib2 / "steamapps" / "appmanifest_1174180.acf", "\"AppState\"\n{\n\t\"appid\"\t\t\"1174180\"\n\t\"installdir\"\t\t\"RDR2 Jogo\"\n}\n");
        std::string esc = lib2.string(); std::string e2; for (char ch : esc) { if (ch == '\\') e2 += "\\\\"; else e2 += ch; }
        wr(T / "d1" / "Steam" / "steamapps" / "libraryfolders.vdf", "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + (T / "d1" / "Steam").string() + "\"\n\t}\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + e2 + "\"\n\t}\n}\n");
        fs::path epic = T / "d1" / "Epic"; fs::path c = T / "d1" / "Epic Games" / "RedDeadRedemption2"; mkGame(c);
        std::string jsonPath; for (char ch : c.string()) { if (ch == '\\') jsonPath += ch; jsonPath += ch; }   // no JSON a barra invertida vem dobrada
        wr(epic / "x.item", "{\n \"DisplayName\": \"Red Dead Redemption 2\",\n \"InstallLocation\": \"" + jsonPath + "\"\n}");
        fs::path shortcut = T / "d1" / "Atalhos" / "Red Dead Redemption 2"; fs::create_directories(shortcut); wr(shortcut / "RDR2.lnk", "lnk");
        fs::path dl = T / "d1" / "Steam" / "steamapps" / "downloading" / "1174180"; mkGame(dl);
        Sources s1; s1.steamRoots = {T / "d1" / "Steam"};
        auto f1 = discover(s1); CHECK(f1.size() == 2, "Steam com 2 bibliotecas deveria achar 2 (achou " << f1.size() << ")");
        Sources s2; s2.epicManifestDirs = {epic}; auto f2 = discover(s2); CHECK(f2.size() == 1 && f2[0].source == "Epic Games", "Epic: 1 jogo");
        std::cout << "== Abrir o jogo\n";
        CHECK(launchOf(f2[0].path, s2).store == "Epic Games", "jogo da Epic abre pela Epic");
        { std::ofstream(epic / "ids.item") << "{\"DisplayName\":\"Red Dead Redemption 2\",\"InstallLocation\":" << "\"" << jsonPath << "\"" << ",\"AppName\":\"Heather\",\"CatalogNamespace\":\"abc123\",\"CatalogItemId\":\"def456\"}"; for (auto& e : fs::directory_iterator(epic)) if (e.path().filename() != "ids.item") fs::remove(e.path());
          CHECK(launchOf(c, s2).url == "com.epicgames.launcher://apps/abc123%3Adef456%3AHeather?action=launch&silent=true", "endereço da Epic com os três códigos");
          std::ofstream(epic / "ids.item") << "{\"InstallLocation\":" << "\"" << jsonPath << "\"" << ",\"AppName\":\"Heather\",\"CatalogNamespace\":\"a b&c\",\"CatalogItemId\":\"x\"}"; CHECK(launchOf(c, s2).url == "com.epicgames.launcher://apps/Heather?action=launch&silent=true", "código estranho não entra no endereço"); }
        { CHECK(launchOf(b, Sources{}).url == "steam://rungameid/1174180", "jogo da Steam abre pela Steam, mesmo sem achar a Steam no registro"); }
        { fs::path r = T / "d1" / "Rockstar Games" / "Red Dead Redemption 2"; mkGame(r); auto l = launchOf(r, s2); CHECK(l.store == "Rockstar Games Launcher" && l.url.empty() && l.launcher.empty() && l.args.empty(), "sem o launcher da Rockstar, o resto abre pelo RDR2.exe");
          Sources sr = s2; sr.rockstar = T / "d1" / "Launcher"; CHECK(launchOf(r, sr).launcher.empty(), "launcher da Rockstar que não existe mais não conta"); fs::create_directories(sr.rockstar); wr(sr.rockstar / "Launcher.exe", "x"); l = launchOf(r, sr);
          CHECK(l.url.empty() && l.launcher == canonicalDir(sr.rockstar) / "Launcher.exe" && l.args == "-minmodeApp=rdr2", "jogo da Rockstar abre pelo launcher, com o pedido que o próprio jogo faz: " << l.args);
          CHECK(launchOf(b, sr).launcher.empty() && launchOf(c, sr).launcher.empty(), "Steam e Epic continuam pela própria loja");
          fs::path k = T / "d1" / "Copia" / "common" / "Red Dead Redemption 2"; mkGame(k); CHECK(launchOf(k, s1).url.empty(), "pasta common sem o registro da Steam não conta como Steam"); }
        Sources s3; s3.registered = {a, fs::path(a.string() + "/"), a / ".." / "Red Dead Redemption 2"}; s3.common = {shortcut, dl, T / "nao existe"};
        auto f3 = discover(s3); CHECK(f3.size() == 1, "caminhos duplicados viram 1; atalho e download não contam (achou " << f3.size() << ")");
        Sources s4; s4.common = {T / "vazio"}; CHECK(discover(s4).empty(), "sem jogo: lista vazia");
        std::string why; CHECK(!isGameRoot(shortcut, &why) && why.find("RDR2.exe") != std::string::npos, "pasta só com atalho é recusada");
        CHECK(!isGameRoot(T / "nao existe", &why) && why.find("disco") != std::string::npos, "escolha manual inválida explica o motivo");
        fs::path app = T / "d1" / "app"; Layout L; CHECK(L.init(app), "cria app data");
        CHECK(fs::is_directory(app / "Mods"), "Pasta de mods criada");
        saveConfig(app, c); fs::path back; CHECK(loadConfig(app, back) && isGameRoot(back), "pasta salva é usada sem perguntar de novo");
        fs::path gone = T / "d1" / "DiscoQueSumiu" / "RDR2"; mkGame(gone); saveConfig(app, gone); fs::rename(T / "d1" / "DiscoQueSumiu", T / "d1" / "Desconectado");
        CHECK(loadConfig(app, back) && back == canonicalDir(gone) && !isGameRoot(back), "disco desconectado: configuração antiga preservada para tentar de novo");
        fs::rename(T / "d1" / "Desconectado", T / "d1" / "DiscoQueSumiu"); CHECK(isGameRoot(back), "disco voltou: mesma pasta funciona");
        CHECK(instIdFor(a) != instIdFor(b) && instIdFor(a) == instIdFor(fs::path(a.string() + "/")), "cada instalação tem seu id estável");
    }

    std::cout << "== 2. importação e análise\n";
    {
        Env e = env("e2");
        Package a = pkg("ModA-1234-1-0-1700000000.zip");
        CHECK(a.error.empty() && a.name == "ModA" && a.version == "1.0", "nome e versão limpos do nome do Nexus (" << a.name << " / " << a.version << ")");
        CHECK(a.variants.size() == 1 && a.variants[0].files.size() == 3, "embrulho removido, leia-me fora (" << (a.variants.empty() ? 0 : a.variants[0].files.size()) << ")");
        bool sub = false; for (auto& f : a.variants[0].files) if (f.dst == "ModAData/x.dat") sub = true; CHECK(sub, "subpasta de dados mantida");
        CHECK(a.variants[0].deps.count("asi") && !a.variants[0].deps.count("scripthook"), "dependências: só carregador de .asi");
        Package sh = pkg("ModSH.zip"); CHECK(sh.variants[0].deps.count("scripthook"), "import do ScriptHookRDR2.dll detectado no .asi (sem carregar)");
        Package h = pkg("Cool Horse.zip"); CHECK(h.name == "Cool Horse" && h.version == "2.0" && h.kind == "Mod LML", "metadados do install.xml");
        bool lmlOk = true; for (auto& f : h.variants[0].files) if (f.dst.rfind("lml/Cool Horse v2/", 0) != 0) lmlOk = false; CHECK(lmlOk, "pasta LML vai para lml\\<pasta>");
        Package pk = pkg("Pack.zip"); bool noDouble = true, has = false; for (auto& f : pk.variants[0].files) { if (f.dst.find("lml/lml") != std::string::npos) noDouble = false; if (f.dst == "lml/Other/stream/b.ytd") has = true; }
        CHECK(pk.error.empty() && noDouble && has, "nada de lml dentro de lml");
        Package v = pkg("Variants.zip"); CHECK(v.variants.size() == 2, "variantes exclusivas detectadas");
        Package bu = pkg("Bundle.zip"); CHECK(bu.variants.size() == 1 && bu.variants[0].files.size() == 3, "pacote com dois mods diferentes vira um só");
        CHECK(!pkg("Evil.zip").error.empty(), "../ recusado"); CHECK(!pkg("Abs.zip").error.empty(), "caminho com disco recusado");
        CHECK(!pkg("Reserved.zip").error.empty(), "nome reservado recusado"); CHECK(!pkg("Dup.zip").error.empty(), "nomes iguais em maiúsc./minúsc. recusados");
        CHECK(!pkg("Symlink.zip").error.empty(), "link simbólico recusado");
        Package ud = pkg("UnknownDll.zip"); CHECK(ud.error.find("DLL desconhecida") != std::string::npos, "DLL desconhecida pede revisão");
        Package in = pkg("Installer.zip"); bool ign = false; for (auto& x : in.ignored) if (x.find("setup.exe") != std::string::npos) ign = true; CHECK(in.error.empty() && ign, "instalador .exe ignorado e nunca executado");
        Package part = pkg("Partial.zip"); CHECK(evaluate(part, 0, e.L, e.s, e.c).st == St::Waiting, "download pela metade fica aguardando");
        CHECK(!pkg("Garbage.zip").error.empty(), "zip estragado recusado");
        Package rar = pkg("Fake.rar"); CHECK(!rar.error.empty(), "rar ilegível explica o motivo: " << rar.error);
        Package seven = pkg("Seven.7z"); CHECK(seven.error.empty() && seven.variants.size() == 1 && seven.variants[0].files.size() == 2, "7z lido pela ferramenta (" << seven.error << ")");
        Package fm = analyze({fs::path(FX) / "pacotes" / "FolderMod"}); CHECK(fm.error.empty() && fm.format == "pasta", "pasta extraída aceita");
        drop(e, "Loose.asi"); drop(e, "Loose.ini"); wr(e.L.inbox / "Baixando.zip.crdownload", "x"); wr(e.L.inbox / "Outro.part", "x");
        auto groups = inboxGroups(e.L.inbox); CHECK(groups.size() == 1 && groups[0].size() == 2, ".asi solto agrupado com o .ini; downloads parciais ignorados");
        Package lo = analyze(groups[0]); CHECK(lo.error.empty() && lo.variants[0].files.size() == 2, ".asi solto vira pacote");
        drop(e, "ModA-1234-1-0-1700000000.zip"); fs::copy_file(e.L.inbox / "ModA-1234-1-0-1700000000.zip", e.L.inbox / "copia renomeada.zip");
        CHECK(analyze({e.L.inbox / "copia renomeada.zip"}).fingerprint == analyze({e.L.inbox / "ModA-1234-1-0-1700000000.zip"}).fingerprint, "duplicado renomeado tem a mesma impressão digital");
        { // copia lenta com a janela aberta: uma entrada so, quando terminar
          fs::path in = T / "e2slow"; fs::remove_all(in); fs::create_directories(in);
          std::string data = rd(fs::path(FX) / "pacotes" / "Cool Horse.zip");
          wr(in / "Lento.zip", data.substr(0, data.size() / 3));
          InboxScan sc; bool pend = false; auto r1 = sc.scan(in, pend); auto r2 = sc.scan(in, pend);
          CHECK(r1.empty() && r2.empty() && pend, "arquivo recém-gravado ainda não é analisado");
          { std::ofstream f(in / "Lento.zip", std::ios::binary | std::ios::app); f << data.substr(data.size() / 3); }
          auto r3 = sc.scan(in, pend); CHECK(r3.empty() && pend, "mudou de tamanho: espera de novo");
          auto old = fs::last_write_time(in / "Lento.zip") - std::chrono::seconds(10); fs::last_write_time(in / "Lento.zip", old);
          auto r4 = sc.scan(in, pend); auto r5 = sc.scan(in, pend); auto r6 = sc.scan(in, pend);
          CHECK(r4.empty() && r5.size() == 1 && r6.size() == 1 && !pend, "parou de mudar: vira uma entrada (eventos repetidos não duplicam)");
          if (r5.size() == 1) CHECK(analyze(r5[0]).error.empty(), "e a análise do arquivo completo funciona");
          else std::cout << "    r4=" << r4.size() << " r5=" << r5.size() << " r6=" << r6.size() << " pend=" << pend << "\n"; }
        // dependencia faltando e conflitos
        Env bare = env("e2b", false);
        CHECK(evaluate(sh, 0, bare.L, bare.s, bare.c).st == St::MissingDep, "sem ScriptHook: falta dependência");
        CHECK(evaluate(v, -1, e.L, e.s, e.c).st == St::Review, "variantes sem escolha: revisão");
        bat(e.game, "6 Dynamic Seasons.zip");
        Eval ce = evaluate(pkg("Conflict.zip"), 0, e.L, e.s, e.c); CHECK(ce.st == St::Conflict && ce.reason.find("Dynamic Seasons") != std::string::npos, "conflito com mod da lista: " << ce.reason);
        wr(e.game / "ModA.asi", "manual"); CHECK(evaluate(a, 0, e.L, e.s, e.c).st == St::Conflict, "arquivo manual com o mesmo nome: conflito"); fs::remove(e.game / "ModA.asi");
        CHECK(evaluate(a, 0, e.L, e.s, e.c).st == St::Ready, "ModA pronto para instalar");
        Package bl = pkg("Bundled loader.zip"); Result rb = install(e.L, e.s, bl, 0, e.c);
        CHECK(rb.ok && rd(e.game / "dinput8.dll") == "loader", "carregador incluso não troca o existente");
    }

    std::cout << "== 3. importar > instalar > editar INI > desligar > reiniciar > ligar > desinstalar\n";
    {
        Env e = env("e3");
        fs::path z = drop(e, "ModA-1234-1-0-1700000000.zip");
        Package a = analyze({z}); Result r = install(e.L, e.s, a, 0, e.c);
        CHECK(r.ok, "instalar: " << r.msg);
        CHECK(fs::exists(e.game / "ModA.asi") && fs::exists(e.game / "ModAData" / "x.dat"), "arquivos no jogo");
        fs::remove(z); CHECK(fs::exists(e.game / "ModA.asi"), "apagar o original da Pasta de mods não desinstala");
        wr(e.game / "ModA.ini", "[ModA]\nSpeed=9\n");
        r = setEnabled(e.L, e.s, a.id(), false); CHECK(r.ok && !fs::exists(e.game / "ModA.asi") && !fs::exists(e.game / "ModAData"), "desligar tira do jogo: " << r.msg);
        CHECK(fs::exists(e.L.disabled() / a.id() / "ModA.ini"), "desligado fica guardado fora do jogo");
        State s2; loadState(e.L, s2); CHECK(s2.find(a.id()) && !s2.find(a.id())->on, "reiniciar: estado lido do disco");
        r = setEnabled(e.L, s2, a.id(), true); CHECK(r.ok && rd(e.game / "ModA.ini") == "[ModA]\nSpeed=9\n", "ligar devolve a versão e o INI editado");
        CHECK(fs::exists(e.game / "ScriptHookRDR2.dll") && fs::exists(e.game / "dinput8.dll"), "componentes compartilhados intactos");
        r = uninstall(e.L, s2, a.id(), false); CHECK(r.ok && !fs::exists(e.game / "ModA.asi") && !fs::exists(e.game / "ModA.ini"), "desinstalar: " << r.msg);
        CHECK(fs::exists(e.game / "dinput8.dll") && fs::exists(e.game / "vfs.asi"), "desinstalar não tira dependências compartilhadas");
        drop(e, "ModA-1234-1-0-1700000000.zip"); r = install(e.L, s2, analyze({e.L.inbox / "ModA-1234-1-0-1700000000.zip"}), 0, e.c);
        CHECK(r.ok && rd(e.game / "ModA.ini") == "[ModA]\nSpeed=9\n", "reinstalar mantém o INI personalizado");
        Package v = pkg("Variants.zip"); r = install(e.L, s2, v, 1, e.c);
        CHECK(r.ok && rd(e.game / "Var.ini") == "b=1\n", "instala só a variante escolhida");
        Package fm = analyze({fs::path(FX) / "pacotes" / "FolderMod"}); r = install(e.L, s2, fm, 0, e.c); CHECK(r.ok, "instalar pasta extraída");
        Package seven = pkg("Seven.7z"); r = install(e.L, s2, seven, 0, e.c); CHECK(r.ok && fs::exists(e.game / "Seven.asi"), "instalar 7z: " << r.msg);
    }

    auto scenario4 = [&](const std::string& name, fs::path appBase) {
        Env e = env(name, true, appBase);
        bat(e.game, "6 Dynamic Seasons.zip"); bat(e.game, "9 RDO Improvements.zip", "--strip-components=1 --exclude " + q("*.txt")); bat(e.game, "21 No Wanted in Blackwater.zip"); bat(e.game, "16 Masked.zip");
        fs::rename(e.game / "Masked.asi", e.game / "Masked.asi.off");   // mod da lista desligado como o bat faz
        fs::create_directories(e.game / "mods_desligados"); fs::rename(e.game / "lml" / "Red Dead Online Improvements", e.game / "mods_desligados" / "Red Dead Online Improvements");
        wr(e.game / "NoWantedInBlackwater.ini", "[General]\nEnabled=1\n[FastTravel]\nEnabled=1\n");   // config personalizada
        wr(e.game / "ScriptHookRDR2.log", "log"); wr(e.game / "NoWantedInBlackwater_travel.dat", "t");
        wr(e.game / "x64" / "data" / "startup.meta", "<xml/>\nsenha1\n");   // sessao privada
        wr(e.game / "anotacoes do jogador.txt", "não mexa"); wr(e.game / "ManualMod.asi", "manual"); wr(e.game / "lml" / "Pasta Manual" / "install.xml", "manual");
        drop(e, "ModA-1234-1-0-1700000000.zip"); drop(e, "Cool Horse.zip"); drop(e, "ModSH.zip");
        CHECK(install(e.L, e.s, analyze({e.L.inbox / "ModA-1234-1-0-1700000000.zip"}), 0, e.c).ok, "instala ModA");
        CHECK(install(e.L, e.s, analyze({e.L.inbox / "Cool Horse.zip"}), 0, e.c).ok, "instala Cool Horse");
        Package shp = analyze({e.L.inbox / "ModSH.zip"}); CHECK(install(e.L, e.s, shp, 0, e.c).ok, "instala ModSH");
        wr(e.game / "ModSH.ini", "v=7\n"); CHECK(setEnabled(e.L, e.s, shp.id(), false).ok, "ModSH desligado com INI personalizado");
        auto before = tree(e.game); auto stBefore = rd(e.L.inst / "estado.txt"); auto offBefore = tree(e.L.disabled());
        Inventory inv = inventory(e.L, e.s, e.c);
        bool sawManual = false; for (auto& u : inv.unmanaged) if (u == "ManualMod.asi") sawManual = true;
        CHECK(sawManual, "mod manual aparece como não gerenciado");
        Result r = saveAndRemove(e.L, e.s, e.c);
        CHECK(r.ok && r.msg == "Mods gerenciados removidos.", "salvar e desinstalar: " << r.msg);
        auto after = tree(e.game);
        std::set<std::string> expect = {"RDR2.exe", "common_0.rpf", "data_0.rpf", "bink2w64.dll", "x64", "x64/a.rpf", "x64/data", "x64/data/startup.meta", "12on7", "anotacoes do jogador.txt"};
        std::set<std::string> got; for (auto& kv : after) got.insert(kv.first);
        CHECK(got == expect, "só sobraram arquivos do jogo, sessão privada e itens não gerenciados:" << diffTrees(std::map<std::string, std::string>(), after));
        CHECK(after["anotacoes do jogador.txt"] == before["anotacoes do jogador.txt"], "arquivo não relacionado intacto");
        bool warn = false; for (auto& l : r.lines) if (l.find("anotacoes do jogador.txt") != std::string::npos) warn = true; CHECK(warn, "sobra desconhecida gera aviso");
        CHECK(onlineBlockers(e.game).empty(), "nada mais trava a sessão do Online");
        Result again = saveAndRemove(e.L, e.s, e.c); CHECK(!again.ok && hasSnapshot(e.L), "segundo clique não troca a cópia por uma vazia");
        Package np = analyze({e.L.inbox / "ModA-1234-1-0-1700000000.zip"});
        CHECK(!install(e.L, e.s, np, 0, e.c).ok, "instalar bloqueado com mods guardados");
        CHECK(!setEnabled(e.L, e.s, shp.id(), true).ok, "ligar bloqueado com mods guardados");
        // reinicia, tira os downloads e restaura sem internet
        State s2; loadState(e.L, s2); CHECK(s2.mode == "guardado", "modo guardado sobrevive a reiniciar");
        fs::remove_all(e.L.inbox); fs::create_directories(e.L.inbox);
        Result rr = restore(e.L, s2, false); CHECK(rr.ok, "restaurar: " << rr.msg);
        auto restored = tree(e.game);
        CHECK(restored == before, "conteúdo, nomes, configs e desligados idênticos:" << diffTrees(before, restored));
        CHECK(rd(e.L.inst / "estado.txt") == stBefore, "estado (ordem, ligado/desligado) idêntico");
        CHECK(tree(e.L.disabled()) == offBefore, "mod baixado desligado continua desligado");
        CHECK(!hasSnapshot(e.L), "cópia descartada depois de restaurar com sucesso");
        return e;
    };
    std::cout << "== 4. guardar tudo, reiniciar, restaurar offline (mesmo disco: links)\n";
    scenario4("e4", {});
    std::cout << "== 4b. idem com app data em outro disco (cópia)\n";
    scenario4("e4b", envOr("MM_OUTRO_DISCO", "/dev/shm/mmtest"));

    std::cout << "== 5. cancelar, para sempre, falhas\n";
    {
        auto prep = [&](const std::string& n) { Env e = env(n); bat(e.game, "6 Dynamic Seasons.zip"); bat(e.game, "21 No Wanted in Blackwater.zip");
            wr(e.game / "anotacoes.txt", "x"); wr(e.game / "x64" / "data" / "startup.meta", "s");
            drop(e, "ModA-1234-1-0-1700000000.zip"); install(e.L, e.s, analyze({e.L.inbox / "ModA-1234-1-0-1700000000.zip"}), 0, e.c); return e; };
        { Env e = prep("e5a"); auto b = tree(e.game); /* cancelar = nao chamar nada */ CHECK(tree(e.game) == b, "cancelar não muda nada"); }
        { Env e = prep("e5b"); CHECK(saveAndRemove(e.L, e.s, e.c).ok, "guarda");
          Result r = removeForever(e.L, e.s, e.c); CHECK(r.ok && !hasSnapshot(e.L) && e.s.mods.empty(), "para sempre com cópia existente: " << r.msg);
          CHECK(fs::exists(e.L.inbox / "ModA-1234-1-0-1700000000.zip"), "download do jogador preservado");
          CHECK(fs::exists(e.game / "anotacoes.txt") && fs::exists(e.game / "x64" / "data" / "startup.meta") && fs::exists(e.game / "RDR2.exe"), "jogo, sessão privada e arquivo do jogador intactos");
          CHECK(!checkRestore(e.L, e.s).ok, "configuração anterior não é mais oferecida");
          CHECK(!fs::exists(e.L.packages()) && !fs::exists(e.L.settings()), "cópias e configurações gerenciadas apagadas"); }
        { Env e = prep("e5n"); saveAndRemove(e.L, e.s, e.c); restore(e.L, e.s, false); saveAndRemove(e.L, e.s, e.c);
          wr(e.game / "DynamicSeasons.asi", "x"); e.c.files["dynamicseasons.asi"] = "Dynamic Seasons";
          H.step = [&](const std::string& st, const std::string&) { if (st == "apagar") throw std::runtime_error("em uso"); };
          Result r; try { r = removeForever(e.L, e.s, e.c); } catch (std::exception& ex) { r.ok = false; r.msg = ex.what(); } H.step = nullptr;
          CHECK(!r.ok && hasSnapshot(e.L), "para sempre que falha não apaga a cópia de restauração"); }
        { Env e = prep("e5c"); Result r = removeForever(e.L, e.s, e.c); CHECK(r.ok && !fs::exists(e.game / "ModA.asi") && !fs::exists(e.game / "DynamicSeasons.asi") && !fs::exists(e.game / "dinput8.dll"), "para sempre sem cópia: " << r.msg); }
        { Env e = prep("e5d"); auto b = tree(e.game); int n = 0;
          H.step = [&](const std::string& st, const std::string&) { if (st == "remover" && ++n == 3) throw std::runtime_error("arquivo em uso"); };
          Result r = saveAndRemove(e.L, e.s, e.c); H.step = nullptr;
          CHECK(!r.ok && tree(e.game) == b && e.s.mode == "normal", "arquivo travado: tudo volta como estava (" << r.msg << ")" << diffTrees(b, tree(e.game))); }
        { Env e = prep("e5e"); auto b = tree(e.game); H.freeSpace = [](const fs::path&) { return (uint64_t)0; };
          Result r = saveAndRemove(e.L, e.s, e.c); H.freeSpace = nullptr; CHECK(!r.ok && tree(e.game) == b, "sem espaço: nada removido (" << r.msg << ")"); }
        { Env e = prep("e5f"); auto b = tree(e.game); int n = 0;
          H.step = [&](const std::string& st, const std::string&) { if (st == "remover" && ++n == 4) throw Interrupted{"queda"}; };
          try { saveAndRemove(e.L, e.s, e.c); } catch (Interrupted&) {} H.step = nullptr;
          State s2; Result rc = recover(e.L, s2); CHECK(rc.ok && tree(e.game) == b && s2.mode == "normal", "queda no meio de guardar: recuperado (" << rc.msg << ")" << diffTrees(b, tree(e.game))); }
        { Env e = prep("e5g"); auto b = tree(e.game); saveAndRemove(e.L, e.s, e.c); int n = 0;
          H.step = [&](const std::string& st, const std::string&) { if (st == "restaurar" && ++n == 3) throw Interrupted{"queda"}; };
          try { restore(e.L, e.s, false); } catch (Interrupted&) {} H.step = nullptr;
          State s2; recover(e.L, s2); CHECK(s2.mode == "guardado" && hasSnapshot(e.L), "queda no meio de restaurar: cópia mantida");
          Result r = restore(e.L, s2, false); CHECK(r.ok && tree(e.game) == b, "restaurar de novo funciona" << diffTrees(b, tree(e.game))); }
        { Env e = prep("e5h"); int n = 0; auto b = tree(e.game);
          H.step = [&](const std::string& st, const std::string&) { if (st == "gravar" && ++n == 2) throw Interrupted{"queda"}; };
          try { install(e.L, e.s, pkg("Cool Horse.zip"), 0, e.c); } catch (Interrupted&) {} H.step = nullptr;
          State s2; recover(e.L, s2); CHECK(tree(e.game) == b && !s2.find(pkg("Cool Horse.zip").id()), "queda no meio de instalar: desfeito" << diffTrees(b, tree(e.game))); }
        { Env e = prep("e5i"); saveAndRemove(e.L, e.s, e.c);
          for (auto& f : fs::recursive_directory_iterator(e.L.snapshot() / "arquivos")) if (f.is_regular_file() && f.path().filename() == "ModA.ini") { fs::remove(f.path()); wr(f.path(), "estragado"); }
          RestoreCheck c = checkRestore(e.L, e.s); Result r = restore(e.L, e.s, false);
          CHECK(!c.ok && !r.ok && e.s.mode == "guardado" && hasSnapshot(e.L), "cópia danificada: não restaura e mantém a cópia (" << c.error << ")"); }
        { Env e = prep("e5j"); saveAndRemove(e.L, e.s, e.c);
          for (auto& f : fs::recursive_directory_iterator(e.L.snapshot() / "arquivos")) if (f.path().filename() == "DynamicSeasons.ini") { fs::remove(f.path()); break; }
          CHECK(!restore(e.L, e.s, false).ok, "cópia com arquivo faltando: recusa"); }
        { Env e = prep("e5k"); auto b = tree(e.game); saveAndRemove(e.L, e.s, e.c);
          fs::resize_file(e.game / "RDR2.exe", 3u << 20);   // "atualizacao" do jogo
          Result r1 = restore(e.L, e.s, false); CHECK(!r1.ok && checkRestore(e.L, e.s).gameChanged, "jogo atualizado: pede confirmação");
          Result r2 = restore(e.L, e.s, true); CHECK(r2.ok, "restaura depois de confirmar"); }
        { Env e = prep("e5l"); saveAndRemove(e.L, e.s, e.c); wr(e.game / "DynamicSeasons.asi", "outro arquivo");
          Result r = restore(e.L, e.s, false); CHECK(!r.ok && rd(e.game / "DynamicSeasons.asi") == "outro arquivo", "conflito na restauração: nada sobrescrito"); }
        { Env e = prep("e5m"); saveAndRemove(e.L, e.s, e.c); State s2; loadState(e.L, s2); Layout other; other.init(e.app); fs::path g2 = T / "e5m" / "Outra"; mkGame(g2); other.bind(g2);
          State s3; loadState(other, s3); CHECK(!restore(other, s3, false).ok, "cópia de uma instalação nunca vai para outra"); }
    }

    std::cout << "== 5b. mods instalados fora do app\n";
    {
        auto manual = [&](const std::string& n) { Env e = env(n, false); bat(e.game, "1 Base.zip"); bat(e.game, "6 Dynamic Seasons.zip"); wr(e.game / "Outro.ASI", "x"); wr(e.game / "Outro.ini", "cfg");
            wr(e.game / "lml" / "Roupa" / "install.xml", "r"); fs::create_directories(e.game / "lml" / "Vazia"); return e; };   // sem catalogo: o app nao conhece nenhum
        { Env e = manual("e5o"); auto b = tree(e.game); CHECK(onlineBlockers(e.game).size() >= 4, "acha o que trava a sessão (" << onlineBlockers(e.game).size() << ")");
          Result r = saveAndRemove(e.L, e.s, e.c); CHECK(r.ok && onlineBlockers(e.game).empty(), "guardar libera a sessão: " << r.msg); CHECK(fs::exists(e.game / "Outro.ini") && fs::exists(e.game / "RDR2.exe"), "o que não carrega mods fica");
          CHECK(restore(e.L, e.s, false).ok && tree(e.game) == b, "restaurar devolve tudo igual" << diffTrees(b, tree(e.game))); }
        { Env e = manual("e5p"); auto b = tree(e.game); saveAndRemove(e.L, e.s, e.c); Result r = removeForever(e.L, e.s, e.c);
          CHECK(r.ok && tree(e.game) == b && !hasSnapshot(e.L), "para sempre não apaga mod que o app não instalou: devolve" << diffTrees(b, tree(e.game))); }
        { Env e = manual("e5q"); auto b = tree(e.game); Result r = removeForever(e.L, e.s, e.c); CHECK(tree(e.game) == b, "para sempre sem cópia também não apaga" << diffTrees(b, tree(e.game))); }
        { Env e = env("e5r"); auto b0 = tree(e.game); CHECK(saveAndRemove(e.L, e.s, e.c).ok, "guarda a parte conhecida"); wr(e.game / "Sobra.asi", "s"); wr(e.game / "lml" / "Roupa" / "install.xml", "r");
          CHECK(!saveAndRemove(e.L, e.s, e.c).ok && onlineBlockers(e.game).size() == 2, "sobrou mod no jogo com tudo já guardado");
          Result r = saveLeftovers(e.L, e.s, e.c); CHECK(r.ok && e.s.mode == "guardado" && onlineBlockers(e.game).empty(), "guarda o que sobrou: " << r.msg);
          CHECK(restore(e.L, e.s, false).ok, "restaura as duas partes"); auto a = tree(e.game); bool all = a.count("Sobra.asi") && a.count("lml/Roupa/install.xml"); for (auto& kv : b0) all = all && a.count(kv.first) && a[kv.first] == kv.second; CHECK(all, "nada se perde ao juntar" << diffTrees(b0, a)); }
        { Env e = env("e5s"); wr(e.game / "ScriptHookRDR2.log", "velho"); saveAndRemove(e.L, e.s, e.c); wr(e.game / "ScriptHookRDR2.log", "novo");
          Result r = restore(e.L, e.s, false); CHECK(r.ok && rd(e.game / "ScriptHookRDR2.log") == "velho", "log recriado pelo jogo não impede restaurar: " << r.msg); }
        { Env e = manual("e5t"); auto b = tree(e.game); int n = 0; H.step = [&](const std::string& st, const std::string&) { if (st == "remover" && ++n == 4) throw Interrupted{"queda"}; };
          try { saveAndRemove(e.L, e.s, e.c); } catch (Interrupted&) {} H.step = nullptr; State s2; CHECK(recover(e.L, s2).ok && tree(e.game) == b, "queda no meio: tudo volta" << diffTrees(b, tree(e.game))); }
    }

    std::cout << "== 6. jogo aberto, sessão privada e bloqueios\n";
    {
        Env e = env("e6"); bat(e.game, "6 Dynamic Seasons.zip"); wr(e.game / "x64" / "data" / "startup.meta", "senha");
        auto b = tree(e.game);
        H.gameRunning = [] { return true; };
        CHECK(!saveAndRemove(e.L, e.s, e.c).ok && !removeForever(e.L, e.s, e.c).ok && !install(e.L, e.s, pkg("Cool Horse.zip"), 0, e.c).ok, "jogo aberto bloqueia tudo");
        H.gameRunning = nullptr; CHECK(tree(e.game) == b, "nada mudou com o jogo aberto");
        int calls = 0; H.gameRunning = [&] { return ++calls > 1; };   // abre o jogo no meio
        Result r = saveAndRemove(e.L, e.s, e.c); H.gameRunning = nullptr;
        CHECK(!r.ok && tree(e.game) == b, "jogo aberto antes de remover: confere de novo e desfaz (" << r.msg << ")");
        CHECK(saveAndRemove(e.L, e.s, e.c).ok && rd(e.game / "x64" / "data" / "startup.meta") == "senha", "sessão privada fica fora dos mods");
        CHECK(restore(e.L, e.s, false).ok && tree(e.game) == b, "restaurar não mexe na sessão privada");
    }

    std::cout << "== 7. cópia pirata e preços\n";
    {
        fs::path g = T / "e7" / "Jogo"; mkGame(g);
        CHECK(!detectPirate(g).pirate, "jogo normal não é marcado como pirata");
        bat(g, "1 Base.zip"); CHECK(!detectPirate(g).pirate, "mods (dinput8, ScriptHook) não contam como pirata");
        wr(g / "EMP.dll", "x"); auto pi = detectPirate(g); CHECK(pi.pirate && pi.markers[0] == "EMP.dll", "EMP.dll marca cópia pirata");
        Price sp; CHECK(parseSteamPrice("{\"1174180\":{\"success\":true,\"data\":{\"price_overview\":{\"currency\":\"BRL\",\"initial\":29990,\"final\":7497,\"discount_percent\":75,\"final_formatted\":\"R$ 74,97\"}}}}", "1174180", sp)
              && sp.price == "R$ 74,97" && sp.discount == 75 && sp.regular == "R$ 299,90", "preço da Steam lido (" << sp.price << " / " << sp.regular << ")");
        CHECK(!parseSteamPrice("{\"1174180\":{\"success\":false}}", "1174180", sp) && !parseSteamPrice("lixo", "1174180", sp), "resposta ruim da Steam não quebra");
        auto st = parseStores("[{\"storeID\":\"1\",\"storeName\":\"Steam\",\"isActive\":1},{\"storeID\":\"25\",\"storeName\":\"Epic Games Store\"}]");
        CHECK(st["25"] == "Epic Games Store", "lojas da CheapShark");
        CHECK(parseCheapSharkGameId("[{\"gameID\":\"204011\",\"steamAppID\":\"1174180\",\"cheapest\":\"14.99\"}]") == "204011", "id do jogo na CheapShark");
        std::string low; auto deals = parseCheapSharkDeals("{\"info\":{\"title\":\"Red Dead Redemption 2\"},\"cheapestPriceEver\":{\"price\":\"14.99\",\"date\":1}, \"deals\":[{\"storeID\":\"1\",\"dealID\":\"a+b=\",\"price\":\"19.79\",\"retailPrice\":\"59.99\",\"savings\":\"67.010\"},{\"storeID\":\"25\",\"dealID\":\"xyz\",\"price\":\"14.99\",\"retailPrice\":\"59.99\",\"savings\":\"75.0\"}]}", st, &low);
        CHECK(deals.size() == 2 && deals[0].store == "Epic Games Store" && deals[0].price == "US$ 14.99" && deals[1].link.find("a%2Bb%3D") != std::string::npos && low == "US$ 14.99", "ofertas ordenadas, link da CheapShark codificado");
        bool ok = true; parseJson("{\"a\":[1,2,{\"b\":\"\\u00e7\"}]}", &ok); CHECK(ok, "JSON com \\u e aninhado");
    }

    std::cout << "== 8. pasta de dados com o nome novo\n";
    {
        auto base = [&](const std::string& n) { fs::path b = T / "e8" / n; fs::create_directories(b); return b; };
        std::string why;
        { fs::path b = base("limpo"); CHECK(appDataRoot(b, &why) == b / "DeadEyeLauncher" && fs::is_empty(b) && why.empty(), "PC sem nada: usa o nome novo e não cria a antiga"); }
        {   // instalacao de verdade na pasta antiga: um mod ligado, um desligado, tudo guardado; muda o nome e restaura
            Env e = env("e8jogo"); fs::path b = base("antiga"), old = b / "RDR2ModManager", cur = b / "DeadEyeLauncher";
            e.L.init(old); e.L.bind(e.game); e.s = State(); loadState(e.L, e.s); saveConfig(old, e.game);
            drop(e, "ModA-1234-1-0-1700000000.zip"); drop(e, "ModSH.zip");
            CHECK(install(e.L, e.s, analyze({e.L.inbox / "ModA-1234-1-0-1700000000.zip"}), 0, e.c).ok, "instala ModA");
            Package p = analyze({e.L.inbox / "ModSH.zip"}); CHECK(install(e.L, e.s, p, 0, e.c).ok && setEnabled(e.L, e.s, p.id(), false).ok, "instala e desliga ModSH");
            wr(e.game / "ModA.ini", "[ModA]\nSpeed=9\n"); wr(old / "sessao-convidados.txt", "Fulano\n");
            auto before = tree(e.game); CHECK(saveAndRemove(e.L, e.s, e.c).ok, "guarda");
            auto data = tree(old);
            CHECK(appDataRoot(b, &why) == cur && why.empty() && !fs::exists(old), "a antiga vira a nova");
            CHECK(tree(cur) == data, "nada se perde na mudança:" << diffTrees(data, tree(cur)));
            fs::path g; CHECK(loadConfig(cur, g) && canonicalDir(g) == canonicalDir(e.game), "pasta do jogo continua configurada");
            Layout L; L.init(cur); L.bind(g); State s; loadState(L, s);
            CHECK(s.mode == "guardado" && hasSnapshot(L), "continua guardado"); Result r = restore(L, s, false);
            CHECK(r.ok && tree(e.game) == before, "restaura igual depois da mudança: " << r.msg << diffTrees(before, tree(e.game)));
            CHECK(setEnabled(L, s, p.id(), true).ok && fs::exists(e.game / "ModSH.asi"), "liga o mod que estava desligado");
            CHECK(appDataRoot(b, &why) == cur && fs::exists(cur / "config.txt"), "segunda abertura não muda nada");
        }
        { fs::path b = base("vazia"); wr(b / "RDR2ModManager" / "config.txt", "x"); fs::create_directories(b / "DeadEyeLauncher");
          CHECK(appDataRoot(b, &why) == b / "DeadEyeLauncher" && rd(b / "DeadEyeLauncher" / "config.txt") == "x", "nova vazia não atrapalha"); }
        { fs::path b = base("duas"); wr(b / "RDR2ModManager" / "config.txt", "velho"); wr(b / "DeadEyeLauncher" / "config.txt", "novo"); auto t0 = tree(b);
          CHECK(appDataRoot(b, &why) == b / "DeadEyeLauncher" && tree(b) == t0 && why.empty(), "com as duas, usa a nova e não toca em nenhuma"); }
        { fs::path b = base("falha"); wr(b / "RDR2ModManager" / "config.txt", "x"); wr(b / "DeadEyeLauncher", "arquivo no lugar da pasta"); auto t0 = tree(b);
          CHECK(appDataRoot(b, &why) == b / "RDR2ModManager" && !why.empty() && tree(b) == t0, "se não der para mudar, continua na antiga, intacta"); }
#ifdef _WIN32
        { fs::path b = base("em uso"); wr(b / "RDR2ModManager" / "config.txt", "x"); why.clear();
          { std::ifstream f(b / "RDR2ModManager" / "config.txt"); CHECK(appDataRoot(b, &why) == b / "RDR2ModManager" && !why.empty() && rd(b / "RDR2ModManager" / "config.txt") == "x", "arquivo em uso: continua na antiga"); }
          CHECK(appDataRoot(b, &why) == b / "DeadEyeLauncher" && rd(b / "DeadEyeLauncher" / "config.txt") == "x", "na próxima abertura, muda"); }
#endif
    }

    std::cout << "== Adicionar mods\n";
    {
        fs::path b = T / "adicionar", d = b / "Downloads", in = b / "Mods"; std::vector<fs::path> got; fs::remove_all(b); fs::create_directories(in);
        auto add = [&](const fs::path& p) { return addMod(p, in, got); }; auto src = [&] { return tree(d); };
        wr(d / "A.zip", "zip um"); wr(d / "Lamp.asi", "asi"); wr(d / "Lamp.ini", "ini"); wr(d / "Outro.ini", "nao e dele"); wr(d / "leia.pdf", "x"); auto t0 = src();
        Result r = add(d / "A.zip"); CHECK(r.ok && got.size() == 1 && rd(in / "A.zip") == "zip um", "copia o zip escolhido: " << r.msg);
        r = add(d / "Lamp.asi"); CHECK(r.ok && got.size() == 2 && fs::exists(in / "Lamp.ini") && !fs::exists(in / "Outro.ini"), "o .asi leva só o .ini dele: " << r.msg);
        CHECK(src() == t0, "os arquivos escolhidos continuam onde estavam"); auto t1 = tree(in);
        r = add(d / "A.zip"); CHECK(r.ok && tree(in) == t1 && got.size() == 1 && got[0] == in / "A.zip", "escolher o mesmo de novo não faz outra cópia");
        r = add(in / "A.zip"); CHECK(r.ok && tree(in) == t1, "arquivo que já está na Pasta de mods não é copiado");
        wr(d / "A.zip", "zip dois"); r = add(d / "A.zip"); CHECK(r.ok && rd(in / "A.zip") == "zip um" && rd(in / "A (2).zip") == "zip dois", "mesmo nome com outro conteúdo não apaga o que estava lá");
        wr(d / "Lamp.ini", "ini novo"); r = add(d / "Lamp.asi"); CHECK(r.ok && rd(in / "Lamp.ini") == "ini" && rd(in / "Lamp (2)" / "Lamp.ini") == "ini novo" && fs::exists(in / "Lamp (2)" / "Lamp.asi"), "o .asi repetido vai com o .ini dele para uma pasta: " << r.msg);
        auto t2 = tree(in); r = add(d / "leia.pdf"); CHECK(!r.ok && tree(in) == t2, "outro tipo de arquivo é recusado"); r = add(d / "sumiu.zip"); CHECK(!r.ok && tree(in) == t2, "arquivo que não existe é recusado");
        wr(d / "Cavalo" / "install.xml", "<EasyInstall/>"); wr(d / "Cavalo" / "stream" / "h.ytd", "y"); r = add(d / "Cavalo" / "install.xml"); CHECK(r.ok && rd(in / "Cavalo" / "stream" / "h.ytd") == "y" && got.size() == 1, "o install.xml leva a pasta do mod: " << r.msg);
        wr(d / "install.xml", "<EasyInstall/>"); auto t3 = tree(in); r = add(d / "install.xml"); CHECK(!r.ok && tree(in) == t3, "install.xml solto em Downloads não copia a pasta inteira");
        wr(d / "Sozinho" / "install.xml", "<EasyInstall/>"); wr(d / "Sozinho" / "fotos.7z", "x"); r = add(d / "Sozinho" / "install.xml"); CHECK(!r.ok && tree(in) == t3, "pasta com outro pacote dentro é recusada");
        H.freeSpace = [](const fs::path&) { return (uint64_t)0; }; wr(d / "B.zip", "grande"); r = add(d / "B.zip"); H.freeSpace = nullptr; CHECK(!r.ok && tree(in) == t3, "sem espaço no disco: não sobra nada"); 
    }

    std::cout << "\n" << pass << " ok, " << fail << " falha(s)\n";
    return fail ? 1 : 0;
}
