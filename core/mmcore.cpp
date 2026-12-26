// Nucleo do gerenciador de mods do RDR2. Ver mmcore.hpp.
#include "mmcore.hpp"
#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include "miniz.h"
#ifdef _WIN32
#include <windows.h>
#endif

namespace mm {
Hooks H;

// ================================================================== texto e caminhos
std::string u8(const fs::path& p) { return p.u8string(); }
fs::path P(const std::string& s) { return fs::u8path(s); }
std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; }
std::string relKey(const std::string& rel) { std::string k = lower(rel); std::replace(k.begin(), k.end(), '\\', '/'); return k; }
static bool endsWith(const std::string& s, const std::string& e) { return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0; }
static bool startsWith(const std::string& s, const std::string& b) { return s.compare(0, b.size(), b) == 0; }
static std::string extOf(const std::string& name) { auto d = name.find_last_of('.'); auto sl = name.find_last_of('/'); if (d == std::string::npos || (sl != std::string::npos && d < sl)) return ""; return lower(name.substr(d)); }
static std::string baseOf(const std::string& rel) { auto sl = rel.find_last_of('/'); return sl == std::string::npos ? rel : rel.substr(sl + 1); }
static std::string firstComp(const std::string& rel) { auto sl = rel.find('/'); return sl == std::string::npos ? rel : rel.substr(0, sl); }
static std::string clean(std::string s) { for (auto& c : s) if (c == '\t' || c == '\n' || c == '\r') c = ' '; return s; }
static std::vector<std::string> split(const std::string& s, char d) { std::vector<std::string> v; std::string cur; for (char c : s) { if (c == d) { v.push_back(cur); cur.clear(); } else cur += c; } v.push_back(cur); return v; }
static std::string nowStr() { std::time_t t = std::time(nullptr); char b[32]; std::strftime(b, sizeof b, "%Y-%m-%d %H:%M", std::localtime(&t)); return b; }
static std::string fmtSize(uint64_t b) { char s[32]; if (b >= (1ull << 30)) snprintf(s, sizeof s, "%.1f GB", b / 1073741824.0); else if (b >= (1ull << 20)) snprintf(s, sizeof s, "%.1f MB", b / 1048576.0); else snprintf(s, sizeof s, "%llu KB", (unsigned long long)((b + 1023) / 1024)); return s; }

static void step(const std::string& stage, const std::string& rel = "") { if (H.step) H.step(stage, rel); }
static bool running() { return H.gameRunning && H.gameRunning(); }
static uint64_t freeBytes(const fs::path& p) {
    if (H.freeSpace) return H.freeSpace(p);
    std::error_code ec; auto sp = fs::space(p, ec); return ec ? UINT64_MAX : sp.available;
}

static bool readText(const fs::path& p, std::string& out, size_t maxBytes = 8u << 20) {
    std::ifstream f(p, std::ios::binary); if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf(); out = ss.str(); if (out.size() > maxBytes) out.resize(maxBytes); return true;
}
// grava em .tmp e troca, para nunca deixar um arquivo de estado pela metade
static bool writeAtomic(const fs::path& p, const std::string& data) {
    std::error_code ec; fs::create_directories(p.parent_path(), ec);
    fs::path tmp = p; tmp += ".tmp";
    { std::ofstream f(tmp, std::ios::binary | std::ios::trunc); if (!f) return false; f.write(data.data(), (std::streamsize)data.size()); f.flush(); if (!f) return false; }
    fs::rename(tmp, p, ec); if (ec) { fs::remove(tmp, ec); return false; }
    return true;
}

// ================================================================== hash
std::string hashFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary); if (!f) return "";
    std::error_code ec; uint64_t size = fs::file_size(p, ec); if (ec) return "";
    uint64_t h = 1469598103934665603ull;
    std::vector<char> buf(1 << 20);
    auto feed = [&](uint64_t n) {
        while (n > 0) { size_t k = (size_t)std::min<uint64_t>(n, buf.size()); f.read(buf.data(), (std::streamsize)k); size_t got = (size_t)f.gcount(); if (!got) break;
            for (size_t i = 0; i < got; ++i) { h ^= (unsigned char)buf[i]; h *= 1099511628211ull; } n -= got; }
    };
    const uint64_t BIG = 256ull << 20, PART = 4ull << 20;
    char tag = 'f';
    if (size <= BIG) feed(size);
    else { tag = 'q'; feed(PART); f.clear(); f.seekg((std::streamoff)(size - PART)); feed(PART); }
    char out[48]; snprintf(out, sizeof out, "%c%016llx-%llx", tag, (unsigned long long)h, (unsigned long long)size); return out;
}
static std::string fnvStr(const std::string& s) { uint64_t h = 1469598103934665603ull; for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; } char o[24]; snprintf(o, sizeof o, "%016llx", (unsigned long long)h); return o; }

// ================================================================== pasta do jogo
fs::path canonicalDir(const fs::path& p) { std::error_code ec; fs::path c = fs::weakly_canonical(p, ec); if (ec) c = fs::absolute(p, ec); std::string s = u8(c.lexically_normal()); while (s.size() > 3 && (s.back() == '/' || s.back() == '\\')) s.pop_back(); return P(s); }
static std::string dirKey(const fs::path& p) { return relKey(u8(canonicalDir(p))); }

bool isGameRoot(const fs::path& p, std::string* why) {
    auto no = [&](const char* m) { if (why) *why = m; return false; };
    std::error_code ec;
    if (!fs::is_directory(p, ec)) return no("a pasta não existe ou o disco não está conectado");
    fs::path exe = p / "RDR2.exe";
    auto st = fs::symlink_status(exe, ec);
    if (ec || !fs::is_regular_file(st)) return no("não tem o RDR2.exe (só atalhos não contam)");
    if (fs::file_size(exe, ec) < (1u << 20)) return no("o RDR2.exe dessa pasta não parece o do jogo");
    std::string k = relKey(u8(p));
    if (k.find("steamapps/downloading") != std::string::npos || k.find("steamapps/temp") != std::string::npos) return no("é uma pasta de download do Steam");
    int rpf = 0;
    for (auto& e : fs::directory_iterator(p, ec)) { if (extOf(lower(u8(e.path().filename()))) == ".rpf") ++rpf; if (rpf >= 2) break; }
    bool x64 = fs::is_directory(p / "x64", ec);
    if (!x64 || rpf < 2) return no("faltam arquivos do jogo (pasta x64 e os .rpf)");
    return true;
}
std::string instIdFor(const fs::path& game) { return fnvStr(dirKey(game)); }
std::string gameStamp(const fs::path& game) {
    std::error_code ec; fs::path exe = game / "RDR2.exe";
    auto sz = fs::file_size(exe, ec); if (ec) return "";
    auto t = fs::last_write_time(exe, ec);
    return std::to_string(sz) + ":" + std::to_string((long long)t.time_since_epoch().count());
}

static std::vector<std::string> quotedValues(const std::string& text, const std::string& key) {   // "key"  "valor" (VDF/ACF)
    std::vector<std::string> out; std::string needle = "\"" + key + "\"";
    std::string lt = lower(text); size_t pos = 0;
    while ((pos = lt.find(lower(needle), pos)) != std::string::npos) {
        pos += needle.size(); size_t a = text.find('"', pos); if (a == std::string::npos) break;
        std::string v; size_t i = a + 1;
        for (; i < text.size() && text[i] != '"'; ++i) { if (text[i] == '\\' && i + 1 < text.size()) { ++i; v += text[i]; } else v += text[i]; }
        if (text.find('\n', pos) < a) continue;   // valor tem de estar na mesma linha
        out.push_back(v); pos = i;
    }
    return out;
}
static std::vector<std::string> jsonStrings(const std::string& text, const std::string& key) {   // "key": "valor"
    std::vector<std::string> out; std::string needle = "\"" + key + "\""; size_t pos = 0;
    while ((pos = text.find(needle, pos)) != std::string::npos) {
        pos += needle.size(); size_t c = text.find_first_not_of(" \t\r\n", pos); if (c == std::string::npos || text[c] != ':') continue;
        size_t a = text.find_first_not_of(" \t\r\n", c + 1); if (a == std::string::npos || text[a] != '"') continue;
        std::string v; size_t i = a + 1;
        for (; i < text.size() && text[i] != '"'; ++i) { if (text[i] == '\\' && i + 1 < text.size()) { ++i; char e = text[i]; v += (e == 'n' ? '\n' : e == 't' ? '\t' : e); } else v += text[i]; }
        out.push_back(v); pos = i;
    }
    return out;
}

static std::vector<std::string> epicItems(const Sources& s) {   // fichas da Epic que sao do Red Dead Redemption 2
    std::vector<std::string> out; std::error_code ec;
    for (auto& dir : s.epicManifestDirs) {
        if (!fs::is_directory(dir, ec)) continue;
        int n = 0;
        for (auto& e : fs::directory_iterator(dir, ec)) {
            if (++n > 500) break;
            if (lower(u8(e.path().extension())) != ".item") continue;
            std::string j; if (!readText(e.path(), j, 1 << 20)) continue;
            bool rdr = false; for (auto& v : jsonStrings(j, "DisplayName")) if (lower(v).find("red dead redemption 2") != std::string::npos) rdr = true;
            for (auto& v : jsonStrings(j, "AppName")) if (lower(v) == "heather") rdr = true;
            if (rdr) out.push_back(j);
        }
    }
    return out;
}

std::vector<Found> discover(const Sources& s) {
    std::vector<Found> cand; std::error_code ec;
    for (auto& root : s.steamRoots) {
        std::vector<fs::path> libs{root};
        std::string vdf;
        if (readText(root / "steamapps" / "libraryfolders.vdf", vdf)) for (auto& v : quotedValues(vdf, "path")) libs.push_back(P(v));
        for (auto& lib : libs) {
            std::string acf; fs::path common = lib / "steamapps" / "common";
            if (readText(lib / "steamapps" / "appmanifest_1174180.acf", acf)) for (auto& d : quotedValues(acf, "installdir")) cand.push_back({common / P(d), "Steam"});
            cand.push_back({common / "Red Dead Redemption 2", "Steam"});
        }
    }
    for (auto& j : epicItems(s)) for (auto& v : jsonStrings(j, "InstallLocation")) cand.push_back({P(v), "Epic Games"});
    for (auto& r : s.registered) cand.push_back({r, "Rockstar Games Launcher"});
    for (auto& c : s.common) cand.push_back({c, "local comum"});
    std::vector<Found> out; std::set<std::string> seen;
    for (auto& c : cand) {
        if (c.path.empty() || !isGameRoot(c.path)) continue;
        std::string k = dirKey(c.path);
        if (!seen.insert(k).second) continue;
        bool dup = false; for (auto& o : out) if (fs::equivalent(o.path, c.path, ec)) dup = true;
        if (!dup) out.push_back({canonicalDir(c.path), c.source});
    }
    return out;
}

Launch launchOf(const fs::path& game, const Sources& s) {
    const fs::path g = canonicalDir(game), apps = g.parent_path().parent_path(); std::string acf;
    if (lower(u8(g.parent_path().filename())) == "common" && readText(apps / "appmanifest_1174180.acf", acf))
        for (auto& d : quotedValues(acf, "installdir")) if (lower(d) == lower(u8(g.filename()))) return {"Steam", "steam://rungameid/1174180", {}, ""};
    for (auto& j : epicItems(s)) for (auto& v : jsonStrings(j, "InstallLocation")) if (dirKey(P(v)) == dirKey(g)) {
        auto id = [&](const char* k) { auto a = jsonStrings(j, k); std::string r = a.empty() ? "" : a[0]; for (char c : r) if (!isalnum((unsigned char)c)) return std::string(); return r; };   // vai para um endereco: so letras e numeros
        std::string ns = id("CatalogNamespace"), item = id("CatalogItemId"), name = id("AppName"); if (name.empty()) name = "Heather";
        return {"Epic Games", "com.epicgames.launcher://apps/" + (ns.empty() || item.empty() ? "" : ns + "%3A" + item + "%3A") + name + "?action=launch&silent=true", {}, ""};
    }
    std::error_code ec; const fs::path rgl = s.rockstar.empty() ? fs::path() : canonicalDir(s.rockstar) / "Launcher.exe";
    if (rgl.empty() || !fs::is_regular_file(rgl, ec)) return {"Rockstar Games Launcher", "", {}, ""};
    return {"Rockstar Games Launcher", "", rgl, "-minmodeApp=rdr2"};   // o mesmo pedido que o RDR2.exe faz ao launcher quando e aberto direto: ele pode cair nisso
}

// ================================================================== pastas do app e configuracao
fs::path appDataRoot(const fs::path& base, std::string* why) {
    const fs::path cur = base / "DeadEyeLauncher", old = base / "RDR2ModManager";
    std::error_code ec;
    if (!fs::is_directory(old, ec)) return cur;
    if (fs::is_directory(cur, ec)) {
        if (!fs::is_empty(cur, ec) || ec) return cur;   // ja tem dados com o nome novo: a antiga fica como esta
        fs::remove(cur, ec);                            // vazia: sai da frente (remove nunca apaga pasta com arquivos)
    }
    fs::rename(old, cur, ec);   // mesmo disco: ou muda tudo de uma vez ou nada
    if (!ec) return cur;
    if (why) *why = "Não consegui mudar o nome da pasta " + u8(old) + " para DeadEyeLauncher. Seus dados continuam nela e o app tenta de novo na próxima vez que abrir.";
    return old;
}
bool Layout::init(const fs::path& appRoot, std::string* err) {
    app = appRoot; inbox = app / "Mods"; lib = app / "biblioteca";
    std::error_code ec;
    for (auto& d : {app, inbox, lib}) { fs::create_directories(d, ec); if (!fs::is_directory(d)) { if (err) *err = "não consegui criar " + u8(d); return false; } }
    return true;
}
void Layout::bind(const fs::path& g) {
    game = canonicalDir(g); inst = app / "dados" / instIdFor(game);
    std::error_code ec; fs::create_directories(inst, ec);
    writeAtomic(inst / "jogo.txt", u8(game) + "\n");
}
bool loadConfig(const fs::path& appRoot, fs::path& game) {
    std::string t; if (!readText(appRoot / "config.txt", t)) return false;
    for (auto& line : split(t, '\n')) { auto f = split(line, '\t'); if (f.size() >= 2 && f[0] == "jogo") { std::string v = f[1]; if (!v.empty() && v.back() == '\r') v.pop_back(); game = P(v); return true; } }
    return false;
}
bool saveConfig(const fs::path& appRoot, const fs::path& game) { return writeAtomic(appRoot / "config.txt", "jogo\t" + u8(canonicalDir(game)) + "\n"); }

