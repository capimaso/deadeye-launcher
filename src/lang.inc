// ============================================================ idiomas
// Os textos ficam em portugues no codigo. src/lang.txt (embutido no exe) traz as traducoes, uma frase por bloco:
//   = texto em portugues      depois "en ", "es ", "fr ", "de " e a traducao; \n e \r como no C; {} = parte variavel
//   ({1}, {2}... na traducao quando a ordem muda).
// T(): texto fixo.  F(): frase com partes variaveis.  TR(): mensagem pronta do nucleo, reconhecida pelo modelo da secao [nucleo].
// "contexto|TEXTO" separa sentidos da mesma palavra ("mod|PRONTO" = pronto para instalar; "PRONTO" = terminou).
// Texto sem traducao aparece em portugues. tests/check_lang.py confere se falta alguma frase.
#include <unordered_map>
enum Lang { LANG_EN, LANG_PT, LANG_ES, LANG_FR, LANG_DE, LANG_N };
static const char* LANG_CODE[LANG_N] = {"en", "pt", "es", "fr", "de"};
static const wchar_t* LANG_NAME[LANG_N] = {L"English", L"Português (Brasil)", L"Español", L"Français", L"Deutsch"};
static Lang gLang = LANG_EN;
struct Phrase { std::wstring s[LANG_N]; };
struct Pattern { std::vector<std::wstring> lit; size_t weight = 0; const Phrase* p = nullptr; };
static std::unordered_map<std::wstring, Phrase> gPhrases, gCorePhrases;
static std::vector<Pattern> gPatterns;

static std::vector<std::wstring> splitHoles(const std::wstring& s) {
    std::vector<std::wstring> v; size_t a = 0, b;
    while ((b = s.find(L"{}", a)) != std::wstring::npos) { v.push_back(s.substr(a, b - a)); a = b + 2; }
    v.push_back(s.substr(a)); return v;
}
static void loadPhrases(const char* data, size_t n) {
    std::wstring all; { int w = MultiByteToWideChar(CP_UTF8, 0, data, (int)n, nullptr, 0); all.resize(w); if (w) MultiByteToWideChar(CP_UTF8, 0, data, (int)n, &all[0], w); }
    bool core = false; Phrase cur; bool have = false;
    auto flush = [&] { if (have) (core ? gCorePhrases : gPhrases)[cur.s[LANG_PT]] = cur; cur = Phrase(); have = false; };
    for (size_t a = 0; a < all.size();) {
        size_t e = all.find(L'\n', a); if (e == std::wstring::npos) e = all.size();
        std::wstring line = all.substr(a, e - a); a = e + 1; if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty() || line[0] == L'#') continue;
        if (line == L"[nucleo]") { flush(); core = true; continue; }
        size_t k = line[0] == L'=' ? 2 : 3; if (line.size() < k) continue;
        std::wstring t; for (size_t i = k; i < line.size(); ++i) { if (line[i] == L'\\' && i + 1 < line.size()) { wchar_t c = line[++i]; t += c == L'n' ? L'\n' : c == L'r' ? L'\r' : c; } else t += line[i]; }
        if (line[0] == L'=') { flush(); cur.s[LANG_PT] = t; have = true; continue; }
        for (int l = 0; l < LANG_N; ++l) if (line[0] == (wchar_t)LANG_CODE[l][0] && line[1] == (wchar_t)LANG_CODE[l][1]) cur.s[l] = t;
    }
    flush();
    for (auto& kv : gCorePhrases) { Pattern p; p.lit = splitHoles(kv.first); if (p.lit.size() < 2) continue; for (auto& x : p.lit) p.weight += x.size(); p.p = &kv.second; gPatterns.push_back(p); }
    std::sort(gPatterns.begin(), gPatterns.end(), [](const Pattern& a, const Pattern& b) { return a.weight != b.weight ? a.weight > b.weight : a.p->s[LANG_PT] < b.p->s[LANG_PT]; });   // o modelo mais especifico primeiro
}
static const wchar_t* TL(Lang l, const wchar_t* s) {
    if (!s) return s;
    const wchar_t* bar = wcschr(s, L'|'); const wchar_t* pt = bar ? bar + 1 : s;   // "mod|PRONTO": o que vem antes da barra so separa sentidos
    if (l == LANG_PT) return pt;
    auto it = gPhrases.find(s); return it == gPhrases.end() || it->second.s[l].empty() ? pt : it->second.s[l].c_str();
}
static const wchar_t* T(const wchar_t* s) { return TL(gLang, s); }
static std::wstring fill(const std::wstring& f, const std::vector<std::wstring>& a) {
    std::wstring o; size_t next = 0;
    for (size_t i = 0; i < f.size(); ++i) {
        if (f[i] == L'{' && i + 1 < f.size() && f[i + 1] == L'}') { if (next < a.size()) o += a[next]; ++next; ++i; continue; }
        if (f[i] == L'{' && i + 2 < f.size() && f[i + 1] >= L'1' && f[i + 1] <= L'9' && f[i + 2] == L'}') { size_t k = f[i + 1] - L'1'; if (k < a.size()) o += a[k]; i += 2; continue; }
        o += f[i];
    }
    return o;
}
static std::wstring F(const wchar_t* s, const std::vector<std::wstring>& a) { return fill(T(s), a); }
static bool matchHoles(const std::vector<std::wstring>& lit, const std::wstring& s, std::vector<std::wstring>& cap) {
    cap.clear(); const std::wstring &first = lit.front(), &last = lit.back();
    if (s.size() < first.size() + last.size() || s.compare(0, first.size(), first) || s.compare(s.size() - last.size(), last.size(), last)) return false;
    size_t a = first.size(), end = s.size() - last.size();
    for (size_t k = 1; k + 1 < lit.size(); ++k) { size_t b = s.find(lit[k], a); if (b == std::wstring::npos || b + lit[k].size() > end) return false; cap.push_back(s.substr(a, b - a)); a = b + lit[k].size(); }
    cap.push_back(s.substr(a, end - a)); return true;
}
static std::wstring TR(const std::wstring& s, int depth = 0) {   // as partes variaveis podem ser outra mensagem ("Falha ao preparar: ZIP com senha")
    if (gLang == LANG_PT || s.empty()) return s;
    auto it = gCorePhrases.find(s); if (it != gCorePhrases.end() && !it->second.s[gLang].empty()) return it->second.s[gLang];
    if (depth > 4) return s;
    std::vector<std::wstring> cap;
    for (auto& p : gPatterns) if (!p.p->s[gLang].empty() && matchHoles(p.lit, s, cap)) { for (auto& c : cap) c = TR(c, depth + 1); return fill(p.p->s[gLang], cap); }
    return s;
}
static void initPhrases() {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_LANG), RT_RCDATA); if (!r) return;
    loadPhrases((const char*)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r));
}