// ================================================================== ZIP (miniz) com nomes em UTF-8
static FILE* openRead(const fs::path& p) {
#ifdef _WIN32
    return _wfopen(p.c_str(), L"rb");
#else
    return fopen(p.c_str(), "rb");
#endif
}
static bool validUtf8(const std::string& s) {
    for (size_t i = 0; i < s.size();) { unsigned char c = s[i]; int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        if (n < 0 || i + n >= s.size() + (n == 0)) { if (n < 0) return false; }
        for (int k = 1; k <= n; ++k) if (i + k >= s.size() || ((unsigned char)s[i + k] >> 6) != 2) return false;
        i += n + 1; }
    return true;
}
static std::string cp437(const std::string& s) {
    static const uint16_t T[128] = {0xC7,0xFC,0xE9,0xE2,0xE4,0xE0,0xE5,0xE7,0xEA,0xEB,0xE8,0xEF,0xEE,0xEC,0xC4,0xC5,0xC9,0xE6,0xC6,0xF4,0xF6,0xF2,0xFB,0xF9,0xFF,0xD6,0xDC,0xA2,0xA3,0xA5,0x20A7,0x192,
        0xE1,0xED,0xF3,0xFA,0xF1,0xD1,0xAA,0xBA,0xBF,0x2310,0xAC,0xBD,0xBC,0xA1,0xAB,0xBB,0x2591,0x2592,0x2593,0x2502,0x2524,0x2561,0x2562,0x2556,0x2555,0x2563,0x2551,0x2557,0x255D,0x255C,0x255B,0x2510,
        0x2514,0x2534,0x252C,0x251C,0x2500,0x253C,0x255E,0x255F,0x255A,0x2554,0x2569,0x2566,0x2560,0x2550,0x256C,0x2567,0x2568,0x2564,0x2565,0x2559,0x2558,0x2552,0x2553,0x256B,0x256A,0x2518,0x250C,0x2588,0x2584,0x258C,0x2590,0x2580,
        0x3B1,0xDF,0x393,0x3C0,0x3A3,0x3C3,0xB5,0x3C4,0x3A6,0x398,0x3A9,0x3B4,0x221E,0x3C6,0x3B5,0x2229,0x2261,0xB1,0x2265,0x2264,0x2320,0x2321,0xF7,0x2248,0xB0,0x2219,0xB7,0x221A,0x207F,0xB2,0x25A0,0xA0};
    std::string o;
    for (unsigned char c : s) { uint32_t u = c < 0x80 ? c : T[c - 0x80];
        if (u < 0x80) o += char(u); else if (u < 0x800) { o += char(0xC0 | (u >> 6)); o += char(0x80 | (u & 63)); } else { o += char(0xE0 | (u >> 12)); o += char(0x80 | ((u >> 6) & 63)); o += char(0x80 | (u & 63)); } }
    return o;
}
struct Zip {
    mz_zip_archive z{}; FILE* f = nullptr; bool ok = false;
    explicit Zip(const fs::path& p) {
        f = openRead(p); if (!f) return;
        std::error_code ec; auto sz = fs::file_size(p, ec);
        ok = !ec && mz_zip_reader_init_cfile(&z, f, sz, 0);
    }
    ~Zip() { if (ok) mz_zip_reader_end(&z); if (f) fclose(f); }
    std::string name(mz_uint i, const mz_zip_archive_file_stat& st) {
        std::string n = st.m_filename;
        if (!(st.m_bit_flag & (1 << 11)) && !validUtf8(n)) n = cp437(n);
        (void)i; return n;
    }
};

// ================================================================== nomes seguros
static const uint64_t MAX_FILES = 40000, MAX_BYTES = 16ull << 30;
static bool safeRel(std::string& name, std::string& why) {
    std::replace(name.begin(), name.end(), '\\', '/');
    if (name.empty()) { why = "nome vazio"; return false; }
    if (name[0] == '/' || startsWith(name, "//")) { why = "caminho absoluto: " + name; return false; }
    if (name.size() >= 2 && name[1] == ':') { why = "caminho com letra de disco: " + name; return false; }
    if (name.size() > 400) { why = "caminho longo demais"; return false; }
    std::string out;
    for (auto& comp : split(name, '/')) {
        if (comp.empty() || comp == ".") continue;
        if (comp == "..") { why = "caminho que sai da pasta: " + name; return false; }
        for (unsigned char c : comp) if (c < 0x20 || strchr("<>:\"|?*", c)) { why = "caractere proibido no nome: " + name; return false; }
        if (comp.back() == '.' || comp.back() == ' ') { why = "nome inválido no Windows: " + name; return false; }
        std::string base = lower(comp.substr(0, comp.find('.')));
        static const char* R[] = {"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9", "conin$", "conout$"};
        for (auto r : R) if (base == r) { why = "nome reservado do Windows: " + name; return false; }
        if (!out.empty()) out += '/';
        out += comp;
    }
    if (out.empty()) { why = "nome vazio"; return false; }
    name = out; return true;
}

// ================================================================== fontes de pacote
struct Ent { std::string rel; uint64_t size = 0; };
struct Source {
    virtual ~Source() {}
    virtual bool list(std::vector<Ent>& out, std::string& err) = 0;
    virtual bool extract(const std::vector<std::string>& rels, const fs::path& dst, std::string& err) = 0;
    virtual bool readSmall(const std::string& rel, std::string& data, size_t max) = 0;
};
static bool copyFileSafe(const fs::path& a, const fs::path& b, std::string& err) {
    std::error_code ec; fs::create_directories(b.parent_path(), ec);
    if (!fs::copy_file(a, b, fs::copy_options::overwrite_existing, ec)) { err = "não consegui copiar " + u8(a.filename()) + ": " + ec.message(); return false; }
    return true;
}
struct ZipSource : Source {
    fs::path path; std::map<std::string, mz_uint> idx;
    explicit ZipSource(fs::path p) : path(std::move(p)) {}
    bool list(std::vector<Ent>& out, std::string& err) override {
        Zip z(path); if (!z.ok) { err = "ZIP incompleto ou corrompido"; return false; }
        mz_uint n = mz_zip_reader_get_num_files(&z.z); uint64_t total = 0, comp = 0;
        if (n > MAX_FILES) { err = "o pacote tem arquivos demais (" + std::to_string(n) + ")"; return false; }
        for (mz_uint i = 0; i < n; ++i) {
            mz_zip_archive_file_stat st; if (!mz_zip_reader_file_stat(&z.z, i, &st)) { err = "ZIP corrompido"; return false; }
            std::string nm = z.name(i, st);
            uint32_t mode = (st.m_external_attr >> 16) & 0170000;
            if (mode == 0120000) { err = "o pacote tem um link simbólico (" + nm + ")"; return false; }
            if (st.m_is_directory) continue;
            if (st.m_is_encrypted) { err = "ZIP com senha"; return false; }
            if (!st.m_is_supported) { err = "ZIP com compressão sem suporte (extraia e solte a pasta)"; return false; }
            std::string why; if (!safeRel(nm, why)) { err = "pacote recusado: " + why; return false; }
            total += st.m_uncomp_size; comp += st.m_comp_size;
            idx[nm] = i; out.push_back({nm, st.m_uncomp_size});
        }
        if (total > MAX_BYTES) { err = "o pacote é grande demais ao extrair (" + fmtSize(total) + ")"; return false; }
        if (total > (512ull << 20) && comp > 0 && total / comp > 200) { err = "taxa de compressão suspeita (possível bomba de ZIP)"; return false; }
        return true;
    }
    bool extract(const std::vector<std::string>& rels, const fs::path& dst, std::string& err) override {
        Zip z(path); if (!z.ok) { err = "ZIP incompleto ou corrompido"; return false; }
        if (idx.empty()) { std::vector<Ent> tmp; if (!list(tmp, err)) return false; }
        for (auto& r : rels) {
            auto it = idx.find(r); if (it == idx.end()) { err = "arquivo sumiu do ZIP: " + r; return false; }
            fs::path out = dst / P(r); std::error_code ec; fs::create_directories(out.parent_path(), ec);
            std::ofstream f(out, std::ios::binary | std::ios::trunc); if (!f) { err = "não consegui gravar " + r; return false; }
            auto cb = [](void* op, mz_uint64, const void* buf, size_t n) -> size_t { auto* o = (std::ofstream*)op; o->write((const char*)buf, (std::streamsize)n); return o->good() ? n : 0; };
            if (!mz_zip_reader_extract_to_callback(&z.z, it->second, cb, &f, 0)) { err = "falha ao extrair " + r + " (ZIP corrompido?)"; return false; }
            step("extrair", r);
        }
        return true;
    }
    bool readSmall(const std::string& rel, std::string& data, size_t max) override {
        Zip z(path); if (!z.ok) return false;
        if (idx.empty()) { std::vector<Ent> tmp; std::string e; if (!list(tmp, e)) return false; }
        auto it = idx.find(rel); if (it == idx.end()) return false;
        mz_zip_archive_file_stat st; mz_zip_reader_file_stat(&z.z, it->second, &st); if (st.m_uncomp_size > max) return false;
        size_t n = 0; void* p = mz_zip_reader_extract_to_heap(&z.z, it->second, &n, 0); if (!p) return false;
        data.assign((const char*)p, n); mz_free(p); return true;
    }
};
// pasta extraida ou .asi solto com companheiros: arquivos de verdade no disco
struct DiskSource : Source {
    std::vector<std::pair<std::string, fs::path>> files;   // rel -> caminho
    fs::path root; std::vector<fs::path> loose;
    bool list(std::vector<Ent>& out, std::string& err) override {
        std::error_code ec; files.clear();
        auto add = [&](const fs::path& real, std::string rel) -> bool {
            auto st = fs::symlink_status(real, ec);
            if (fs::is_symlink(st)) { err = "a pasta tem um link/atalho de pasta (" + rel + ")"; return false; }
#ifdef _WIN32
            DWORD a = GetFileAttributesW(real.c_str()); if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT)) { err = "a pasta tem um ponto de junção (" + rel + ")"; return false; }
#endif
            if (fs::is_directory(st)) return true;
            if (!fs::is_regular_file(st)) { err = "item estranho no pacote: " + rel; return false; }
            std::string why; if (!safeRel(rel, why)) { err = "pacote recusado: " + why; return false; }
            uint64_t sz = fs::file_size(real, ec); files.push_back({rel, real}); out.push_back({rel, sz}); return true;
        };
        if (!root.empty()) {
            fs::recursive_directory_iterator it(root, fs::directory_options::none, ec), end;
            if (ec) { err = "não consegui ler a pasta: " + ec.message(); return false; }
            uint64_t total = 0;
            for (; it != end; it.increment(ec)) {
                if (ec) { err = "não consegui ler a pasta: " + ec.message(); return false; }
                std::string rel = u8(fs::relative(it->path(), root, ec)); std::replace(rel.begin(), rel.end(), '\\', '/');
                if (it->is_symlink(ec)) { err = "a pasta tem um link/atalho de pasta (" + rel + ")"; return false; }
                if (!add(it->path(), rel)) return false;
                if (out.size() > MAX_FILES) { err = "a pasta tem arquivos demais"; return false; }
                if (!out.empty()) total += out.back().size;
            }
            if (total > MAX_BYTES) { err = "a pasta é grande demais"; return false; }
        }
        for (auto& f : loose) if (!add(f, u8(f.filename()))) return false;
        return true;
    }
    bool extract(const std::vector<std::string>& rels, const fs::path& dst, std::string& err) override {
        std::map<std::string, fs::path> m; for (auto& f : files) m[f.first] = f.second;
        for (auto& r : rels) { auto it = m.find(r); if (it == m.end()) { err = "arquivo sumiu: " + r; return false; } if (!copyFileSafe(it->second, dst / P(r), err)) return false; step("extrair", r); }
        return true;
    }
    bool readSmall(const std::string& rel, std::string& data, size_t max) override {
        for (auto& f : files) if (f.first == rel) { std::error_code ec; if (fs::file_size(f.second, ec) > max) return false; return readText(f.second, data, max); }
        return false;
    }
};
// 7z / rar: ferramenta externa (7-Zip se instalado, senao tar.exe do Windows). So lista e extrai.
struct ToolSource : Source {
    fs::path path; std::string fmt; fs::path cache; bool extracted = false;
    std::vector<std::string> tool;
    bool pickTool(std::string& err) {
        if (!H.run) { err = "sem ferramenta para ." + fmt; return false; }
        for (auto& t : H.archiveTools) {
            std::string out; std::vector<std::string> a = t;
            bool is7 = lower(baseOf(t[0])).find("7z") != std::string::npos;
            if (is7) { a.push_back("l"); a.push_back("-ba"); a.push_back(u8(path)); } else { a.push_back("-tf"); a.push_back(u8(path)); }
            if (H.run(a, out) == 0) { tool = t; return true; }
        }
        err = "este Windows não abre ." + fmt + " (nem o 7-Zip nem o tar.exe aceitaram). Extraia com o 7-Zip ou o WinRAR e solte a PASTA extraída na Pasta de mods";
        return false;
    }
    bool is7() const { return lower(baseOf(tool[0])).find("7z") != std::string::npos; }
    bool list(std::vector<Ent>& out, std::string& err) override {
        if (tool.empty() && !pickTool(err)) return false;
        std::string o; std::vector<std::string> a = tool;
        if (is7()) { a.insert(a.end(), {"l", "-slt", "-ba", u8(path)}); }
        else { a.insert(a.end(), {"-tvf", u8(path)}); }
        if (H.run(a, o) != 0) { err = "não consegui ler o ." + fmt + " (incompleto ou corrompido?)"; return false; }
        std::vector<std::string> names;
        if (is7()) {
            std::string nm; bool dir = false, link = false; uint64_t sz = 0;
            auto flush = [&]() { if (!nm.empty() && !dir) { if (link) { err = "o pacote tem um link simbólico (" + nm + ")"; } names.push_back(nm); out.push_back({nm, sz}); } nm.clear(); dir = link = false; sz = 0; };
            for (auto line : split(o, '\n')) { if (!line.empty() && line.back() == '\r') line.pop_back();
                if (startsWith(line, "Path = ")) { flush(); nm = line.substr(7); }
                else if (startsWith(line, "Size = ")) sz = strtoull(line.c_str() + 7, nullptr, 10);
                else if (startsWith(line, "Folder = +")) dir = true;
                else if (startsWith(line, "Attributes = ")) { if (line.find('D') != std::string::npos && line.find('D') < 20) dir = true; if (line.find("l") != std::string::npos && line.find(" l") != std::string::npos) link = true; } }
            flush(); if (!err.empty()) return false;
        } else {
            for (auto line : split(o, '\n')) { if (!line.empty() && line.back() == '\r') line.pop_back(); if (line.empty()) continue;
                if (line[0] == 'l' || line[0] == 'h') { err = "o pacote tem um link (" + line + ")"; return false; } }
            std::string o2; std::vector<std::string> b = tool; b.insert(b.end(), {"-tf", u8(path)});
            if (H.run(b, o2) != 0) { err = "não consegui ler o ." + fmt; return false; }
            for (auto line : split(o2, '\n')) { if (!line.empty() && line.back() == '\r') line.pop_back(); if (line.empty() || line.back() == '/') continue; names.push_back(line); out.push_back({line, 0}); }
        }
        if (out.size() > MAX_FILES) { err = "o pacote tem arquivos demais"; return false; }
        for (auto& e : out) { std::string why; if (!safeRel(e.rel, why)) { err = "pacote recusado: " + why; return false; } }
        return true;
    }
    bool extractAll(std::string& err) {
        if (extracted) return true;
        std::error_code ec; fs::remove_all(cache, ec); fs::create_directories(cache, ec);
        if (freeBytes(cache) < (1ull << 30)) { err = "pouco espaço livre para extrair"; return false; }
        std::string o; std::vector<std::string> a = tool;
        if (is7()) a.insert(a.end(), {"x", "-y", "-snl-", "-o" + u8(cache), u8(path)}); else a.insert(a.end(), {"-xf", u8(path), "-C", u8(cache)});
        if (H.run(a, o) != 0) { err = "falha ao extrair o ." + fmt; return false; }
        uint64_t total = 0, n = 0;   // confere o que saiu: nada de link, nada fora da pasta, tamanho total
        for (fs::recursive_directory_iterator it(cache, ec), end; it != end; it.increment(ec)) {
            if (ec || it->is_symlink(ec)) { err = "o pacote extraiu um link; recusado"; return false; }
            if (it->is_regular_file(ec)) { total += it->file_size(ec); ++n; }
            if (total > MAX_BYTES || n > MAX_FILES) { err = "o pacote é grande demais ao extrair"; return false; }
        }
        extracted = true; return true;
    }
    bool extract(const std::vector<std::string>& rels, const fs::path& dst, std::string& err) override {
        if (tool.empty() && !pickTool(err)) return false;
        if (!extractAll(err)) return false;
        for (auto& r : rels) { if (!copyFileSafe(cache / P(r), dst / P(r), err)) return false; step("extrair", r); }
        return true;
    }
    bool readSmall(const std::string&, std::string&, size_t) override { return false; }   // sem extrair tudo na analise
};
static std::string magic(const fs::path& p) {
    FILE* f = openRead(p); if (!f) return "";
    unsigned char b[8] = {0}; size_t n = fread(b, 1, 8, f); fclose(f);
    if (n >= 4 && b[0] == 'P' && b[1] == 'K' && (b[2] == 3 || b[2] == 5) ) return "zip";
    if (n >= 6 && b[0] == '7' && b[1] == 'z' && b[2] == 0xBC && b[3] == 0xAF) return "7z";
    if (n >= 6 && !memcmp(b, "Rar!\x1a\x07", 6)) return "rar";
    return "";
}
static std::unique_ptr<Source> openSource(const std::vector<fs::path>& srcs, const fs::path& cacheDir, std::string& fmt, std::string& err) {
    std::error_code ec;
    if (srcs.size() == 1 && fs::is_directory(srcs[0], ec)) { auto d = std::make_unique<DiskSource>(); d->root = srcs[0]; fmt = "pasta"; return d; }
    if (srcs.size() == 1) {
        std::string m = magic(srcs[0]), e = lower(u8(srcs[0].extension()));
        if (m == "zip") { fmt = "zip"; return std::make_unique<ZipSource>(srcs[0]); }
        if (m == "7z" || m == "rar") { fmt = m; auto t = std::make_unique<ToolSource>(); t->path = srcs[0]; t->fmt = m; t->cache = cacheDir; return t; }
        if (e == ".zip" || e == ".7z" || e == ".rar") { fmt = e.substr(1); err = "o arquivo ." + fmt + " está incompleto ou corrompido"; return nullptr; }
        if (e != ".asi") { fmt = e.empty() ? "arquivo" : e.substr(1); err = "formato sem suporte (" + (e.empty() ? std::string("sem extensão") : e) + "). Aceito .zip, .7z, .rar, pasta extraída ou .asi"; return nullptr; }
    }
    auto d = std::make_unique<DiskSource>(); d->loose = srcs; fmt = "asi"; return d;
}

// ================================================================== analise do conteudo
static const std::set<std::string> LOADERS = {"dinput8.dll", "version.dll", "dsound.dll", "winmm.dll", "scripthookrdr2.dll", "vfs.asi", "modmanager.core.dll", "modmanager.nativeinterop.dll", "nlog.dll"};
static const std::set<std::string> CFG = {".ini", ".json", ".xml", ".cfg", ".toml", ".yaml", ".yml", ".txt"};
static const std::set<std::string> DOCS = {".txt", ".md", ".pdf", ".url", ".html", ".htm", ".rtf", ".png", ".jpg", ".jpeg", ".gif", ".webp", ".bmp", ".nfo", ".docx", ".odt"};
static const std::set<std::string> EXEC = {".exe", ".msi", ".bat", ".cmd", ".ps1", ".vbs", ".js", ".jse", ".reg", ".scr", ".com", ".lnk", ".hta", ".wsf"};
static const std::set<std::string> COMPANION = {".ini", ".json", ".xml", ".dat", ".cfg", ".lang", ".toml", ".yaml", ".yml", ".ymt", ".meta"};

static bool isJunk(const std::string& rel) {
    std::string k = relKey(rel), b = baseOf(k);
    return startsWith(k, "__macosx/") || k.find("/__macosx/") != std::string::npos || b == ".ds_store" || b == "thumbs.db" || b == "desktop.ini" || startsWith(b, "._");
}
static std::string tagValue(const std::string& xml, const std::string& tag) {
    std::string lx = lower(xml), open = "<" + lower(tag) + ">", close = "</" + lower(tag) + ">";
    size_t a = lx.find(open); if (a == std::string::npos) return ""; a += open.size();
    size_t b = lx.find(close, a); if (b == std::string::npos || b - a > 200) return "";
    std::string v = xml.substr(a, b - a), o;
    for (size_t i = 0; i < v.size(); ++i) { if (v[i] == '&') { auto sc = v.find(';', i); std::string e = sc == std::string::npos ? "" : v.substr(i, sc - i + 1);
            if (e == "&amp;") o += '&'; else if (e == "&lt;") o += '<'; else if (e == "&gt;") o += '>'; else if (e == "&apos;") o += '\''; else if (e == "&quot;") o += '"'; else { o += v[i]; continue; } i = sc; }
        else if (v[i] != '\r' && v[i] != '\n' && v[i] != '\t') o += v[i]; }
    while (!o.empty() && o.back() == ' ') o.pop_back(); while (!o.empty() && o[0] == ' ') o.erase(0, 1);
    return o;
}
// "Mod_Name_v1.2-1234-1-2-1700000000" -> nome "Mod Name", versao "1.2"
static void cleanName(std::string stem, std::string& name, std::string& version) {
    // sufixo do Nexus: -<id>-<versao>-<timestamp>
    auto parts = split(stem, '-');
    if (parts.size() >= 3) {
        auto digits = [](const std::string& s) { return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; }); };
        if (digits(parts.back()) && parts.back().size() >= 9) {
            size_t i = parts.size() - 1; std::vector<std::string> ver;
            while (i > 1 && digits(parts[i - 1])) { ver.insert(ver.begin(), parts[i - 1]); --i; }
            if (!ver.empty()) { ver.erase(ver.begin()); std::string s; for (size_t k = 0; k < i; ++k) { if (k) s += '-'; s += parts[k]; } stem = s;
                if (version.empty() && !ver.empty()) { std::string v; for (auto& x : ver) { if (!v.empty()) v += '.'; v += x; } version = v; } }
        }
    }
    for (auto& c : stem) if (c == '_' || c == '+') c = ' ';
    // versao no fim: v1.2 / 1.2.3
    std::string ls = lower(stem); size_t pos = ls.find_last_of(' ');
    std::string last = pos == std::string::npos ? ls : ls.substr(pos + 1);
    std::string lv = !last.empty() && last[0] == 'v' ? last.substr(1) : last;
    if (pos != std::string::npos && !lv.empty() && lv.find('.') != std::string::npos && std::all_of(lv.begin(), lv.end(), [](char c) { return (c >= '0' && c <= '9') || c == '.'; })) { if (version.empty()) version = lv; stem = stem.substr(0, pos); }
    std::string o; for (char c : stem) { if (c == ' ' && (o.empty() || o.back() == ' ')) continue; o += c; }
    while (!o.empty() && (o.back() == ' ' || o.back() == '-')) o.pop_back();
    name = o.empty() ? "Mod sem nome" : o;
}
static std::string slug(const std::string& s) { std::string o; for (char c : lower(s)) if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o += c; else if (!o.empty() && o.back() != '-') o += '-'; while (!o.empty() && o.back() == '-') o.pop_back(); return o.empty() ? "mod" : o; }

std::vector<std::string> peImports(const fs::path& file) {
    std::string d; std::vector<std::string> out; if (!readText(file, d, 96u << 20)) return out;
    auto u16 = [&](size_t o) -> uint32_t { return o + 2 <= d.size() ? (uint8_t)d[o] | ((uint8_t)d[o + 1] << 8) : 0; };
    auto u32 = [&](size_t o) -> uint32_t { return o + 4 <= d.size() ? u16(o) | (u16(o + 2) << 16) : 0; };
    if (d.size() < 0x40 || d[0] != 'M' || d[1] != 'Z') return out;
    size_t pe = u32(0x3C); if (pe + 24 > d.size() || memcmp(d.data() + pe, "PE\0\0", 4)) return out;
    uint32_t nsec = u16(pe + 6), optSize = u16(pe + 20); size_t opt = pe + 24; uint32_t magicv = u16(opt);
    size_t dd = opt + (magicv == 0x20b ? 112 : 96); uint32_t impRva = u32(dd + 8);
    size_t sec = opt + optSize;
    auto rva2off = [&](uint32_t rva) -> size_t { for (uint32_t i = 0; i < nsec && i < 96; ++i) { size_t s = sec + i * 40; uint32_t va = u32(s + 12), vs = std::max(u32(s + 8), u32(s + 16)), raw = u32(s + 20); if (rva >= va && rva < va + vs) return raw + (rva - va); } return SIZE_MAX; };
    size_t o = rva2off(impRva); if (!impRva || o == SIZE_MAX) return out;
    for (int i = 0; i < 256 && o + 20 <= d.size(); ++i, o += 20) {
        uint32_t nameRva = u32(o + 12); if (!nameRva && !u32(o) && !u32(o + 16)) break;
        size_t no = rva2off(nameRva); if (no == SIZE_MAX || no >= d.size()) continue;
        std::string n; for (size_t k = no; k < d.size() && d[k] && n.size() < 128; ++k) n += d[k];
        out.push_back(lower(n));
    }
    return out;
}

// classifica uma lista de arquivos (ja sem lixo) a partir de 'base' e devolve o mapa origem->destino
struct Unit { std::string label; std::vector<PFile> files; std::string why; bool lml = false, asi = false; };
static bool hasDirect(const std::vector<Ent>& es, const std::string& prefix, const std::string& name) {
    for (auto& e : es) if (relKey(e.rel) == relKey(prefix + name) || startsWith(relKey(e.rel), relKey(prefix + name + "/"))) return true;
    return false;
}
static bool lmlFolderAt(const std::vector<Ent>& es, const std::string& prefix) { return hasDirect(es, prefix, "install.xml") || hasDirect(es, prefix, "stream") || hasDirect(es, prefix, "replace"); }
static bool asiAt(const std::vector<Ent>& es, const std::string& prefix) {
    for (auto& e : es) { if (!startsWith(e.rel, prefix)) continue; std::string r = e.rel.substr(prefix.size()); if (r.find('/') == std::string::npos && extOf(r) == ".asi") return true; }
    return false;
}
static Unit classifyAt(const std::vector<Ent>& es, const std::string& prefix, const std::string& folderName, std::vector<std::string>& ignored) {
    Unit u; u.label = folderName;
    std::vector<Ent> mine; for (auto& e : es) if (startsWith(e.rel, prefix)) mine.push_back(e);
    auto add = [&](const Ent& e, const std::string& dst) { u.files.push_back({e.rel, dst, e.size}); };
    if (lmlFolderAt(es, prefix)) {   // pasta de mod do LML: vai inteira para lml\<nome>
        u.lml = true;
        for (auto& e : mine) add(e, "lml/" + folderName + "/" + e.rel.substr(prefix.size()));
        return u;
    }
    bool hasLmlDir = false;
    for (auto& e : mine) {
        std::string r = e.rel.substr(prefix.size()), top = firstComp(r), ext = extOf(r), b = lower(baseOf(r));
        bool atRoot = r.find('/') == std::string::npos;
        if (EXEC.count(ext)) { ignored.push_back(r + " (programa/script: não é executado)"); continue; }
        if (lower(top) == "lml" && !atRoot) {
            hasLmlDir = true; std::string rest = r.substr(4);
            while (startsWith(lower(rest), "lml/")) rest = rest.substr(4);   // nada de lml dentro de lml
            if (rest.find('/') == std::string::npos) { u.why = "arquivo solto dentro de lml: " + r; return u; }
            u.lml = true; add(e, "lml/" + rest); continue;
        }
        if (atRoot) {
            if (ext == ".asi") { u.asi = true; add(e, r); continue; }
            if (LOADERS.count(b)) { add(e, r); continue; }   // carregador incluso: decidido depois
            if (ext == ".dll") { u.why = "DLL desconhecida (" + r + "): não sei onde ela vai"; return u; }
            if (COMPANION.count(ext)) { add(e, r); continue; }
            if (DOCS.count(ext)) { ignored.push_back(r + " (leia-me/imagem)"); continue; }
            u.why = "não sei onde vai o arquivo " + r; return u;
        }
        add(e, r);   // pasta de dados ao lado do .asi (ex.: Seasons\...)
    }
    if (!u.asi && !hasLmlDir) {
        bool onlyLoaders = !u.files.empty() && std::all_of(u.files.begin(), u.files.end(), [](const PFile& f) { return LOADERS.count(lower(baseOf(f.dst))) && f.dst.find('/') == std::string::npos; });
        if (!onlyLoaders) { u.why = u.files.empty() ? "não achei conteúdo de mod (.asi, install.xml, stream/replace ou lml)" : "não achei .asi, install.xml, stream/replace nem lml"; u.files.clear(); }
    }
    if (!u.asi) {   // pastas sem .asi so fazem sentido junto de um .asi
        for (auto& f : u.files) if (f.dst.find('/') != std::string::npos && !startsWith(relKey(f.dst), "lml/")) { u.why = "pasta " + firstComp(f.dst) + " sem plugin .asi"; u.files.clear(); break; }
    }
    return u;
}

Result addMod(const fs::path& chosen, const fs::path& inbox, std::vector<fs::path>& added) {
    typedef std::vector<std::pair<std::string, fs::path>> Files;
    Result r; added.clear(); std::error_code ec; std::string name = u8(chosen.filename()), ext = lower(u8(chosen.extension()));
    auto fail = [&](const std::string& m) { r.msg = m; return r; };
    if (!fs::is_regular_file(chosen, ec)) return fail("Não achei o arquivo " + name + ".");
    bool whole = lower(name) == "install.xml"; fs::path from = chosen.parent_path(); Files fl; std::string err; std::vector<Ent> es;
    if (whole) {   // o mod e a pasta do install.xml; ela precisa ser so dele
        if (dirKey(from.parent_path()) == dirKey(inbox)) { added = {from}; r.ok = true; r.msg = "Adicionado: " + u8(from.filename()) + "."; return r; }
        if (!from.has_filename()) return fail("O install.xml precisa estar em uma pasta só do mod.");
        for (auto& e : fs::directory_iterator(from, ec)) { std::string x = lower(u8(e.path().extension())); if (x == ".zip" || x == ".7z" || x == ".rar" || x == ".exe" || x == ".msi") return fail("O install.xml precisa estar em uma pasta só do mod."); }
        DiskSource d; d.root = from; if (!d.list(es, err)) return fail(name + ": " + err + "."); fl = d.files;
    } else if (ext == ".asi") {
        fl.push_back({name, chosen}); std::string stem = lower(u8(chosen.stem()));
        for (auto& e : fs::directory_iterator(from, ec)) if (e.is_regular_file(ec) && lower(u8(e.path().stem())) == stem && COMPANION.count(lower(u8(e.path().extension())))) fl.push_back({u8(e.path().filename()), e.path()});
    } else if (ext == ".zip" || ext == ".7z" || ext == ".rar") fl.push_back({name, chosen});
    else return fail(name + " não é um mod. Escolha o .zip, .7z ou .rar baixado, o .asi ou o install.xml.");
    if (!whole && dirKey(from) == dirKey(inbox)) { for (auto& f : fl) added.push_back(f.second); r.ok = true; r.msg = "Adicionado: " + name + "."; return r; }
    fs::create_directories(inbox, ec);
    auto same = [&](const fs::path& at, bool& any) { bool eq = true; for (auto& f : fl) { fs::path d = at / P(f.first); if (!fs::exists(d, ec)) { eq = false; continue; } any = true; if (fs::file_size(d, ec) != fs::file_size(f.second, ec) || hashFile(d) != hashFile(f.second)) eq = false; } return eq; };
    // lugar livre: nunca escreve por cima do que ja esta na Pasta de mods. Repetido: "Nome (2).zip", ou a pasta "Nome (2)" para o .asi com os arquivos dele
    fs::path at = whole ? inbox / from.filename() : inbox; std::string base = u8(whole ? from.filename() : chosen.stem()); bool have = false;
    for (int n = 1;; ++n) {
        if (n > 1) { std::string x = base + " (" + std::to_string(n) + ")"; if (whole || ext == ".asi") at = inbox / P(x); else fl[0].first = x + u8(chosen.extension()); }
        bool any = false; if (same(at, any)) { have = true; break; }
        if (!any && !((whole || (n > 1 && ext == ".asi")) && fs::exists(at, ec))) break;
    }
    if (!have) {
        uint64_t total = 0; for (auto& f : fl) total += fs::file_size(f.second, ec);
        if (freeBytes(inbox) < total + (16u << 20)) return fail("Pouco espaço livre para copiar " + name + " (precisa de " + fmtSize(total + (16u << 20)) + ").");
        fs::path tmp = inbox / P(".adicionando.tmp"); fs::remove_all(tmp, ec); bool dir = at != inbox; std::vector<fs::path> made;   // o vigia ignora nomes com ponto na frente
        auto undo = [&](const std::string& why) { std::error_code x; for (auto& m : made) fs::remove(m, x); fs::remove_all(tmp, x); return fail("Não consegui copiar " + name + ": " + why); };
        for (auto& f : fl) { fs::path d = tmp / P(f.first); fs::create_directories(d.parent_path(), ec); step("copiar", f.first); if (!fs::copy_file(f.second, d, ec)) return undo(ec.message()); }
        if (dir) { fs::rename(tmp, at, ec); if (ec) return undo(ec.message()); }
        else { for (size_t k = fl.size(); k--;) { fs::rename(tmp / P(fl[k].first), at / P(fl[k].first), ec); if (ec) return undo(ec.message()); made.push_back(at / P(fl[k].first)); } fs::remove_all(tmp, ec); }   // o .asi por ultimo
    }
    if (at != inbox) added = {at}; else for (auto& f : fl) added.push_back(at / P(f.first));
    r.ok = true; r.msg = "Adicionado: " + (at != inbox ? u8(at.filename()) : fl[0].first) + "."; return r;
}
std::vector<std::vector<fs::path>> inboxGroups(const fs::path& inbox) {
    std::vector<std::vector<fs::path>> out; std::error_code ec;
    std::vector<fs::path> files, dirs;
    for (auto& e : fs::directory_iterator(inbox, ec)) {
        std::string n = lower(u8(e.path().filename()));
        if (n.empty() || n[0] == '.' || startsWith(n, "~$") || n == "desktop.ini" || n == "thumbs.db") continue;
        for (auto t : {".crdownload", ".part", ".partial", ".tmp", ".download", ".!ut", ".opdownload", ".aria2"}) if (endsWith(n, t)) goto skip;
        if (e.is_directory(ec)) dirs.push_back(e.path()); else if (e.is_regular_file(ec)) files.push_back(e.path());
        skip:;
    }
    std::set<fs::path> used;
    for (auto& f : files) {
        if (lower(u8(f.extension())) != ".asi") continue;
        std::vector<fs::path> g{f}; std::string stem = lower(u8(f.stem()));
        for (auto& c : files) if (c != f && lower(u8(c.stem())) == stem && COMPANION.count(lower(u8(c.extension())))) { g.push_back(c); used.insert(c); }
        for (auto& d : dirs) if (lower(u8(d.filename())) == stem) { used.insert(d); }
        used.insert(f); out.push_back(g);
    }
    for (auto& d : dirs) if (!used.count(d)) out.push_back({d});
    for (auto& f : files) if (!used.count(f)) out.push_back({f});
    return out;
}

static std::string sigOf(const fs::path& p, int64_t& newest) {
    std::error_code ec; uint64_t total = 0, n = 0; newest = INT64_MIN;
    auto age = [&](const fs::path& f) { auto t = fs::last_write_time(f, ec); if (!ec) { auto s = std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count(); newest = std::max<int64_t>(newest, s); } };
    if (fs::is_directory(p, ec)) { for (fs::recursive_directory_iterator it(p, ec), end; it != end && n < MAX_FILES; it.increment(ec)) { if (ec) break; if (it->is_regular_file(ec)) { total += it->file_size(ec); ++n; age(it->path()); } } }
    else { total = fs::file_size(p, ec); n = 1; age(p); }
    return std::to_string(n) + ":" + std::to_string(total) + ":" + std::to_string(newest);
}
static bool openable(const fs::path& p) {   // alguem ainda escrevendo? (no Windows a abertura exclusiva falha)
    std::error_code ec; if (fs::is_directory(p, ec)) return true;
#ifdef _WIN32
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false; CloseHandle(h); return true;
#else
    FILE* f = openRead(p); if (!f) return false; fclose(f); return true;
#endif
}
std::vector<std::vector<fs::path>> InboxScan::scan(const fs::path& inbox, bool& pending, int64_t settle) {
    pending = false; std::vector<std::vector<fs::path>> ready; std::map<std::string, std::string> now;
    // relogio do proprio sistema de arquivos (mesma base das datas dos arquivos)
    fs::path probe = inbox.parent_path() / ".mm-relogio"; { std::ofstream f(probe); }   // fora da Pasta de mods (nao dispara o vigia)
    std::error_code ec; auto pt = fs::last_write_time(probe, ec); fs::remove(probe, ec);
    int64_t clock = std::chrono::duration_cast<std::chrono::seconds>(pt.time_since_epoch()).count();
    for (auto& g : inboxGroups(inbox)) {
        std::string key, sig; bool ok = true;
        for (auto& p : g) { int64_t newest = 0; std::string s = sigOf(p, newest); key += u8(p) + "|"; sig += s + "|"; if ((newest != INT64_MIN && clock - newest < settle) || !openable(p)) ok = false; }
        now[key] = sig;
        auto it = last.find(key);
        if (ok && it != last.end() && it->second == sig) ready.push_back(g); else pending = true;
    }
    last = now; return ready;
}

Package analyze(const std::vector<fs::path>& srcs) {
    Package p; p.sources = srcs; if (srcs.empty()) { p.error = "nada"; return p; }
    p.srcName = u8(srcs[0].filename());
    std::error_code ec;
    std::string fmt, err;
    auto src = openSource(srcs, fs::temp_directory_path(ec) / ("mm-an-" + fnvStr(u8(srcs[0]))), fmt, err);
    p.format = fmt;
    std::string stem = fs::is_directory(srcs[0], ec) ? u8(srcs[0].filename()) : u8(srcs[0].stem());
    cleanName(stem, p.name, p.version);
    p.lineage = slug(p.name);
    if (!src) { p.error = err; p.fingerprint = fnvStr(u8(srcs[0].filename())); return p; }
    std::vector<Ent> all;
    if (!src->list(all, err)) { p.error = err; p.fingerprint = fnvStr(u8(srcs[0].filename())); return p; }
    // impressao digital: conteudo do arquivo; pasta/soltos: nomes+tamanhos+hash de cada arquivo
    if (fmt == "pasta" || fmt == "asi") {
        auto* ds = static_cast<DiskSource*>(src.get()); std::vector<std::string> lines;
        for (auto& f : ds->files) lines.push_back(relKey(f.first) + "|" + hashFile(f.second));
        std::sort(lines.begin(), lines.end()); std::string j; for (auto& l : lines) j += l + "\n"; p.fingerprint = fnvStr(j) + fnvStr(j + "#");
    } else { p.fingerprint = hashFile(srcs[0]); for (auto& c : p.fingerprint) if (c == '-') c = '_'; }
    // lixo e duplicados (mesmo nome em maiusculas/minusculas)
    std::vector<Ent> es; std::set<std::string> keys;
    for (auto& e : all) { if (isJunk(e.rel)) continue; if (!keys.insert(relKey(e.rel)).second) { p.error = "o pacote tem dois arquivos com o mesmo nome (" + e.rel + ")"; return p; } es.push_back(e); }
    if (es.empty()) { p.error = "o pacote está vazio"; return p; }
    // tira pastas "embrulho": uma unica pasta em volta de tudo, que nao seja ela mesma o mod
    std::string prefix, wrapper;
    for (int guard = 0; guard < 8; ++guard) {
        std::string top; bool same = true, deeper = true;
        for (auto& e : es) { std::string r = e.rel.substr(prefix.size()); if (r.find('/') == std::string::npos) { deeper = false; break; } std::string t = firstComp(r); if (top.empty()) top = t; else if (lower(t) != lower(top)) { same = false; break; } }
        if (!same || !deeper || top.empty()) break;
        std::string lt = lower(top);
        if (lt == "lml" || lt == "stream" || lt == "replace" || lmlFolderAt(es, prefix + top + "/") ) { if (lmlFolderAt(es, prefix + top + "/")) { wrapper = top; prefix += top + "/"; } break; }
        // embrulho cujo unico conteudo e uma pasta de mod do LML: o nome da pasta interna vale
        wrapper = top; prefix += top + "/";
    }
    std::string folderName = wrapper.empty() ? p.name : wrapper;
    // metadados do LML (install.xml)
    for (auto& e : es) if (lower(baseOf(e.rel)) == "install.xml") { std::string x; if (src->readSmall(e.rel, x, 256 << 10)) { std::string n = tagValue(x, "Name"), v = tagValue(x, "Version"); if (!n.empty() && n.size() < 80) { p.name = n; p.lineage = slug(n); } if (!v.empty() && v.size() < 30) p.version = v; } break; }
    // candidatos: subpastas que sao mods completos (variantes ou pacote com varios mods)
    std::vector<Unit> units; std::vector<std::string> ign;
    bool rootIsMod = lmlFolderAt(es, prefix) || asiAt(es, prefix);
    bool rootLml = false; for (auto& e : es) if (startsWith(relKey(e.rel), relKey(prefix + "lml/"))) rootLml = true;
    if (!rootIsMod && !rootLml) {
        std::set<std::string> subs; bool looseContent = false;
        for (auto& e : es) { std::string r = e.rel.substr(prefix.size()); if (r.find('/') == std::string::npos) { if (!DOCS.count(extOf(r)) && !EXEC.count(extOf(r))) looseContent = true; else ign.push_back(r + " (leia-me/imagem)"); } else subs.insert(firstComp(r)); }
        int good = 0; for (auto& s : subs) if (lmlFolderAt(es, prefix + s + "/") || asiAt(es, prefix + s + "/")) ++good;
        if (!looseContent && good >= 2) {
            for (auto& s : subs) { if (!(lmlFolderAt(es, prefix + s + "/") || asiAt(es, prefix + s + "/"))) { ign.push_back(s + "/ (pasta sem mod)"); continue; }
                Unit u = classifyAt(es, prefix + s + "/", s, ign); if (!u.why.empty()) { p.error = s + ": " + u.why; return p; } units.push_back(u); }
            std::set<std::string> dsts; bool overlap = false; std::string ln;
            for (auto& u : units) { ln += lower(u.label) + " "; for (auto& f : u.files) if (!dsts.insert(relKey(f.dst)).second) overlap = true; }
            bool named = ln.find("option") != std::string::npos || ln.find("opcao") != std::string::npos || ln.find("variant") != std::string::npos || ln.find("version") != std::string::npos || ln.find("versao") != std::string::npos || ln.find("alt") != std::string::npos || ln.find("lite") != std::string::npos;
            if (overlap || named) { for (auto& u : units) p.variants.push_back({u.label, u.files, {}}); }
            else { Variant all{"tudo", {}, {}}; for (auto& u : units) all.files.insert(all.files.end(), u.files.begin(), u.files.end()); p.variants.push_back(all); }
        }
    }
    if (p.variants.empty()) {
        Unit u = classifyAt(es, prefix, folderName, ign);
        if (!u.why.empty()) { p.error = u.why; p.ignored = ign; return p; }
        p.variants.push_back({"", u.files, {}});
    }
    p.ignored = ign;
    // dependencias reais: imports do .asi (lidos como dados, sem carregar) e conteudo LML
    bool anyAsi = false, anyLml = false, onlyLoaders = true;
    for (auto& v : p.variants) {
        for (auto& f : v.files) {
            std::string k = relKey(f.dst), b = baseOf(k);
            bool loader = k.find('/') == std::string::npos && LOADERS.count(b);
            if (!loader) onlyLoaders = false;
            if (startsWith(k, "lml/")) { v.deps.insert("lml"); anyLml = true; }
            if (extOf(k) == ".asi" && !loader) {
                v.deps.insert("asi"); anyAsi = true;
                std::string data; fs::path tmp;
                if (src->readSmall(f.src, data, 96u << 20)) {
                    tmp = fs::temp_directory_path(ec) / ("mm-pe-" + fnvStr(f.src)); { std::ofstream o(tmp, std::ios::binary); o.write(data.data(), (std::streamsize)data.size()); }
                    for (auto& imp : peImports(tmp)) if (imp == "scripthookrdr2.dll") v.deps.insert("scripthook");
                    fs::remove(tmp, ec);
                }
            }
        }
    }
    p.kind = onlyLoaders ? "Componente" : anyAsi && anyLml ? "Plugin ASI + LML" : anyLml ? "Mod LML" : "Plugin ASI";
    if (p.format == "7z" || p.format == "rar") p.ignored.push_back("(." + p.format + ": dependências do ScriptHook não conferidas antes de extrair)");
    return p;
}

// ================================================================== catalogo do launcher
static const std::set<std::string> ORIGINAL_ROOT = {"rdr2.exe", "playrdr2.exe", "uninstall.exe", "index.bin", "title.rgl", "installscript.vdf", "steam_api64.dll", "amd_ags_x64.dll", "bink2w64.dll", "nvngx_dlss.dll", "nvngx_dlssg.dll", "nvlowlatencyvk.dll", "x64", "12on7", "redistributables", "eossdk-win64-shipping.dll", "steam_appid.txt", "dxilconv7.dll", "libxess.dll", "launcher", "commandline.txt"};
static bool isOriginal(const std::string& rel) {
    std::string k = relKey(rel), top = firstComp(k);
    if (ORIGINAL_ROOT.count(top)) return true;
    if (k.find('/') == std::string::npos) { std::string e = extOf(k); if (e == ".rpf") return true;
        if (e == ".dll" && (startsWith(k, "oo2core") || startsWith(k, "ffx_") || startsWith(k, "sl.") || startsWith(k, "dstorage") || startsWith(k, "xess") || startsWith(k, "nvngx") || startsWith(k, "amd_fidelityfx"))) return true; }
    return false;
}
void Curated::build(const fs::path& arq) {
    files.clear(); dirs.clear(); lml.clear(); stems.clear(); zips = 0; std::error_code ec;
    // pastas que o INSTALAR.bat cria por conta propria
    dirs["mods_desligados"] = "mods do launcher (desligados)"; dirs["whyem_tmp"] = "WhyEm's DLC (temporário)";
    lml["red dead online improvements"] = "RDO Improvements"; lml["lite_multiplayer_asset_enabler"] = "RDO LITE"; lml["whyem's dlc"] = "WhyEm's DLC";
    for (auto n : {"scripthookrdr2.log", "asiloader.log", "modmanager.log", "lml.log", "vfs.log", "dinput8.log", "dinput8.dll.off", "modmanager.log.old"}) files[n] = "Base";
    if (!fs::is_directory(arq, ec)) return;
    // ordem numerica (1 Base, 2 ..., 9 RDO, 12 Navy): o primeiro zip que traz um arquivo da o nome do dono
    std::vector<fs::path> zipsList; for (auto& e : fs::directory_iterator(arq, ec)) if (e.is_regular_file(ec)) zipsList.push_back(e.path());
    std::sort(zipsList.begin(), zipsList.end(), [](const fs::path& a, const fs::path& b) { std::string x = u8(a.filename()), y = u8(b.filename()); int nx = atoi(x.c_str()), ny = atoi(y.c_str()); return nx != ny ? nx < ny : x < y; });
    for (auto& ep : zipsList) { struct { const fs::path& p; const fs::path& path() const { return p; } } e{ep};
        if (lower(u8(e.path().extension())) != ".zip") continue;
        std::string zipName = u8(e.path().stem()), zl = lower(zipName);
        std::string label = zipName; auto sp = label.find(' '); if (sp != std::string::npos && isdigit((unsigned char)label[0])) label = label.substr(sp + 1);
        Zip z(e.path()); if (!z.ok) continue; ++zips;
        bool strip1 = startsWith(zl, "9 rdo improvements"), whyem = startsWith(zl, "10 whyem");
        if (whyem) continue;   // vai inteiro para lml\WhyEm's DLC (ja mapeado)
        mz_uint n = mz_zip_reader_get_num_files(&z.z);
        for (mz_uint i = 0; i < n; ++i) {
            mz_zip_archive_file_stat st; if (!mz_zip_reader_file_stat(&z.z, i, &st)) continue;
            std::string nm = z.name(i, st); std::replace(nm.begin(), nm.end(), '\\', '/');
            if (strip1) { auto sl = nm.find('/'); if (sl == std::string::npos) continue; nm = nm.substr(sl + 1); if (extOf(nm) == ".txt") continue; }
            if (nm.empty()) continue;
            std::string k = relKey(nm); while (!k.empty() && k.back() == '/') k.pop_back();
            if (k.empty()) continue;
            std::string top = firstComp(k);
            if (top == "lml") { std::string rest = k.size() > 4 ? k.substr(4) : ""; std::string sub = firstComp(rest); if (!sub.empty() && (rest.find('/') != std::string::npos || st.m_is_directory)) lml.emplace(sub, label); else if (!sub.empty()) files.emplace(k, label); continue; }
            if (k.find('/') != std::string::npos || st.m_is_directory) { if (!isOriginal(top)) dirs.emplace(top, label); continue; }
            if (isOriginal(k)) continue;
            files.emplace(k, label);
            std::string e2 = extOf(k);
            if (e2 == ".asi" || e2 == ".dll") stems.insert(k.substr(0, k.size() - e2.size()));
        }
    }
}
std::string Curated::owner(const std::string& rel) const {
    std::string k = relKey(rel), top = firstComp(k);
    if (top == "lml") { std::string rest = k.size() > 4 ? k.substr(4) : ""; if (rest.empty()) return ""; auto it = lml.find(firstComp(rest)); if (it != lml.end()) return it->second; auto f = files.find(k); return f == files.end() ? "" : f->second; }
    if (k.find('/') != std::string::npos) { auto it = dirs.find(top); return it == dirs.end() ? "" : it->second; }
    auto it = files.find(k); if (it != files.end()) return it->second;
    auto d = dirs.find(k); if (d != dirs.end()) return d->second;
    // gerados pelos mods do catalogo: X.asi.off, X.ini, X.log, X_qualquer.dat, X.ini.default
    for (auto suf : {".off", ".default", ".bak", ".old"}) if (endsWith(k, suf)) { std::string base = k.substr(0, k.size() - strlen(suf)); auto r = owner(base); if (!r.empty()) return r; }
    std::string e = extOf(k); std::string stem = e.empty() ? k : k.substr(0, k.size() - e.size());
    static const std::set<std::string> gen = {".ini", ".log", ".dat", ".json", ".txt", ".cfg", ".xml"};
    if (gen.count(e)) for (auto& s : stems) if (stem == s || startsWith(stem, s + "_") || startsWith(stem, s + "-")) {
        for (auto x : {".asi", ".dll"}) { auto f = files.find(s + x); if (f != files.end()) return f->second; }
    }
    return "";
}

// ================================================================== estado
const char* stName(St s) {
    switch (s) { case St::Ready: return "Pronto para instalar"; case St::MissingDep: return "Falta dependência"; case St::Conflict: return "Conflito"; case St::Review: return "Requer revisão";
        case St::Unsupported: return "Formato sem suporte"; case St::Installed: return "Instalado e ligado"; case St::Off: return "Instalado e desligado"; case St::Update: return "Versão nova"; case St::Waiting: return "Aguardando o arquivo"; }
    return "";
}
ModRec* State::find(const std::string& id) { for (auto& m : mods) if (m.id == id) return &m; return nullptr; }
const ModRec* State::ownerOf(const std::string& k) const { for (auto& m : mods) for (auto& f : m.files) if (relKey(f.rel) == k) return &m; return nullptr; }
bool loadState(const Layout& L, State& s) {
    s = State(); std::string t; if (!readText(L.inst / "estado.txt", t)) return false;
    ModRec* cur = nullptr;
    for (auto line : split(t, '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto f = split(line, '\t'); if (f.empty()) continue;
        if (f[0] == "modo" && f.size() > 1) s.mode = f[1];
        else if (f[0] == "jogo" && f.size() > 1) s.game = f[1];
        else if (f[0] == "versao_jogo" && f.size() > 1) s.gameStamp = f[1];
        else if (f[0] == "guardado_em" && f.size() > 1) s.savedAt = f[1];
        else if (f[0] == "proximo" && f.size() > 1) s.nextOrder = atoi(f[1].c_str());
        else if (f[0] == "mod" && f.size() >= 12) { ModRec m; m.id = f[1]; m.name = f[2]; m.version = f[3]; m.fingerprint = f[4]; m.lineage = f[5]; m.srcName = f[6]; m.variant = f[7]; m.kind = f[8]; m.on = f[9] == "1"; m.order = atoi(f[10].c_str()); for (auto& d : split(f[11], ',')) if (!d.empty()) m.deps.insert(d); s.mods.push_back(m); cur = &s.mods.back(); }
        else if (f[0] == "arq" && f.size() >= 4 && cur) cur->files.push_back({f[1], strtoull(f[2].c_str(), nullptr, 10), f[3]});
    }
    return true;
}
static std::string stateText(const State& s) {
    std::string o = "# estado do gerenciador de mods (nao edite)\nmodo\t" + s.mode + "\njogo\t" + clean(s.game) + "\nversao_jogo\t" + s.gameStamp + "\nguardado_em\t" + s.savedAt + "\nproximo\t" + std::to_string(s.nextOrder) + "\n";
    for (auto& m : s.mods) {
        std::string deps; for (auto& d : m.deps) { if (!deps.empty()) deps += ','; deps += d; }
        o += "mod\t" + m.id + "\t" + clean(m.name) + "\t" + clean(m.version) + "\t" + m.fingerprint + "\t" + m.lineage + "\t" + clean(m.srcName) + "\t" + clean(m.variant) + "\t" + m.kind + "\t" + (m.on ? "1" : "0") + "\t" + std::to_string(m.order) + "\t" + deps + "\n";
        for (auto& f : m.files) o += "arq\t" + clean(f.rel) + "\t" + std::to_string(f.size) + "\t" + f.hash + "\n";
    }
    return o;
}
bool saveState(const Layout& L, const State& s) { return writeAtomic(L.inst / "estado.txt", stateText(s)); }

// ================================================================== diario de operacao (recuperacao)
struct Journal {
    fs::path p; std::ofstream f;
    void begin(const fs::path& path, const std::string& header) { p = path; std::error_code ec; fs::create_directories(p.parent_path(), ec); f.open(p, std::ios::binary | std::ios::trunc); f << header << "\n"; f.flush(); }
    void log(const std::string& line) { f << line << "\n"; f.flush(); }
    void end() { f.close(); std::error_code ec; fs::remove(p, ec); }
};
static std::vector<std::vector<std::string>> readJournal(const fs::path& p) {
    std::vector<std::vector<std::string>> out; std::string t; if (!readText(p, t)) return out;
    for (auto line : split(t, '\n')) { if (!line.empty() && line.back() == '\r') line.pop_back(); if (!line.empty()) out.push_back(split(line, '\t')); }
    return out;
}

// ================================================================== mover com seguranca
static bool sameVolumeLink(const fs::path& a, const fs::path& b) { std::error_code ec; fs::create_hard_link(a, b, ec); return !ec; }
// move um arquivo (renomeia se der; senao copia, confere e apaga o original)
static bool moveFile(const fs::path& a, const fs::path& b, std::string& err) {
    std::error_code ec; fs::create_directories(b.parent_path(), ec);
    if (fs::exists(b, ec)) { err = "já existe " + u8(b); return false; }
    fs::rename(a, b, ec); if (!ec) return true;
    std::string h = hashFile(a);
    if (!fs::copy_file(a, b, ec) || hashFile(b) != h) { fs::remove(b, ec); err = "não consegui mover " + u8(a.filename()) + (ec ? ": " + ec.message() : ""); return false; }
    fs::remove(a, ec); if (ec) { err = "copiei mas não consegui apagar " + u8(a) + ": " + ec.message(); return false; }
    return true;
}
static void pruneEmpty(const fs::path& root, std::set<fs::path> dirs) {   // apaga pastas que ficaram vazias, da mais funda para cima
    std::error_code ec; std::vector<fs::path> v(dirs.begin(), dirs.end());
    std::sort(v.begin(), v.end(), [](const fs::path& a, const fs::path& b) { return u8(a).size() > u8(b).size(); });
    for (auto& d : v) {
        fs::path cur = d;
        while (!cur.empty() && cur != root && u8(cur).size() > u8(root).size()) {
            if (!fs::is_directory(cur, ec) || !fs::is_empty(cur, ec)) break;
            std::string top = relKey(u8(fs::relative(cur, root, ec)));
            if (ORIGINAL_ROOT.count(firstComp(top))) break;
            fs::remove(cur, ec); if (ec) break; cur = cur.parent_path();
        }
    }
}
static bool isCfg(const std::string& rel) { std::string e = extOf(relKey(rel)); return e == ".ini" || e == ".json" || e == ".xml" || e == ".cfg" || e == ".toml" || e == ".yaml" || e == ".yml"; }
static bool guardRunning(Result& r) { if (running()) { r.ok = false; r.msg = "Feche o Red Dead Redemption 2 antes."; return true; } return false; }

// ================================================================== avaliacao (plano antes de gravar)
static bool loaderPresent(const fs::path& g, std::initializer_list<const char*> names) { std::error_code ec; for (auto n : names) { if (fs::exists(g / n, ec)) return true; std::string off = std::string(n) + ".off"; if (fs::exists(g / off, ec)) return true; } return false; }
Eval evaluate(const Package& p, int variant, const Layout& L, const State& s, const Curated& c) {
    Eval e;
    if (!p.error.empty()) { e.st = p.variants.empty() && (p.format == "7z" || p.format == "rar" || p.error.find("formato") != std::string::npos) ? St::Unsupported : St::Review; e.reason = p.error; if (e.reason.find("incompleto") != std::string::npos) e.st = St::Waiting; return e; }
    for (auto& m : s.mods) if (m.fingerprint == p.fingerprint) { e.installed = &m; e.st = m.on ? St::Installed : St::Off; e.reason = m.on ? "" : "Desligado: os arquivos ficam guardados fora do jogo."; return e; }
    if (p.variants.size() > 1 && (variant < 0 || variant >= (int)p.variants.size())) { e.st = St::Review; e.reason = "O pacote tem " + std::to_string(p.variants.size()) + " variantes que não podem ir juntas. Escolha uma."; return e; }
    const Variant& v = p.variants[std::max(0, variant)];
    const ModRec* older = nullptr; for (auto& m : s.mods) if (m.lineage == p.lineage) older = &m;
    fs::path g = L.game; std::error_code ec;
    std::set<std::string> provides;   // carregadores que o proprio pacote traz e que faltam no jogo
    for (auto& f : v.files) {
        std::string k = relKey(f.dst);
        bool loader = k.find('/') == std::string::npos && LOADERS.count(k);
        std::string line = f.src + "  ->  " + f.dst + "  (" + fmtSize(f.size) + ")";
        if (loader && fs::exists(g / P(f.dst), ec) && p.kind != "Componente") line += "  [carregador já existe: não será trocado]";
        e.plan.push_back(line);
    }
    // dependencias
    if (p.kind != "Componente") {
        if (v.deps.count("scripthook") && !loaderPresent(g, {"ScriptHookRDR2.dll"})) { e.st = St::MissingDep; e.reason = "Falta o ScriptHookRDR2.dll. Instale a Base (lista principal) primeiro."; return e; }
        if (v.deps.count("asi") && !loaderPresent(g, {"dinput8.dll", "version.dll", "dsound.dll", "winmm.dll"})) { e.st = St::MissingDep; e.reason = "Falta o carregador de .asi (dinput8.dll). Instale a Base primeiro."; return e; }
        if (v.deps.count("lml") && !loaderPresent(g, {"vfs.asi"})) { e.st = St::MissingDep; e.reason = "Falta o Lenny's Mod Loader (vfs.asi). Instale a Base primeiro."; return e; }
    }
    // conflitos e sobrescritas perigosas
    for (auto& f : v.files) {
        std::string k = relKey(f.dst);
        bool loader = k.find('/') == std::string::npos && LOADERS.count(k);
        if (loader && p.kind != "Componente") continue;   // carregador incluso nunca troca o existente
        const ModRec* own = s.ownerOf(k);
        if (own && !(older && own == older)) { e.st = St::Conflict; e.reason = f.dst + " já pertence a \"" + own->name + "\"."; return e; }
        std::string cur = c.owner(f.dst);
        if (!own && !cur.empty() && fs::exists(g / P(f.dst), ec)) { e.st = St::Conflict; e.reason = f.dst + " já pertence a \"" + cur + "\" (lista principal)."; return e; }
        if (!own && !cur.empty() && !fs::exists(g / P(f.dst), ec) && startsWith(k, "lml/")) { e.st = St::Conflict; e.reason = "A pasta " + firstComp(k.substr(4)) + " é usada por \"" + cur + "\" (lista principal)."; return e; }
        if (!own && fs::exists(g / P(f.dst), ec)) {
            if (isOriginal(f.dst)) { e.st = St::Review; e.reason = "Substituiria um arquivo original do jogo (" + f.dst + ")."; return e; }
            e.st = St::Conflict; e.reason = f.dst + " já existe na pasta do jogo e não é do gerenciador (instalado à mão?)."; return e;
        }
    }
    (void)provides;
    e.installed = older;
    e.st = older ? St::Update : St::Ready;
    if (older) e.reason = "Atualiza \"" + older->name + "\"" + (older->version.empty() ? "" : " " + older->version) + " mantendo as configurações.";
    return e;
}

// ================================================================== instalar
static void saveSettingsOf(const Layout& L, const ModRec& m, const fs::path& from) {
    std::error_code ec;
    for (auto& f : m.files) if (isCfg(f.rel)) { fs::path a = from / P(f.rel); if (!fs::exists(a, ec)) continue; fs::path b = L.settings() / m.lineage / P(f.rel); fs::create_directories(b.parent_path(), ec); fs::copy_file(a, b, fs::copy_options::overwrite_existing, ec); }
}
Result install(Layout& L, State& s, const Package& p, int variant, const Curated& c) {
    Result r; std::error_code ec;
    if (guardRunning(r)) return r;
    if (s.mode == "guardado") { r.msg = "Os mods estão guardados para o Online. Use \"Restaurar mods\" antes de instalar."; return r; }
    Eval e = evaluate(p, variant, L, s, c);
    if (e.st != St::Ready && e.st != St::Update) { r.msg = e.reason.empty() ? stName(e.st) : e.reason; return r; }
    const Variant& v = p.variants[std::max(0, variant)];
    // arquivos a instalar (carregador incluso fica de fora se ja existe um)
    std::vector<PFile> plan;
    for (auto& f : v.files) { std::string k = relKey(f.dst); bool loader = k.find('/') == std::string::npos && LOADERS.count(k); if (loader && p.kind != "Componente" && fs::exists(L.game / P(f.dst), ec)) continue; if (loader && p.kind != "Componente") continue; plan.push_back(f); }
    if (plan.empty()) { r.msg = "Nada para instalar."; return r; }
    uint64_t need = 0; for (auto& f : plan) need += f.size;
    if (freeBytes(L.game) < need + (64ull << 20) || freeBytes(L.inst) < need + (64ull << 20)) { r.msg = "Pouco espaço livre no disco (precisa de " + fmtSize(need + (64ull << 20)) + ")."; return r; }
    std::string id = p.id();
    // copia interna do pacote: apagar o original da Pasta de mods nao estraga nada
    fs::path pk = L.packages() / id;
    if (!fs::exists(pk, ec)) {
        fs::path tmp = L.packages() / (id + ".tmp"); fs::remove_all(tmp, ec); fs::create_directories(tmp, ec);
        for (auto& sp : p.sources) { if (fs::is_directory(sp, ec)) fs::copy(sp, tmp / sp.filename(), fs::copy_options::recursive, ec); else fs::copy_file(sp, tmp / sp.filename(), ec); if (ec) { fs::remove_all(tmp, ec); r.msg = "Não consegui guardar a cópia do pacote: " + ec.message(); return r; } }
        fs::rename(tmp, pk, ec);
    }
    // extrai so o que vai ser instalado, na pasta de preparo
    fs::path stg = L.staging() / id; fs::remove_all(stg, ec); fs::create_directories(stg, ec);
    std::vector<fs::path> internal; for (auto& sp : p.sources) internal.push_back(pk / sp.filename());
    std::string fmt, err; auto src = openSource(internal, L.staging() / (id + "-x"), fmt, err);
    std::vector<Ent> tmpList;
    std::vector<std::string> rels; for (auto& f : plan) rels.push_back(f.src);
    if (!src || !src->list(tmpList, err) || !src->extract(rels, stg, err)) { fs::remove_all(stg, ec); fs::remove_all(L.staging() / (id + "-x"), ec); r.msg = "Falha ao preparar: " + err; return r; }
    ModRec* old = nullptr; for (auto& m : s.mods) if (m.lineage == p.lineage && m.fingerprint != p.fingerprint) old = &m;
    std::string opid = id + "-" + std::to_string((long long)std::time(nullptr));
    fs::path bak = L.backups() / opid;
    Journal J; J.begin(L.journal(), "instalar\t" + id + "\t" + opid);
    std::vector<FileRec> done; ModRec oldCopy; bool hadOld = old != nullptr;
    try {
        if (running()) throw std::runtime_error("O jogo foi aberto. Nada foi instalado.");
        if (old) {   // atualizacao: guarda as configs e tira a versao antiga (com copia para desfazer)
            oldCopy = *old;
            saveSettingsOf(L, *old, old->on ? L.game : L.disabled() / old->id);
            for (auto& f : old->files) { fs::path a = (old->on ? L.game : L.disabled() / old->id) / P(f.rel); if (!fs::exists(a, ec)) continue; if (!moveFile(a, bak / P(f.rel), err)) throw std::runtime_error(err); J.log("velho\t" + f.rel); step("velho", f.rel); }
        }
        for (auto& f : plan) {
            fs::path dst = L.game / P(f.dst); fs::create_directories(dst.parent_path(), ec);
            if (fs::exists(dst, ec)) throw std::runtime_error("Apareceu um arquivo novo no caminho: " + f.dst + ". Nada foi sobrescrito.");
            fs::path tmp = dst; tmp += ".mmtmp";
            J.log("gravando\t" + f.dst);
            if (!fs::copy_file(stg / P(f.src), tmp, fs::copy_options::overwrite_existing, ec)) throw std::runtime_error("Não consegui gravar " + f.dst + ": " + ec.message());
            step("gravar", f.dst);
            fs::rename(tmp, dst, ec); if (ec) { fs::remove(tmp, ec); throw std::runtime_error("Não consegui gravar " + f.dst); }
            FileRec fr{f.dst, fs::file_size(dst, ec), hashFile(dst)}; done.push_back(fr); J.log("feito\t" + f.dst + "\t" + fr.hash);
        }
        // configuracoes do jogador de uma instalacao anterior voltam no lugar das padrao
        for (auto& fr : done) { fs::path saved = L.settings() / p.lineage / P(fr.rel); if (isCfg(fr.rel) && fs::exists(saved, ec)) { fs::copy_file(saved, L.game / P(fr.rel), fs::copy_options::overwrite_existing, ec); if (!ec) { fr.size = fs::file_size(L.game / P(fr.rel), ec); fr.hash = hashFile(L.game / P(fr.rel)); r.lines.push_back("Configuração mantida: " + fr.rel); } } }
        ModRec m; m.id = id; m.name = p.name; m.version = p.version; m.fingerprint = p.fingerprint; m.lineage = p.lineage; m.srcName = p.srcName; m.variant = v.label; m.kind = p.kind; m.on = true; m.order = old ? old->order : s.nextOrder++; m.deps = v.deps; m.files = done;
        if (old) { std::string oid = old->id; s.mods.erase(std::remove_if(s.mods.begin(), s.mods.end(), [&](const ModRec& x) { return x.id == oid; }), s.mods.end()); fs::remove_all(L.packages() / oid, ec); fs::remove_all(L.disabled() / oid, ec); }
        s.mods.push_back(m);
        if (!saveState(L, s)) throw std::runtime_error("Não consegui gravar o estado.");
        J.end(); fs::remove_all(stg, ec); fs::remove_all(L.staging() / (id + "-x"), ec); fs::remove_all(bak, ec);
        r.ok = true; r.msg = "Instalado: " + p.name; r.lines.insert(r.lines.begin(), std::to_string(done.size()) + " arquivo(s) na pasta do jogo.");
        return r;
    } catch (Interrupted&) { J.f.close(); throw; }
    catch (std::exception& ex) {
        for (auto& fr : done) { fs::path d = L.game / P(fr.rel); if (hashFile(d) == fr.hash) fs::remove(d, ec); }
        std::set<fs::path> dirs; for (auto& fr : done) dirs.insert((L.game / P(fr.rel)).parent_path()); pruneEmpty(L.game, dirs);
        if (hadOld) for (auto& f : oldCopy.files) { fs::path b = bak / P(f.rel); if (fs::exists(b, ec)) moveFile(b, (oldCopy.on ? L.game : L.disabled() / oldCopy.id) / P(f.rel), err); }
        J.end(); fs::remove_all(stg, ec); fs::remove_all(bak, ec);
        loadState(L, s);
        r.ok = false; r.msg = std::string(ex.what()) + " Tudo foi desfeito."; return r;
    }
}

// ================================================================== ligar / desligar / desinstalar (mods baixados)
Result setEnabled(Layout& L, State& s, const std::string& id, bool on) {
    Result r; std::error_code ec; if (guardRunning(r)) return r;
    if (s.mode == "guardado") { r.msg = "Os mods estão guardados para o Online. Use \"Restaurar mods\" primeiro."; return r; }
    ModRec* m = s.find(id); if (!m) { r.msg = "Mod não encontrado."; return r; }
    if (m->on == on) { r.ok = true; r.msg = on ? "Já está ligado." : "Já está desligado."; return r; }
    fs::path from = on ? L.disabled() / id : L.game, to = on ? L.game : L.disabled() / id;
    if (on) for (auto& f : m->files) if (fs::exists(L.game / P(f.rel), ec)) { r.msg = f.rel + " apareceu na pasta do jogo. Não sobrescrevo: tire esse arquivo ou desinstale o mod."; return r; }
    std::vector<std::string> missing;
    Journal J; J.begin(L.journal(), std::string(on ? "ligar" : "desligar") + "\t" + id);
    std::vector<std::string> moved; std::string err;
    try {
        if (running()) throw std::runtime_error("O jogo foi aberto.");
        for (auto& f : m->files) {
            fs::path a = from / P(f.rel);
            if (!fs::exists(a, ec)) { missing.push_back(f.rel); continue; }
            if (!moveFile(a, to / P(f.rel), err)) throw std::runtime_error(err);
            moved.push_back(f.rel); J.log("feito\t" + f.rel); step(on ? "ligar" : "desligar", f.rel);
        }
        for (auto& f : m->files) { fs::path n = to / P(f.rel); if (fs::exists(n, ec)) { f.size = fs::file_size(n, ec); f.hash = hashFile(n); } }   // INI editado pelo jogador vale
        if (!on) { std::set<fs::path> dirs; for (auto& f : m->files) dirs.insert((L.game / P(f.rel)).parent_path()); pruneEmpty(L.game, dirs); }
        else { std::set<fs::path> dirs; for (auto& f : m->files) dirs.insert((L.disabled() / id / P(f.rel)).parent_path()); pruneEmpty(L.disabled(), dirs); }
        m->on = on; if (!saveState(L, s)) throw std::runtime_error("Não consegui gravar o estado.");
        J.end();
    } catch (Interrupted&) { J.f.close(); throw; }
    catch (std::exception& ex) { for (auto& rel : moved) moveFile(to / P(rel), from / P(rel), err); J.end(); loadState(L, s); r.msg = std::string(ex.what()) + " Desfeito."; return r; }
    r.ok = true; r.msg = (on ? "Ligado: " : "Desligado: ") + m->name;
    for (auto& x : missing) r.lines.push_back("Faltava (apagado fora do app?): " + x);
    return r;
}
Result uninstall(Layout& L, State& s, const std::string& id, bool deleteSettings) {
    Result r; std::error_code ec; if (guardRunning(r)) return r;
    if (s.mode == "guardado") { r.msg = "Os mods estão guardados para o Online. Use \"Restaurar mods\" ou \"Desinstalar para sempre\"."; return r; }
    ModRec* m = s.find(id); if (!m) { r.msg = "Mod não encontrado."; return r; }
    if (m->kind == "Componente" && m->on) {   // componente compartilhado: so sai se ninguem mais precisa
        for (auto& o : s.mods) if (o.id != id && o.on && !o.deps.empty()) { r.msg = "\"" + o.name + "\" precisa deste componente. Desinstale ele antes."; return r; }
    }
    fs::path loc = m->on ? L.game : L.disabled() / id;
    if (!deleteSettings) saveSettingsOf(L, *m, loc); else fs::remove_all(L.settings() / m->lineage, ec);
    Journal J; J.begin(L.journal(), "desinstalar\t" + id);
    std::vector<std::string> changed, failed;
    for (auto& f : m->files) {
        fs::path a = loc / P(f.rel); if (!fs::exists(a, ec)) continue;
        if (!isCfg(f.rel) && hashFile(a) != f.hash) changed.push_back(f.rel);
        step("desinstalar", f.rel);
        fs::remove(a, ec); if (ec) failed.push_back(f.rel + " (" + ec.message() + ")"); else J.log("feito\t" + f.rel);
    }
    if (!failed.empty()) { J.end(); r.msg = "Não consegui apagar " + std::to_string(failed.size()) + " arquivo(s); o mod continua registrado."; r.lines = failed; return r; }
    std::set<fs::path> dirs; for (auto& f : m->files) dirs.insert((loc / P(f.rel)).parent_path()); pruneEmpty(m->on ? L.game : L.disabled(), dirs);
    fs::remove_all(L.disabled() / id, ec); fs::remove_all(L.packages() / id, ec);
    std::string name = m->name;
    s.mods.erase(std::remove_if(s.mods.begin(), s.mods.end(), [&](const ModRec& x) { return x.id == id; }), s.mods.end());
    saveState(L, s); J.end();
    r.ok = true; r.msg = "Desinstalado: " + name;
    if (!deleteSettings) r.lines.push_back("As configurações ficaram guardadas para uma próxima instalação.");
    for (auto& c : changed) r.lines.push_back("Tinha sido alterado fora do app: " + c);
    return r;
}

// ================================================================== inventario dos mods gerenciados dentro do jogo
Inventory inventory(const Layout& L, const State& s, const Curated& c) {
    Inventory inv; std::error_code ec; fs::path g = L.game;
    std::set<std::string> seen;
    std::map<std::string, const ModRec*> imported;
    for (auto& m : s.mods) { if (!m.on) { ++inv.offMods; continue; } for (auto& f : m.files) imported[relKey(f.rel)] = &m; }
    std::function<void(const fs::path&, const std::string&, const std::string&)> walk = [&](const fs::path& dir, const std::string& relDir, const std::string& inheritedOwner) {
        std::vector<fs::directory_entry> ents; for (auto& e : fs::directory_iterator(dir, ec)) ents.push_back(e);
        std::sort(ents.begin(), ents.end(), [](auto& a, auto& b) { return a.path() < b.path(); });
        for (auto& e : ents) {
            std::string name = u8(e.path().filename()), rel = relDir.empty() ? name : relDir + "/" + name, k = relKey(rel);
            bool isDir = e.is_directory(ec) && !e.is_symlink(ec);
            if (relDir.empty() && ORIGINAL_ROOT.count(lower(name)) && lower(name) != "commandline.txt") continue;   // x64, 12on7, Redistributables...
            std::string owner = inheritedOwner;
            auto im = imported.find(k);
            if (owner.empty() && im != imported.end()) owner = im->second->name + " (baixado)";
            if (owner.empty()) owner = c.owner(rel);
            if (isDir) {
                if (!owner.empty()) { inv.items.push_back({rel, owner, true, 0}); walk(e.path(), rel, owner); continue; }
                bool container = k == "lml" || (relDir.empty() && false);
                bool hasImported = false; for (auto& kv : imported) if (startsWith(kv.first, k + "/")) hasImported = true;
                if (container || hasImported) { walk(e.path(), rel, ""); if (container) continue; continue; }
                if (!isOriginal(rel)) inv.unmanaged.push_back(rel + "/");
                continue;
            }
            if (owner.empty()) { if (!isOriginal(rel)) inv.unmanaged.push_back(rel); continue; }
            uint64_t sz = e.file_size(ec);
            inv.items.push_back({rel, owner, false, sz}); inv.bytes += sz; inv.owners.insert(owner);
            if (owner.find("(baixado)") != std::string::npos) ++inv.importedFiles; else ++inv.curatedFiles;
            seen.insert(k);
        }
    };
    walk(g, "", "");
    for (auto& kv : imported) if (!seen.count(kv.first)) {   // arquivos de mods baixados fora das pastas percorridas
        for (auto& f : kv.second->files) if (relKey(f.rel) == kv.first) { fs::path a = g / P(f.rel); if (fs::exists(a, ec) && !fs::is_directory(a, ec)) { uint64_t sz = fs::file_size(a, ec); inv.items.push_back({f.rel, kv.second->name + " (baixado)", false, sz}); inv.bytes += sz; ++inv.importedFiles; inv.owners.insert(kv.second->name + " (baixado)"); } }
    }
    return inv;
}
bool hasSnapshot(const Layout& L) { std::error_code ec; return fs::exists(L.snapshot() / "manifesto.txt", ec); }

std::vector<std::string> leftovers(const Layout& L, const State& s, const Curated& c) {
    std::vector<std::string> out; std::error_code ec;
    Inventory inv = inventory(L, s, c);
    for (auto& it : inv.items) if (!it.dir) out.push_back("ainda gerenciado: " + it.rel);
    for (auto& u : inv.unmanaged) {
        std::string k = relKey(u), b = baseOf(k[k.size() - 1] == '/' ? k.substr(0, k.size() - 1) : k);
        bool loaderish = LOADERS.count(b) || extOf(b) == ".asi" || endsWith(b, ".asi.off") || extOf(b) == ".dll" || b == "lml" || b == "scripts" || startsWith(k, "lml/");
        out.push_back(std::string(loaderish ? "carregador/plugin não gerenciado: " : "não reconhecido: ") + u);
    }
    return out;
}

// ================================================================== mods instalados fora do app
static const char* OUTSIDE = "instalado fora do app";   // dono desses arquivos no manifesto: o app guarda e devolve, mas nunca apaga
std::vector<std::string> onlineBlockers(const fs::path& game) {
    static const std::set<std::string> FILES = {"dinput8.dll", "dinput8.dll.off", "version.dll", "scripthookrdr2.dll", "vfs.asi"}, DIRS = {"lml", "mods_desligados"};
    std::vector<std::string> out; std::error_code ec, e2;
    for (auto& e : fs::directory_iterator(game, ec)) {
        std::string name = u8(e.path().filename()), k = lower(name);
        if (!e.is_directory(e2)) { if (FILES.count(k) || extOf(k) == ".asi") out.push_back(name); continue; }
        if (DIRS.count(k)) for (auto& f : fs::recursive_directory_iterator(e.path(), e2)) if (!f.is_directory(e2)) { out.push_back(name); break; }   // pasta vazia nao trava nada
    }
    std::sort(out.begin(), out.end()); return out;
}
static std::string slashes(std::string s) { std::replace(s.begin(), s.end(), '\\', '/'); return s; }
static int addOutside(const fs::path& game, Inventory& inv) {   // poe no inventario o que trava a sessao e nao tem dono
    std::set<std::string> have; for (auto& it : inv.items) have.insert(relKey(it.rel));
    int n = 0; std::error_code ec;
    auto add = [&](const std::string& rel, bool dir) { if (!have.insert(relKey(rel)).second) return; uint64_t sz = dir ? 0 : fs::file_size(game / P(rel), ec); inv.items.push_back({rel, OUTSIDE, dir, sz}); inv.bytes += sz; n += !dir; };
    for (auto& b : onlineBlockers(game)) {
        fs::path p = game / P(b); bool dir = fs::is_directory(p, ec); add(b, dir);
        if (dir) for (auto& f : fs::recursive_directory_iterator(p, ec)) add(b + "/" + slashes(u8(fs::relative(f.path(), p, ec))), f.is_directory(ec));
    }
    return n;
}
// ================================================================== A. salvar dados e desinstalar
static std::string manifestHeader(const Layout& L, const State& s) {
    return "#restauracao\t1\ninstalacao\t" + instIdFor(L.game) + "\njogo\t" + u8(L.game) + "\nversao_jogo\t" + gameStamp(L.game) + "\ndata\t" + nowStr() + "\n";
    (void)s;
}
Result saveAndRemove(Layout& L, State& s, const Curated& c) {
    Result r; std::error_code ec; std::string err;
    if (guardRunning(r)) return r;
    if (s.mode == "guardado") { r.msg = "Os mods já estão guardados. Use \"Restaurar mods\" (a cópia guardada não é substituída)."; return r; }
    std::string why; if (!isGameRoot(L.game, &why)) { r.msg = "Pasta do jogo inválida: " + why; return r; }
    Inventory inv = inventory(L, s, c); int outside = addOutside(L.game, inv);
    int files = 0; for (auto& it : inv.items) if (!it.dir) ++files;
    if (files == 0) { r.msg = "Nenhum mod gerenciado na pasta do jogo."; return r; }
    fs::path snapNew = L.inst / "restauracao.novo", snapOld = L.inst / "restauracao.anterior";
    fs::remove_all(snapNew, ec); fs::create_directories(snapNew / "arquivos", ec);
    // mesmo disco: link fisico (instantaneo, sem ocupar espaco). Outro disco: copia.
    bool link = false;
    { fs::path probe = snapNew / "teste.lnk"; for (auto& it : inv.items) if (!it.dir) { link = sameVolumeLink(L.game / P(it.rel), probe); fs::remove(probe, ec); break; } }
    uint64_t need = link ? (16ull << 20) : inv.bytes + (64ull << 20);
    if (freeBytes(L.inst) < need) { fs::remove_all(snapNew, ec); r.msg = "Pouco espaço livre para guardar os mods (precisa de " + fmtSize(need) + "). Nada foi removido."; return r; }
    Journal J; J.begin(L.journal(), "salvar");
    std::string man = manifestHeader(L, s);
    try {
        for (auto& it : inv.items) {
            if (it.dir) { man += "pasta\t" + clean(it.rel) + "\t" + clean(it.owner) + "\n"; continue; }
            fs::path a = L.game / P(it.rel), b = snapNew / "arquivos" / P(it.rel);
            fs::create_directories(b.parent_path(), ec);
            bool linked = link && sameVolumeLink(a, b);
            if (!linked && !fs::copy_file(a, b, fs::copy_options::overwrite_existing, ec)) throw std::runtime_error("Não consegui guardar " + it.rel + ": " + ec.message());
            std::string h = hashFile(a);
            man += "arq\t" + clean(it.rel) + "\t" + std::to_string(fs::file_size(a, ec)) + "\t" + h + "\t" + (linked ? "link" : "copia") + "\t" + clean(it.owner) + "\n";
            step("guardar", it.rel);
        }
        // confere a copia inteira ANTES de remover qualquer coisa
        for (auto& line : split(man, '\n')) { auto f = split(line, '\t'); if (f.size() < 6 || f[0] != "arq") continue;
            fs::path a = L.game / P(f[1]), b = snapNew / "arquivos" / P(f[1]);
            if (!fs::exists(b, ec) || std::to_string(fs::file_size(b, ec)) != f[2]) throw std::runtime_error("A cópia de " + f[1] + " não conferiu.");
            if (f[4] == "link" ? !fs::equivalent(a, b, ec) : hashFile(b) != f[3]) throw std::runtime_error("A cópia de " + f[1] + " não conferiu."); }
        for (auto& m : s.mods) man += "mod\t" + m.id + "\t" + (m.on ? "1" : "0") + "\t" + std::to_string(m.order) + "\t" + clean(m.name) + "\n";
        if (!writeAtomic(snapNew / "estado.txt", stateText(s)) || !writeAtomic(snapNew / "manifesto.txt", man)) throw std::runtime_error("Não consegui gravar o manifesto.");
        step("trocar_copia");
        fs::remove_all(snapOld, ec);
        if (fs::exists(L.snapshot(), ec)) fs::rename(L.snapshot(), snapOld, ec);
        fs::rename(snapNew, L.snapshot(), ec); if (ec) throw std::runtime_error("Não consegui finalizar a cópia: " + ec.message());
        J.log("copia_pronta");
    } catch (Interrupted&) { J.f.close(); throw; }
    catch (std::exception& ex) { fs::remove_all(snapNew, ec); if (!fs::exists(L.snapshot(), ec) && fs::exists(snapOld, ec)) fs::rename(snapOld, L.snapshot(), ec); J.end(); r.msg = std::string(ex.what()) + " Nada foi removido."; return r; }
    // remove do jogo (o jogo pode ter sido aberto nesse meio tempo)
    std::vector<std::string> removed;
    try {
        if (running()) throw std::runtime_error("O jogo foi aberto.");
        std::set<fs::path> dirs;
        for (auto& line : split(man, '\n')) { auto f = split(line, '\t'); if (f.size() < 6 || f[0] != "arq") continue;
            fs::path a = L.game / P(f[1]), b = L.snapshot() / "arquivos" / P(f[1]);
            if (f[4] == "link" ? !fs::equivalent(a, b, ec) : hashFile(a) != f[3]) throw std::runtime_error(f[1] + " mudou durante a operação.");
            step("remover", f[1]);
            fs::remove(a, ec); if (ec) throw std::runtime_error("Não consegui apagar " + f[1] + " (em uso?): " + ec.message());
            removed.push_back(f[1]); J.log("removido\t" + f[1]); dirs.insert(a.parent_path()); }
        for (auto& it : inv.items) if (it.dir) dirs.insert(L.game / P(it.rel));
        pruneEmpty(L.game, dirs);
        for (auto& rel : removed) if (fs::exists(L.game / P(rel), ec)) throw std::runtime_error(rel + " continua na pasta do jogo.");
        s.mode = "guardado"; s.savedAt = nowStr();
        if (!saveState(L, s)) throw std::runtime_error("Não consegui gravar o estado.");
        J.end(); fs::remove_all(snapOld, ec);
    } catch (Interrupted&) { J.f.close(); throw; }
    catch (std::exception& ex) {
        for (auto& rel : removed) { fs::path b = L.snapshot() / "arquivos" / P(rel), a = L.game / P(rel); fs::create_directories(a.parent_path(), ec); if (!sameVolumeLink(b, a)) fs::copy_file(b, a, ec); }
        for (auto& it : inv.items) if (it.dir) fs::create_directories(L.game / P(it.rel), ec);
        fs::remove_all(L.snapshot(), ec); if (fs::exists(snapOld, ec)) fs::rename(snapOld, L.snapshot(), ec);
        J.end(); s.mode = "normal"; saveState(L, s);
        r.msg = std::string(ex.what()) + " Os mods voltaram para o jogo como estavam."; return r;
    }
    r.ok = true; r.msg = "Mods gerenciados removidos.";
    r.lines.push_back(std::to_string(removed.size()) + " arquivo(s) de " + std::to_string(inv.owners.size()) + " mod(s) guardados para restaurar depois.");
    if (outside) r.lines.push_back(std::to_string(outside) + " arquivo(s) são de mods instalados fora do app.");
    if (inv.offMods) r.lines.push_back(std::to_string(inv.offMods) + " mod(s) baixado(s) desligado(s) já estavam fora do jogo e continuam desligados.");
    for (auto& l : leftovers(L, s, c)) r.lines.push_back("Ficou: " + l);
    return r;
}

Result saveLeftovers(Layout& L, State& s, const Curated& c) {   // devolve e guarda de novo, com as mesmas conferencias; o jogo atualizado nao importa, porque tudo sai em seguida
    if (s.mode == "guardado") { Result r = restore(L, s, true); if (!r.ok) return r; }
    return saveAndRemove(L, s, c);
}

// ================================================================== restaurar
static bool isLog(const std::string& rel) { return extOf(relKey(rel)) == ".log"; }   // o jogo recria os logs sozinho: valem os guardados
static std::vector<std::vector<std::string>> manifestLines(const Layout& L, std::map<std::string, std::string>& hdr) {
    std::vector<std::vector<std::string>> out; std::string t; if (!readText(L.snapshot() / "manifesto.txt", t, 64u << 20)) return out;
    for (auto line : split(t, '\n')) { if (!line.empty() && line.back() == '\r') line.pop_back(); auto f = split(line, '\t'); if (f.size() == 2) hdr[f[0]] = f[1]; else if (!f.empty() && (f[0] == "arq" || f[0] == "pasta")) out.push_back(f); }
    return out;
}
RestoreCheck checkRestore(const Layout& L, const State& s) {
    RestoreCheck c; std::error_code ec;
    if (s.mode != "guardado") { c.error = "Não há mods guardados."; return c; }
    std::string why; if (!isGameRoot(L.game, &why)) { c.error = "Pasta do jogo inválida: " + why; return c; }
    std::map<std::string, std::string> hdr; auto lines = manifestLines(L, hdr);
    if (hdr["#restauracao"] != "1") { c.error = "A cópia de restauração sumiu ou está danificada (manifesto ilegível)."; return c; }
    if (hdr["instalacao"] != instIdFor(L.game)) { c.error = "A cópia guardada é de outra instalação do jogo (" + hdr["jogo"] + ")."; return c; }
    for (auto& f : lines) {
        if (f[0] != "arq" || f.size() < 6) continue; ++c.files;
        fs::path b = L.snapshot() / "arquivos" / P(f[1]);
        if (!fs::exists(b, ec) || std::to_string(fs::file_size(b, ec)) != f[2] || hashFile(b) != f[3]) { c.error = "A cópia de restauração está danificada (" + f[1] + "). Nada foi mudado; a cópia continua guardada."; return c; }
        fs::path a = L.game / P(f[1]);
        if (fs::exists(a, ec) && !isLog(f[1]) && !(fs::equivalent(a, b, ec) || hashFile(a) == f[3])) c.conflicts.push_back(f[1]);
    }
    c.gameChanged = !hdr["versao_jogo"].empty() && hdr["versao_jogo"] != gameStamp(L.game);
    c.ok = c.conflicts.empty();
    if (!c.conflicts.empty()) c.error = std::to_string(c.conflicts.size()) + " arquivo(s) com o mesmo nome apareceram na pasta do jogo depois que os mods foram guardados. Não sobrescrevo: tire esses arquivos e tente de novo.";
    return c;
}
Result restore(Layout& L, State& s, bool acceptGameChange) {
    Result r; std::error_code ec; std::string err;
    if (guardRunning(r)) return r;
    RestoreCheck c = checkRestore(L, s);
    if (!c.ok) { r.msg = c.error; for (auto& x : c.conflicts) r.lines.push_back("Já existe: " + x); return r; }
    if (c.gameChanged && !acceptGameChange) { r.msg = "O jogo mudou desde que os mods foram guardados (provável atualização)."; return r; }
    std::map<std::string, std::string> hdr; auto lines = manifestLines(L, hdr);
    Journal J; J.begin(L.journal(), "restaurar");
    std::vector<std::string> put;
    try {
        if (running()) throw std::runtime_error("O jogo foi aberto.");
        for (auto& f : lines) if (f[0] == "pasta") fs::create_directories(L.game / P(f[1]), ec);
        for (auto& f : lines) {
            if (f[0] != "arq") continue;
            fs::path a = L.game / P(f[1]), b = L.snapshot() / "arquivos" / P(f[1]);
            if (fs::exists(a, ec)) { if (!isLog(f[1]) || fs::equivalent(a, b, ec) || hashFile(a) == f[3]) continue; fs::remove(a, ec); }   // identico ao guardado (conferido acima)
            fs::create_directories(a.parent_path(), ec);
            step("restaurar", f[1]);
            if (!sameVolumeLink(b, a)) { if (!fs::copy_file(b, a, ec)) throw std::runtime_error("Não consegui pôr de volta " + f[1] + ": " + ec.message()); }
            put.push_back(f[1]); J.log("posto\t" + f[1]);
        }
        for (auto& f : lines) if (f[0] == "arq") { fs::path a = L.game / P(f[1]); if (!fs::exists(a, ec) || std::to_string(fs::file_size(a, ec)) != f[2]) throw std::runtime_error("Conferência falhou em " + f[1] + "."); }
        s.mode = "normal"; s.savedAt.clear();
        if (!saveState(L, s)) throw std::runtime_error("Não consegui gravar o estado.");
        J.log("ok"); fs::remove_all(L.snapshot(), ec); J.end();
    } catch (Interrupted&) { J.f.close(); throw; }
    catch (std::exception& ex) {
        std::set<fs::path> dirs;
        for (auto& rel : put) { fs::path a = L.game / P(rel), b = L.snapshot() / "arquivos" / P(rel); if (fs::equivalent(a, b, ec) || hashFile(a) == hashFile(b)) fs::remove(a, ec); dirs.insert(a.parent_path()); }
        pruneEmpty(L.game, dirs);
        s.mode = "guardado"; saveState(L, s); J.end();
        r.msg = std::string(ex.what()) + " Desfeito; a cópia continua guardada para tentar de novo."; return r;
    }
    r.ok = true; r.msg = "Mods restaurados.";
    r.lines.push_back(std::to_string(put.size()) + " arquivo(s) de volta, com as configurações e os mods desligados como estavam.");
    if (c.gameChanged) r.lines.push_back("Atenção: o jogo foi atualizado; ScriptHook e plugins podem precisar de versão nova.");
    return r;
}

// ================================================================== B. desinstalar para sempre
Result removeForever(Layout& L, State& s, const Curated& c) {
    Result r; std::error_code ec;
    if (guardRunning(r)) return r;
    Inventory inv = inventory(L, s, c);
    Journal J; J.begin(L.journal(), "apagar");
    std::vector<std::string> failed; int n = 0; std::set<fs::path> dirs;
    for (auto& it : inv.items) {
        if (it.dir) { dirs.insert(L.game / P(it.rel)); continue; }
        fs::path a = L.game / P(it.rel);
        if (running()) { failed.push_back("o jogo foi aberto"); break; }
        step("apagar", it.rel);
        fs::remove(a, ec); if (ec) failed.push_back(it.rel + " (" + ec.message() + ")"); else { ++n; J.log("apagado\t" + it.rel); dirs.insert(a.parent_path()); }
    }
    pruneEmpty(L.game, dirs);
    if (!failed.empty()) { r.msg = "Não consegui apagar tudo. A cópia de restauração e as configurações NÃO foram apagadas."; r.lines = failed; J.end(); return r; }
    Inventory after = inventory(L, s, c); int left = 0; for (auto& it : after.items) if (!it.dir) ++left;
    if (left) { r.msg = "Sobraram " + std::to_string(left) + " arquivo(s) gerenciados. Nada de configuração foi apagado."; J.end(); return r; }
    J.log("jogo_limpo");
    // o que foi instalado fora do app volta para o jogo antes de a copia ser apagada
    if (hasSnapshot(L)) {
        std::map<std::string, std::string> hdr; auto lines = manifestLines(L, hdr);
        for (auto& f : lines) if (f.back() == OUTSIDE && c.owner(f[1]).empty()) {
            fs::path a = L.game / P(f[1]), b = L.snapshot() / "arquivos" / P(f[1]);
            if (f[0] == "pasta") { fs::create_directories(a, ec); continue; }
            if (fs::exists(a, ec)) continue;
            fs::create_directories(a.parent_path(), ec);
            if (!sameVolumeLink(b, a) && !fs::copy_file(b, a, ec)) { r.msg = "Não consegui pôr de volta " + f[1] + ": " + ec.message(); J.end(); return r; }
        }
    }
    step("descartar");
    for (auto d : {L.snapshot(), L.inst / "restauracao.novo", L.inst / "restauracao.anterior", L.disabled(), L.packages(), L.settings(), L.staging(), L.backups()}) fs::remove_all(d, ec);
    int dropped = (int)s.mods.size();
    s.mods.clear(); s.mode = "normal"; s.savedAt.clear(); saveState(L, s); J.end();
    r.ok = true; r.msg = "Mods gerenciados removidos.";
    r.lines.push_back(std::to_string(n) + " arquivo(s) apagado(s) da pasta do jogo.");
    if (dropped) r.lines.push_back(std::to_string(dropped) + " mod(s) baixado(s) esquecido(s); os originais na Pasta de mods continuam lá.");
    r.lines.push_back("Configurações e cópia de restauração apagadas.");
    for (auto& l : leftovers(L, s, c)) r.lines.push_back("Ficou: " + l);
    return r;
}

// ================================================================== recuperar depois de uma queda
Result recover(Layout& L, State& s) {
    Result r; std::error_code ec; std::string err;
    auto J = readJournal(L.journal()); if (J.empty()) { r.ok = true; return r; }
    std::string op = J[0][0];
    auto has = [&](const std::string& tag) { for (auto& l : J) if (!l.empty() && l[0] == tag) return true; return false; };
    loadState(L, s);
    if (op == "instalar") {   // desfaz: tira o que foi gravado (se ainda for o mesmo arquivo) e devolve a versao velha
        std::string opid = J[0].size() > 2 ? J[0][2] : "";
        std::set<fs::path> dirs;
        for (auto& l : J) {
            if (l[0] == "feito" && l.size() >= 3) { fs::path d = L.game / P(l[1]); if (hashFile(d) == l[2]) fs::remove(d, ec); dirs.insert(d.parent_path()); }
            if (l[0] == "gravando" && l.size() >= 2) { fs::path d = L.game / P(l[1]); fs::path t = d; t += ".mmtmp"; fs::remove(t, ec); dirs.insert(d.parent_path()); }
        }
        pruneEmpty(L.game, dirs);
        for (auto& m : s.mods) if (!opid.empty()) for (auto& f : m.files) { fs::path b = L.backups() / opid / P(f.rel); if (fs::exists(b, ec)) moveFile(b, (m.on ? L.game : L.disabled() / m.id) / P(f.rel), err); }
        fs::remove_all(L.backups() / opid, ec); fs::remove_all(L.staging(), ec);
        r.msg = "Uma instalação tinha sido interrompida e foi desfeita.";
    } else if (op == "ligar" || op == "desligar") {   // termina o movimento
        ModRec* m = J[0].size() > 1 ? s.find(J[0][1]) : nullptr; bool on = op == "ligar";
        if (m) { for (auto& f : m->files) { fs::path a = (on ? L.disabled() / m->id : L.game) / P(f.rel), b = (on ? L.game : L.disabled() / m->id) / P(f.rel); if (fs::exists(a, ec) && !fs::exists(b, ec)) moveFile(a, b, err); } m->on = on; saveState(L, s); }
        r.msg = std::string("Uma operação de ") + (on ? "ligar" : "desligar") + " foi terminada.";
    } else if (op == "desinstalar") {
        std::string id = J[0].size() > 1 ? J[0][1] : ""; ModRec* m = s.find(id);
        if (m) { fs::path loc = m->on ? L.game : L.disabled() / id; for (auto& f : m->files) fs::remove(loc / P(f.rel), ec); fs::remove_all(L.disabled() / id, ec); fs::remove_all(L.packages() / id, ec);
            s.mods.erase(std::remove_if(s.mods.begin(), s.mods.end(), [&](const ModRec& x) { return x.id == id; }), s.mods.end()); saveState(L, s); }
        r.msg = "Uma desinstalação interrompida foi terminada.";
    } else if (op == "salvar") {   // desfaz: devolve o que ja tinha saido e joga fora a copia nova
        fs::path snapNew = L.inst / "restauracao.novo", snapOld = L.inst / "restauracao.anterior";
        fs::path snap = has("copia_pronta") ? L.snapshot() : snapNew;
        for (auto& l : J) if (l[0] == "removido" && l.size() >= 2) { fs::path a = L.game / P(l[1]), b = snap / "arquivos" / P(l[1]); if (!fs::exists(a, ec) && fs::exists(b, ec)) { fs::create_directories(a.parent_path(), ec); if (!sameVolumeLink(b, a)) fs::copy_file(b, a, ec); } }
        std::map<std::string, std::string> hdr;
        if (has("copia_pronta")) { auto lines = manifestLines(L, hdr); for (auto& f : lines) if (f[0] == "pasta") fs::create_directories(L.game / P(f[1]), ec); }
        // so joga fora a copia se tudo voltou mesmo
        bool all = true; if (has("copia_pronta")) { auto lines = manifestLines(L, hdr); for (auto& f : lines) if (f[0] == "arq" && !fs::exists(L.game / P(f[1]), ec)) all = false; }
        if (all) { if (has("copia_pronta")) fs::remove_all(L.snapshot(), ec); fs::remove_all(snapNew, ec); if (fs::exists(snapOld, ec) && !fs::exists(L.snapshot(), ec)) fs::rename(snapOld, L.snapshot(), ec); s.mode = "normal"; saveState(L, s); r.msg = "\"Salvar dados e desinstalar\" tinha sido interrompido. Os mods voltaram para o jogo como estavam."; }
        else { r.ok = false; r.msg = "\"Salvar dados e desinstalar\" foi interrompido e não consegui devolver tudo. A cópia continua guardada."; fs::remove(L.journal(), ec); return r; }
    } else if (op == "restaurar") {   // desfaz: tira o que ja tinha voltado, mantem a copia
        if (has("ok")) { fs::remove_all(L.snapshot(), ec); s.mode = "normal"; saveState(L, s); r.msg = "A restauração tinha terminado."; }
        else { std::set<fs::path> dirs;
            for (auto& l : J) if (l[0] == "posto" && l.size() >= 2) { fs::path a = L.game / P(l[1]), b = L.snapshot() / "arquivos" / P(l[1]); if (fs::exists(b, ec) && (fs::equivalent(a, b, ec) || hashFile(a) == hashFile(b))) fs::remove(a, ec); dirs.insert(a.parent_path()); }
            pruneEmpty(L.game, dirs); s.mode = "guardado"; saveState(L, s); r.msg = "Uma restauração foi interrompida e desfeita. A cópia continua guardada: use \"Restaurar mods\" de novo."; }
    } else if (op == "apagar") {   // continua: a intencao era apagar
        fs::remove(L.journal(), ec);
        Curated none; (void)none;
        r.msg = "\"Desinstalar para sempre\" tinha sido interrompido. Use de novo para terminar.";
        r.ok = true; return r;
    }
    fs::remove(L.journal(), ec);
    r.ok = true; return r;
}
}  // namespace mm

// ================================================================== copia pirata
namespace mm {
PirateInfo detectPirate(const fs::path& game) {
    PirateInfo p; std::error_code ec;
    // marcadores de crack/emulador que um jogo comprado nao tem (a Rockstar, a Steam e a Epic nao instalam nada disso)
    static const char* M[] = {"EMP.dll", "steam_emu.ini", "steam_settings", "ColdClientLoader.ini", "SmartSteamEmu.ini", "cream_api.ini", "OnlineFix.ini", "OnlineFix64.dll",
                              "CODEX.ini", "rld.ini", "3DMGAME.ini", "steam_api64.cdx", "EMPRESS.ini", "steam_interfaces.txt", "local_save.txt", "Goldberg SteamEmu Saves"};
    for (auto m : M) if (fs::exists(game / m, ec)) p.markers.push_back(m);
    p.pirate = !p.markers.empty();
    return p;
}

// ================================================================== JSON minimo
static const Json kNull;
const Json& Json::operator[](const std::string& k) const { if (t == Obj) for (auto& kv : o) if (kv.first == k) return kv.second; return kNull; }
const Json& Json::operator[](size_t i) const { return t == Arr && i < a.size() ? a[i] : kNull; }
std::string Json::str() const { if (t == Str) return s; if (t == Num) { char b[32]; snprintf(b, sizeof b, "%.15g", n); return b; } if (t == Bool) return b ? "true" : "false"; return ""; }
double Json::num() const { if (t == Num) return n; if (t == Str) return atof(s.c_str()); return 0; }
struct JP {
    const std::string& s; size_t i = 0; bool ok = true; int depth = 0;
    explicit JP(const std::string& x) : s(x) {}
    void ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i; }
    static void putU(std::string& o, uint32_t u) { if (u < 0x80) o += char(u); else if (u < 0x800) { o += char(0xC0 | (u >> 6)); o += char(0x80 | (u & 63)); } else if (u < 0x10000) { o += char(0xE0 | (u >> 12)); o += char(0x80 | ((u >> 6) & 63)); o += char(0x80 | (u & 63)); } else { o += char(0xF0 | (u >> 18)); o += char(0x80 | ((u >> 12) & 63)); o += char(0x80 | ((u >> 6) & 63)); o += char(0x80 | (u & 63)); } }
    std::string str() {
        std::string o; ++i;
        while (i < s.size() && s[i] != '"') {
            char c = s[i++];
            if (c != '\\') { o += c; continue; }
            if (i >= s.size()) { ok = false; break; }
            char e = s[i++];
            switch (e) { case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break;
                case 'u': { if (i + 4 > s.size()) { ok = false; return o; } uint32_t u = (uint32_t)strtoul(s.substr(i, 4).c_str(), nullptr, 16); i += 4;
                    if (u >= 0xD800 && u < 0xDC00 && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') { uint32_t lo = (uint32_t)strtoul(s.substr(i + 2, 4).c_str(), nullptr, 16); i += 6; u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); }
                    putU(o, u); break; }
                default: o += e; }
        }
        if (i < s.size()) ++i; else ok = false;
        return o;
    }
    Json val() {
        Json j; ws(); if (i >= s.size() || ++depth > 64) { ok = false; return j; }
        char c = s[i];
        if (c == '{') { j.t = Json::Obj; ++i; ws(); if (i < s.size() && s[i] == '}') { ++i; --depth; return j; }
            while (ok && i < s.size()) { ws(); if (i >= s.size() || s[i] != '"') { ok = false; break; } std::string k = str(); ws(); if (i >= s.size() || s[i] != ':') { ok = false; break; } ++i; j.o.push_back({k, val()}); ws(); if (i < s.size() && s[i] == ',') { ++i; continue; } if (i < s.size() && s[i] == '}') { ++i; break; } ok = false; } }
        else if (c == '[') { j.t = Json::Arr; ++i; ws(); if (i < s.size() && s[i] == ']') { ++i; --depth; return j; }
            while (ok && i < s.size()) { j.a.push_back(val()); ws(); if (i < s.size() && s[i] == ',') { ++i; continue; } if (i < s.size() && s[i] == ']') { ++i; break; } ok = false; } }
        else if (c == '"') { j.t = Json::Str; j.s = str(); }
        else if (s.compare(i, 4, "true") == 0) { j.t = Json::Bool; j.b = true; i += 4; }
        else if (s.compare(i, 5, "false") == 0) { j.t = Json::Bool; i += 5; }
        else if (s.compare(i, 4, "null") == 0) { i += 4; }
        else { char* end = nullptr; j.n = strtod(s.c_str() + i, &end); if (end == s.c_str() + i) ok = false; else { j.t = Json::Num; i = end - s.c_str(); } }
        --depth; return j;
    }
};
Json parseJson(const std::string& text, bool* ok) { JP p(text); Json j = p.val(); if (ok) *ok = p.ok; return j; }

// ================================================================== precos
static std::string money(double v, const std::string& cur) {
    char b[48]; long long cents = (long long)(v * 100 + 0.5);
    if (cur == "BRL") { snprintf(b, sizeof b, "R$ %lld,%02lld", cents / 100, cents % 100); return b; }
    snprintf(b, sizeof b, "US$ %lld.%02lld", cents / 100, cents % 100); return b;
}
bool parseSteamPrice(const std::string& js, const std::string& appid, Price& out) {
    bool ok = false; Json j = parseJson(js, &ok); if (!ok) return false;
    const Json& d = j[appid]; if (!d["success"].b) return false;
    const Json& po = d["data"]["price_overview"]; if (po.t != Json::Obj) return false;
    out.store = "Steam (Brasil)"; out.currency = po["currency"].str();
    out.value = po["final"].num() / 100.0; out.discount = (int)po["discount_percent"].num();
    out.price = po["final_formatted"].str(); if (out.price.empty()) out.price = money(out.value, out.currency);
    double ini = po["initial"].num() / 100.0; out.regular = ini > out.value ? money(ini, out.currency) : "";
    out.link = "https://store.steampowered.com/app/" + appid + "/";
    return true;
}
std::map<std::string, std::string> parseStores(const std::string& js) {
    std::map<std::string, std::string> m; Json j = parseJson(js);
    for (auto& s : j.a) { std::string id = s["storeID"].str(), nm = s["storeName"].str(); if (!id.empty() && !nm.empty()) m[id] = nm; }
    return m;
}
std::string parseCheapSharkGameId(const std::string& js) { Json j = parseJson(js); return j[0]["gameID"].str(); }
std::vector<Price> parseCheapSharkDeals(const std::string& js, const std::map<std::string, std::string>& stores, std::string* lowestEver) {
    std::vector<Price> v; Json j = parseJson(js);
    if (lowestEver) { const Json& c = j["cheapestPriceEver"]; *lowestEver = c.t == Json::Obj ? money(c["price"].num(), "USD") : ""; }
    for (auto& d : j["deals"].a) {
        Price p; std::string sid = d["storeID"].str(); auto it = stores.find(sid); p.store = it != stores.end() ? it->second : "Loja " + sid;
        p.currency = "USD"; p.value = d["price"].num(); p.price = money(p.value, "USD");
        double reg = d["retailPrice"].num(); p.regular = reg > p.value + 0.001 ? money(reg, "USD") : "";
        p.discount = (int)(d["savings"].num() + 0.5);
        std::string id = d["dealID"].str(); if (id.empty()) continue;
        std::string enc; for (unsigned char c : id) { if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '%') enc += (char)c; else { char h[4]; snprintf(h, sizeof h, "%%%02X", c); enc += h; } }
        p.link = "https://www.cheapshark.com/redirect?dealID=" + enc;   // condicao da API: usar o link da CheapShark
        v.push_back(p);
    }
    std::sort(v.begin(), v.end(), [](const Price& a, const Price& b) { return a.value < b.value; });
    return v;
}
}  // namespace mm
