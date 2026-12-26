// DeadEye Launcher - janela no estilo dos menus do Red Dead Redemption 2.
// Win32 + GDI puro: sem navegador embutido, sem .NET. Fica parado (0% de CPU) quando nada anima;
// o timer de animacao so existe enquanto alguma animacao esta em andamento.
// Executa as opcoes do INSTALAR.bat (mesma pasta) no modo "gui", sem janela de console.
#define _CRT_RAND_S
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <filesystem>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <ctime>
#include <memory>
#include <set>
#include <sstream>
#include "resource.h"
#include "version.h"

#include "lang.inc"   // T(), F() e TR(): textos no idioma escolhido

// ============================================================ dados
enum Kind { K_NONE, K_ASI, K_LML, K_BASE, K_GLOBAL, K_RDO, K_WHY, K_CLOTHOFF, K_FOLDER, K_MARK, K_PRIVATE, K_DYN, K_RESTORE, K_REMOVEALL, K_SESSION, K_GUEST, K_LANG, K_FIND, K_PERSON, K_NOTE };
struct Act { const wchar_t* label; const char* op; };
struct Item {
    const wchar_t* section;   // nao-nulo = comeca uma secao
    const wchar_t* name;
    const wchar_t* desc;
    Kind kind; const wchar_t* probe;
    Act acts[3];
    bool confirmCloth;
    const wchar_t* tag;       // "TESTE", "OBRIGATÓRIO"...
    const char* marker;       // K_MARK: texto que so existe no arquivo quando a mudanca esta aplicada
    int dyn = -1;             // K_DYN: indice do mod baixado
};

static const Item CURATED[] = {
    {L"GERAL", L"Desligar todos os mods", L"Desliga o carregador de mods (dinput8.dll vira .off). O jogo abre limpo, como se não tivesse mod nenhum. Nada é apagado: use \"Ligar todos de novo\" para voltar.\n\nPara jogar o Red Dead Online, use \"Desinstalar todos\", que tira os arquivos da pasta do jogo.", K_GLOBAL, nullptr, {{L"DESLIGAR TODOS", "D"}}, false, nullptr},
    {nullptr, L"Ligar todos de novo", L"Religa o carregador de mods depois de um \"Desligar todos\". Os mods voltam exatamente como estavam.", K_GLOBAL, nullptr, {{L"LIGAR TODOS", "L"}}, false, nullptr},
    {nullptr, L"Desinstalar todos", L"Tira da pasta do jogo os mods gerenciados: os da lista acima, os baixados, o ScriptHook e os carregadores. Salvar os dados tira também os mods instalados fora do app. Arquivos que não são de mods ficam.\n\nSalvar dados e desinstalar: guarda uma cópia exata (versões, configurações, quais estavam desligados) para \"Restaurar mods\" depois, por exemplo para jogar o Red Dead Online.\nDesinstalar para sempre: apaga os mods e as configurações deles.", K_REMOVEALL, nullptr, {{L"DESINSTALAR TODOS", "#remover"}}, false, L"ONLINE"},
    {nullptr, L"Instalar todos", L"Instala de novo os mods da lista principal a partir dos arquivos guardados no HD (menos o WhyEm's DLC e o Immersive Scenarios). As configurações desses mods voltam ao padrão.\n\nPara pôr de volta o que foi guardado por \"Desinstalar todos\", use \"Restaurar mods\", que aparece no topo.", K_NONE, nullptr, {{L"INSTALAR TODOS", "T"}}, false, nullptr},

    {L"MODS PRINCIPAIS", L"Base: ScriptHook + Lenny's Mod Loader", L"ScriptHookRDR2 V2, o carregador de ASI e o Lenny's Mod Loader. Quase todos os outros mods dependem disto: instale primeiro.", K_BASE, L"vfs.asi", {{L"INSTALAR", "1"}}, false, L"OBRIGATÓRIO"},
    {nullptr, L"Crime and Law", L"Reequilibra a lei e os caçadores de recompensa.\n\nAtenção: ele muda o valor dos crimes. \"Perturbação da paz\" passa a valer $500 quando você não tem recompensa, e é esse crime que o jogo usa nos bloqueios de cidade.", K_LML, L"crime_law", {{L"INSTALAR", "2"}, {L"LIGAR", "+2"}}, false, nullptr},
    {nullptr, L"Ped Damage Overhaul", L"Tiros com reações mais realistas: quem é atingido sangra, cai, se arrasta e reage ao ferimento em vez de só morrer.", K_ASI, L"PedDamageOverhaul", {{L"INSTALAR", "3"}, {L"LIGAR", "+3"}}, false, nullptr},
    {nullptr, L"Immersive Scenarios", L"Animações e cenas extras dos NPCs pelo mundo. Você tinha achado ruim, por isso ele fica fora do \"Instalar todos\".", K_LML, L"Immersive Scenarios", {{L"INSTALAR", "4"}, {L"LIGAR", "+4"}}, false, nullptr},
    {nullptr, L"Bank Robbery", L"Permite assaltar os bancos.\n\nAtenção: ele atrapalha as missões de banco da história (dá pra ficar preso no cofre). Desligue antes dessas missões e ligue de novo depois. Por isso ele é o único dos principais que ainda tem DESLIGAR.", K_ASI, L"BankRobbery", {{L"INSTALAR", "5"}, {L"LIGAR", "+5"}, {L"DESLIGAR", "-5"}}, false, nullptr},
    {nullptr, L"Dynamic Seasons", L"Estações do ano que mudam com o tempo: inverno, primavera, verão e outono. A troca de estação só aparece depois de reiniciar o jogo.", K_ASI, L"Seasons", {{L"INSTALAR", "6"}, {L"LIGAR", "+6"}}, false, nullptr},
    {nullptr, L"Collectible Markers", L"Marca os coletáveis no mapa. No seu jogo: F7 ou segurar LB + baixo.", K_ASI, L"CollectibleMarkers", {{L"INSTALAR", "7"}, {L"LIGAR", "+7"}}, false, nullptr},
    {nullptr, L"Stash That Lantern", L"Deixa guardar a lamparina em vez de ela ficar pendurada o tempo todo.", K_ASI, L"STLR", {{L"INSTALAR", "8"}, {L"LIGAR", "+8"}}, false, nullptr},

    {L"ROUPAS · UM POR VEZ", L"RDO Improvements completo", L"Roupas, acessórios, anéis, selas, cavalos e armas do Red Dead Online no modo história.\n\nAntes de trocar o mod de roupa: no jogo, vista uma roupa ORIGINAL e salve.", K_RDO, nullptr, {{L"INSTALAR", "9"}}, true, nullptr},
    {nullptr, L"RDO quase completo", L"Reserva: o RDO Improvements sem os objetos do Online. Use se o completo der problema.", K_RDO, nullptr, {{L"INSTALAR", "O"}}, true, L"RESERVA"},
    {nullptr, L"RDO só visual", L"Reserva: só roupas, anéis e cabelos do RDO, sem cavalos e armas.", K_RDO, nullptr, {{L"INSTALAR", "V"}}, true, L"RESERVA"},
    {nullptr, L"WhyEm's DLC", L"Só roupas do Online (3 GB). Desliga o RDO Improvements, porque os dois não funcionam juntos.", K_WHY, nullptr, {{L"INSTALAR", "10"}}, true, nullptr},
    {nullptr, L"Desligar o mod de roupas", L"Desliga o RDO Improvements e o WhyEm's. Os outros mods continuam ligados. Nada é apagado.", K_CLOTHOFF, nullptr, {{L"DESLIGAR ROUPAS", "0"}}, true, nullptr},

    {L"AJUSTES E EXTRAS", L"Fast Startup", L"Pula as telas de abertura e entra direto no modo história.", K_ASI, L"FastStartup", {{L"INSTALAR", "11"}, {L"LIGAR", "+11"}, {L"DESLIGAR", "-11"}}, false, nullptr},
    {nullptr, L"Navy com recarga rápida", L"O revólver da Marinha recarrega em 2 s em vez de 2,7 s. Precisa do RDO ligado.", K_MARK, L"lml\\Red Dead Online Improvements\\data\\weapon_revolver_navy.ymt", {{L"INSTALAR", "12"}, {L"VOLTAR AO ORIGINAL", "-12"}}, false, nullptr, "AnimReloadRate value=\"2.12500000\""},
    {nullptr, L"Tocha no inventário", L"A tocha fica guardada no inventário em vez de cair quando você a pega de novo. Precisa do RDO ligado.", K_MARK, L"lml\\Red Dead Online Improvements\\weapons.ymt", {{L"INSTALAR", "13"}, {L"VOLTAR AO ORIGINAL", "-13"}}, false, nullptr, "<AnimationLookupHash>weapon_thrown_dynamite</AnimationLookupHash>"},
    {nullptr, L"Honor PLUS", L"Mostra a honra em número e quanto você ganha ou perde a cada ação.", K_ASI, L"HonorAwareness", {{L"INSTALAR", "14"}, {L"DESLIGAR", "-14"}}, false, nullptr},
    {nullptr, L"Inimigo caído morre em 2 s", L"Com o Ped Damage, quem cai ferido morre em 2 segundos em vez de agonizar por 40. Assim as missões não esperam a pessoa morrer.", K_MARK, L"PedDamageOverhaul.ini", {{L"INSTALAR", "15"}, {L"VOLTAR AOS 40 S", "-15"}}, false, nullptr, "MaximumDyingStateTime = 2000\r"},
    {nullptr, L"Masked", L"De máscara ou com a bandana levantada, a lei não te identifica e você não ganha recompensa no seu nome.", K_ASI, L"Masked", {{L"INSTALAR", "16"}, {L"DESLIGAR", "-16"}}, false, nullptr},
    {nullptr, L"Sem atirador invisível", L"Tira o atirador que mata o Arthur na hora em New Austin e em Guarma. A lei continua atenta a você.", K_ASI, L"NoOutOfBoundsSnipers", {{L"INSTALAR", "17"}, {L"DESLIGAR", "-17"}}, false, nullptr},
    {nullptr, L"Suçuarana perfeita", L"F10 a pé cria uma suçuarana morta, com pele perfeita, na sua frente. Era só para repor a pele que o jogo levou.", K_ASI, L"PeleSucuarana", {{L"INSTALAR", "18"}, {L"DESLIGAR", "-18"}}, false, L"TESTE"},
    {nullptr, L"Fence sem itens de gangue", L"Tira do receptador os itens e armas de gangue compráveis e remove a faca de arremesso do Javier do seu inventário.", K_ASI, L"SemFacaJavier", {{L"INSTALAR", "19"}, {L"VOLTAR AO ORIGINAL", "-19"}}, false, nullptr},
    {nullptr, L"Honra sempre no máximo", L"Desliga o sistema de honra: ela fica sempre no máximo.", K_ASI, L"AlwaysMaxHonor", {{L"INSTALAR", "20"}, {L"DESLIGAR", "-20"}}, false, nullptr},
    {nullptr, L"No Wanted in Blackwater", L"O seu mod: sem Pinkertons \"por GPS\" na área proibida de Blackwater, reconhecimento só quando a lei te vê, volta para perto de onde você salvou e viagem do acampamento para Armadillo e Tumbleweed.\n\nO seu .ini é mantido ao reinstalar.", K_ASI, L"NoWantedInBlackwater", {{L"INSTALAR", "21"}, {L"DESLIGAR", "-21"}}, false, L"TESTE"},

    {L"RED DEAD ONLINE", L"Sessão privada", L"Cria uma sessão privada do Red Dead Online por arquivo: o startup.meta na pasta x64\\data do jogo, com um código no fim. Só entra na sua sessão quem tiver o mesmo arquivo com o mesmo código. Para jogar com amigos, eles usam o mesmo código, e um de vocês entra primeiro.\n\nAntes de entrar no Online, use \"Desinstalar todos\". O arquivo é um método de jogadores, não um recurso da Rockstar. Não conheço relato de ban por ele, mas um jogador contou que o launcher avisou sobre arquivos modificados, então não há garantia.\n\n\"Voltar ao público\" apaga o arquivo.", K_PRIVATE, L"x64\\data\\startup.meta", {{L"CRIAR SESSÃO PRIVADA", "!privada"}, {L"VOLTAR AO PÚBLICO", "!publica"}}, false, nullptr},

    {L"PASTAS", L"Abrir a pasta do jogo", L"Abre a pasta do Red Dead Redemption 2 no Explorador.", K_FOLDER, nullptr, {{L"ABRIR", "!jogo"}}, false, nullptr},
    {nullptr, L"Pasta de mods", L"Solte aqui os mods baixados: .zip, .7z, .rar, a pasta extraída ou o .asi com o .ini. Eles aparecem sozinhos em MODS BAIXADOS. Nada é instalado até você clicar em INSTALAR.", K_FOLDER, nullptr, {{L"ABRIR", "#inbox"}}, false, nullptr},
    {nullptr, L"Abrir a pasta do launcher", L"Abre a pasta do INSTALAR.bat e dos zips dos mods da lista (arquivos).", K_FOLDER, nullptr, {{L"ABRIR", "!mods"}}, false, nullptr},
    {nullptr, L"Alterar pasta do jogo", L"Procura o jogo no Steam, na Epic, no Rockstar Games Launcher e nos lugares comuns, ou deixa você escolher a pasta. Cada instalação tem seus próprios mods guardados.", K_FOLDER, nullptr, {{L"ALTERAR", "#trocarjogo"}}, false, nullptr},
};
static std::vector<Item> gItems;
#define ITEMS gItems
#define NITEMS ((int)gItems.size())

// ============================================================ estado
enum St { ST_UNKNOWN, ST_ON, ST_OFF, ST_ABSENT };
static St gSt[256];
static HWND gWnd;
static bool gSavedMode(); static int modsState(); static const wchar_t* modsStateText(int s); static bool gPirateNow(); static bool gSessionBlockedNow(); static St dynState(int n); static const wchar_t* dynStatusAt(int n); static const wchar_t* dynMarkAt(int n); static bool dynBad(int n);
static std::wstring gDir, gGame, gBat;
static bool gLoaderOn = false, gPrivate = false;
static std::wstring gPrivatePwd;
static std::wstring privateFile() { return gGame + L"\\x64\\data\\startup.meta"; }
static float S = 1.f;
static inline int P(float v) { return (int)lroundf(v * S); }
static const int BW = 1280, BH = 720;   // tamanho base (96 dpi)
static const int HEADER_RULE_Y = 98;    // linha logo abaixo do titulo (sem legenda)
static int gHeaderTitleTexts = 0;       // usado pelo autoteste: o cabecalho tem um unico texto de titulo
static int W, H;

// animacao
static LARGE_INTEGER gFreq;
static double now() { LARGE_INTEGER c; QueryPerformanceCounter(&c); return (double)c.QuadPart / gFreq.QuadPart; }
struct Anim { double t0 = 0, dur = 0; float from = 0, to = 0; bool on = false;
    void go(float f, float t, double d) { from = f; to = t; t0 = now(); dur = d; on = true; }
    float val() const { if (!on) return to; double k = (now() - t0) / dur; if (k >= 1) return to; float e = 1 - (float)pow(1 - k, 3); return from + (to - from) * e; }
    bool live() { if (on && now() - t0 >= dur) on = false; return on; } };
static Anim aOpen, aSel, aScroll, aDetail, aToast, aModal, aHover[8], aTab, aConta;
static int gSel = 5, gPrevSel = 5, gHoverRow = -1, gHoverBtn = -1;
static float gScrollTarget = 0;
static bool gTimer = false;

// processo
static bool gRunning = false; static double gRunStart = 0;
static std::vector<std::wstring> gLog;
static std::wstring gRunLabel;
static int gLastRc = -1;
static std::wstring gToastTitle, gToastSub; static bool gToastBad = false; static double gToastStart = -10;

// modal
enum ModalKind { M_NONE, M_CLOTH, M_INFO, M_PASSWORD, M_REMOVEALL, M_FOREVER, M_FOLDER, M_ADMIN, M_RESTORE_CHANGED, M_UNINST, M_VARIANT, M_PLAN, M_TEXTNAME, M_UNFRIEND, M_ROOM };
static std::wstring gPwdInput;
static ModalKind gModal = M_NONE; static int gModalItem = -1, gModalAct = 0; static std::wstring gModalText;
static int gModalHover = -1;
struct MB { std::wstring label, key; int id; };
static std::vector<MB> gMB; static RECT gMBR[4]; static std::wstring gMTitle; static std::vector<std::wstring> gMList; static int gMSel = 0, gMScroll = 0;

// recursos de desenho
static HDC gBack, gBg; static HBITMAP gBackBmp, gBgBmp; static void* gBackBits; static void* gBgBits;
static HBITMAP gBrushRed, gBrushDark, gRule, gWhite1; static int gBrushW, gBrushH, gRuleW;
static HFONT fTitle, fH2, fSection, fItem, fItemB, fBody, fSmall, fSmallB, fLog, fToast, fBtn, fTab;
static const wchar_t* gDisplayFace = L"Bebas Neue";
static RECT rList, rDetail, rFooter, rClose, rMin, gFootBtn[5];
static std::vector<RECT> gRowRects; static RECT gBtn[3]; static int gBtnAct[3]; static int gNBtn = 0;
static int gRowH, gSecH;

// ============================================================ utilidades
static bool exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static std::wstring widen(const char* s) { int n = MultiByteToWideChar(CP_OEMCP, 0, s, -1, nullptr, 0); std::wstring w(n ? n - 1 : 0, 0); if (n) MultiByteToWideChar(CP_OEMCP, 0, s, -1, &w[0], n); return w; }
static uint32_t hsh(uint32_t x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16; return x; }
static float rnd(uint32_t a, uint32_t b = 0) { return (hsh(a * 374761393u + b * 668265263u + 0x9E3779B9u) & 0xFFFFFF) / 16777215.f; }
static float vnoise1(float x, uint32_t seed) { int i = (int)floorf(x); float f = x - i; float u = f * f * (3 - 2 * f); return rnd(i, seed) * (1 - u) + rnd(i + 1, seed) * u; }
static float fbm1(float x, uint32_t seed) { return vnoise1(x, seed) * .55f + vnoise1(x * 2.1f, seed + 7) * .3f + vnoise1(x * 4.7f, seed + 13) * .15f; }
static float vnoise2(float x, float y, uint32_t seed) {
    int xi = (int)floorf(x), yi = (int)floorf(y); float fx = x - xi, fy = y - yi; float ux = fx * fx * (3 - 2 * fx), uy = fy * fy * (3 - 2 * fy);
    float a = rnd(xi + yi * 4093, seed), b = rnd(xi + 1 + yi * 4093, seed), c = rnd(xi + (yi + 1) * 4093, seed), d = rnd(xi + 1 + (yi + 1) * 4093, seed);
    return (a * (1 - ux) + b * ux) * (1 - uy) + (c * (1 - ux) + d * ux) * uy;
}
static float smooth(float e0, float e1, float x) { float t = (x - e0) / (e1 - e0); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

static HBITMAP makeDib(int w, int h, void** bits, HDC* dcOut = nullptr) {
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    HBITMAP b = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, bits, nullptr, 0);
    if (dcOut) { *dcOut = CreateCompatibleDC(nullptr); SelectObject(*dcOut, b); }
    return b;
}
// Pincelada (como a selecao dos menus do RDR2): bordas irregulares e fios de cerda. Premultiplicada.
static HBITMAP makeBrush(int w, int h, int r, int g, int b, uint32_t seed, float maxA) {
    void* bits; HBITMAP bmp = makeDib(w, h, &bits); uint32_t* px = (uint32_t*)bits;
    for (int y = 0; y < h; ++y) {
        float fy = (float)y / h;
        float l0 = w * (0.004f + 0.03f * fbm1(y * 0.21f, seed + 3));
        float r0 = w * (1.0f - 0.012f - 0.05f * fbm1(y * 0.17f, seed + 5));
        float bristle = 0.78f + 0.22f * fbm1(y * 1.7f, seed + 11);
        for (int x = 0; x < w; ++x) {
            float top = h * (0.10f + 0.10f * fbm1(x * 0.018f, seed)), bot = h * (0.90f - 0.10f * fbm1(x * 0.021f, seed + 1));
            float a = smooth(top - 1.2f, top + 1.2f, (float)y) * (1 - smooth(bot - 1.2f, bot + 1.2f, (float)y));
            a *= smooth(l0 - 2, l0 + 6, (float)x) * (1 - smooth(r0 - 10, r0 + 2, (float)x));
            float dry = 0.82f + 0.18f * vnoise2(x * 0.06f, y * 0.9f, seed + 17);
            a *= bristle * dry * maxA;
            if (rnd(x + y * w, seed + 23) > 0.985f) a *= 0.5f;
            (void)fy;
            uint32_t A = (uint32_t)(a * 255 + .5f);
            px[y * w + x] = (A << 24) | ((uint32_t)(r * a) << 16) | ((uint32_t)(g * a) << 8) | (uint32_t)(b * a);
        }
    }
    return bmp;
}
// Linha fina irregular que some nas pontas (divisoria dos menus)
static HBITMAP makeRule(int w, int h) {
    void* bits; HBITMAP bmp = makeDib(w, h, &bits); uint32_t* px = (uint32_t*)bits;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float fx = (float)x / w; float ends = smooth(0, .12f, fx) * (1 - smooth(.88f, 1, fx));
        float a = ends * (0.30f + 0.18f * vnoise1(x * 0.08f, 91)) * (y == 0 ? 1.f : 0.45f);
        uint32_t A = (uint32_t)(a * 255);
        px[y * w + x] = (A << 24) | (A << 16) | (A << 8) | A;
    }
    return bmp;
}
static void blendBmp(HDC dst, int x, int y, int w, int h, HBITMAP src, int sw, int sh, int alpha) {
    HDC m = CreateCompatibleDC(dst); HGDIOBJ o = SelectObject(m, src);
    BLENDFUNCTION bf{AC_SRC_OVER, 0, (BYTE)(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha), AC_SRC_ALPHA};
    AlphaBlend(dst, x, y, w, h, m, 0, 0, sw, sh, bf);
    SelectObject(m, o); DeleteDC(m);
}
static void fillAlpha(HDC dst, RECT r, COLORREF c, int alpha) {   // retangulo translucido
    if (alpha <= 0) return;
    HDC m = CreateCompatibleDC(dst); HGDIOBJ o = SelectObject(m, gWhite1);
    void* bits = nullptr; DIBSECTION ds; GetObject(gWhite1, sizeof ds, &ds); bits = ds.dsBm.bmBits;
    ((uint32_t*)bits)[0] = 0xFF000000 | (GetRValue(c) << 16) | (GetGValue(c) << 8) | GetBValue(c);
    BLENDFUNCTION bf{AC_SRC_OVER, 0, (BYTE)(alpha > 255 ? 255 : alpha), 0};
    AlphaBlend(dst, r.left, r.top, r.right - r.left, r.bottom - r.top, m, 0, 0, 1, 1, bf);
    SelectObject(m, o); DeleteDC(m);
}
static HFONT mkFont(const wchar_t* face, float size, int weight = FW_NORMAL, bool italic = false) {
    return CreateFontW(-P(size), 0, 0, 0, weight, italic, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}
static SIZE textSize(HDC dc, HFONT f, const std::wstring& s) { HGDIOBJ o = SelectObject(dc, f); SIZE z{}; GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &z); SelectObject(dc, o); return z; }
static void text(HDC dc, HFONT f, int x, int y, const std::wstring& s, COLORREF c, int extra = 0) {
    HGDIOBJ o = SelectObject(dc, f); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); SetTextCharacterExtra(dc, extra);
    TextOutW(dc, x, y, s.c_str(), (int)s.size()); SetTextCharacterExtra(dc, 0); SelectObject(dc, o);
}
static int textW(HDC dc, HFONT f, const std::wstring& s, int extra) { return textSize(dc, f, s).cx + extra * (int)s.size(); }
// desenha centralizado na vertical pela altura das MAIUSCULAS (as fontes de titulo tem espaco vazio embaixo)
static void textCapsV(HDC dc, HFONT f, int x, int top, int h, const std::wstring& s, COLORREF c, int extra) {
    TEXTMETRICW tm; HGDIOBJ o = SelectObject(dc, f); GetTextMetricsW(dc, &tm); SelectObject(dc, o);
    int cap = tm.tmAscent - tm.tmInternalLeading;   // ~ altura das maiusculas
    text(dc, f, x, top + (h - cap) / 2 - tm.tmInternalLeading, s, c, extra);
}
static COLORREF mix(COLORREF a, COLORREF b, float t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return RGB(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t, GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t, GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t);
}
static const COLORREF C_WHITE = RGB(236, 230, 218), C_DIM = RGB(150, 142, 128), C_FAINT = RGB(96, 90, 80), C_RED = RGB(178, 24, 22),
                      C_REDHI = RGB(220, 52, 44), C_GOLD = RGB(206, 176, 108), C_GREEN = RGB(128, 176, 92), C_BG = RGB(14, 12, 11);

static const wchar_t* langMark() { static std::wstring s; s = LANG_NAME[gLang]; CharUpperBuffW(&s[0], (DWORD)s.size()); return s.c_str(); }
// autoteste (--check-header): anota textos que nao cabem no lugar, em qualquer idioma
static std::vector<std::wstring> gNoFit;
static void checkFit(const std::wstring& what, int w, int maxW) {
    if (w <= maxW) return; std::wstring l = what + L" (" + std::to_wstring(w) + L" > " + std::to_wstring(maxW) + L")";
    if (gNoFit.size() < 50 && std::find(gNoFit.begin(), gNoFit.end(), l) == gNoFit.end()) gNoFit.push_back(l);
}

static const wchar_t* personStatus(int i); static const wchar_t* personMark(int i); static bool personGold(int i); static bool personOnline(int i); static bool findActive();
static void drawFindField(HDC dc, const RECT& r, int ty, bool sel, int nameW); static int drawPersonHead(HDC m, int i, int y, int w);
// ============================================================ status dos mods
// Procura um texto dentro de um arquivo; so rele quando o tamanho ou a data mudam.
struct MarkCache { std::wstring path; ULONGLONG size = 0; FILETIME ft{}; int result = -1; };
static MarkCache gMarkCache[256];
static int fileHasMarker(int idx, const std::wstring& path, const char* marker) {   // 1 tem, 0 nao tem, -1 arquivo nao existe
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa)) return -1;
    ULONGLONG sz = ((ULONGLONG)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
    MarkCache& c = gMarkCache[idx];
    if (c.result >= 0 && c.path == path && c.size == sz && !CompareFileTime(&c.ft, &fa.ftLastWriteTime)) return c.result;
    int res = 0;
    if (sz < 32ull * 1024 * 1024) {
        HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            std::string buf((size_t)sz, '\0'); DWORD n = 0;
            if (ReadFile(h, &buf[0], (DWORD)sz, &n, nullptr)) {
                buf.resize(n);
                std::string m = marker;
                if (buf.find(m) != std::string::npos) res = 1;
                else if (!m.empty() && m.back() == '\r') { m.back() = '\n'; if (buf.find(m) != std::string::npos) res = 1; }   // fim de linha LF
            }
            CloseHandle(h);
        }
    }
    c.path = path; c.size = sz; c.ft = fa.ftLastWriteTime; c.result = res;
    return res;
}
static void refreshStatus() {
    std::wstring g = gGame + L"\\", lml = g + L"lml\\", guarda = g + L"mods_desligados\\";
    gLoaderOn = exists(g + L"dinput8.dll");
    gPrivate = exists(privateFile()); gPrivatePwd.clear();
    if (gPrivate) {   // senha = ultima linha nao vazia depois do fechamento do XML
        FILE* f = _wfopen(privateFile().c_str(), L"rb");
        if (f) { char line[512]; bool after = false;
            while (fgets(line, sizeof line, f)) {
                std::string s = line; while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
                if (s.find("</CDataFileMgr__ContentsOfDataFileXml>") != std::string::npos) { after = true; continue; }
                if (after && !s.empty()) gPrivatePwd = widen(s.c_str());
            }
            fclose(f); }
    }
    for (int i = 0; i < NITEMS; ++i) {
        const Item& it = ITEMS[i]; St s = ST_UNKNOWN;
        switch (it.kind) {
            case K_ASI: s = exists(g + it.probe + L".asi") ? ST_ON : exists(g + it.probe + L".asi.off") ? ST_OFF : ST_ABSENT; break;
            case K_LML: s = exists(lml + it.probe) ? ST_ON : exists(guarda + it.probe) ? ST_OFF : ST_ABSENT; break;
            case K_BASE: s = exists(g + it.probe) ? ST_ON : ST_ABSENT; break;
            case K_GLOBAL: s = gLoaderOn ? ST_ON : exists(g + L"dinput8.dll.off") ? ST_OFF : ST_ABSENT; break;
            case K_RDO: s = exists(lml + L"Red Dead Online Improvements") ? ST_ON : exists(guarda + L"Red Dead Online Improvements") ? ST_OFF : ST_ABSENT; break;
            case K_WHY: s = exists(lml + L"WhyEm's DLC") ? ST_ON : exists(guarda + L"WhyEm's DLC") ? ST_OFF : ST_ABSENT; break;
            case K_CLOTHOFF: s = (exists(lml + L"Red Dead Online Improvements") || exists(lml + L"WhyEm's DLC")) ? ST_ON : ST_OFF; break;
            case K_REMOVEALL: s = gSavedMode() ? ST_ON : ST_OFF; break;
            case K_RESTORE: case K_LANG: s = ST_ON; break;
            case K_DYN: s = dynState(it.dyn); break;
            case K_PERSON: s = personOnline(it.dyn) ? ST_ON : ST_UNKNOWN; break;
            case K_PRIVATE: s = gPrivate ? ST_ON : ST_OFF; break;
            case K_MARK: { int r = fileHasMarker(i, g + it.probe, it.marker); s = r == 1 ? ST_ON : r == 0 ? ST_OFF : ST_ABSENT; break; }
            default: s = ST_UNKNOWN;
        }
        gSt[i] = s;
    }
}
static const wchar_t* statusText(int i) {
    const Item& it = ITEMS[i];
    if (it.kind == K_GLOBAL) return gSt[i] == ST_ON ? T(L"CARREGADOR LIGADO") : gSt[i] == ST_OFF ? T(L"CARREGADOR DESLIGADO") : T(L"BASE NÃO INSTALADA");
    if (it.kind == K_CLOTHOFF) return gSt[i] == ST_ON ? T(L"HÁ UM MOD DE ROUPA LIGADO") : T(L"NENHUM MOD DE ROUPA LIGADO");
    if (it.kind == K_RDO && (it.acts[0].op[0] == 'O' || it.acts[0].op[0] == 'V')) return gSt[i] == ST_ON ? T(L"RDO LIGADO (VERSÃO NÃO IDENTIFICADA)") : T(L"RDO NÃO ESTÁ LIGADO");
    if (it.kind == K_DYN) return dynStatusAt(it.dyn);
    if (it.kind == K_PERSON) return personStatus(it.dyn);
    if (it.kind == K_LANG || it.kind == K_FIND || it.kind == K_NOTE) return nullptr;   // o idioma atual ja aparece na lista
    if ((it.kind == K_PRIVATE || it.kind == K_SESSION) && gPirateNow()) return T(L"CÓPIA PIRATA: O ONLINE NÃO FUNCIONA");
    if ((it.kind == K_PRIVATE || it.kind == K_SESSION) && gSessionBlockedNow()) return T(L"MODS INSTALADOS: DESINSTALE ANTES DO ONLINE");
    if (it.kind == K_SESSION || it.kind == K_GUEST) return nullptr;
    if (it.kind == K_RESTORE) return T(L"MODS GUARDADOS FORA DO JOGO");
    if (it.kind == K_REMOVEALL) return gSavedMode() ? T(L"MODS GUARDADOS FORA DO JOGO") : nullptr;
    if (gSavedMode() && (it.kind == K_ASI || it.kind == K_LML || it.kind == K_BASE || it.kind == K_GLOBAL || it.kind == K_RDO || it.kind == K_WHY || it.kind == K_MARK || it.kind == K_CLOTHOFF)) return T(L"GUARDADO PARA RESTAURAR");
    if (it.kind == K_PRIVATE) { static std::wstring s; s = gPrivate ? F(L"SESSÃO PRIVADA · CÓDIGO: {}", {gPrivatePwd.empty() ? std::wstring(T(L"(SEM CÓDIGO)")) : gPrivatePwd}) : std::wstring(T(L"SESSÃO PÚBLICA")); return s.c_str(); }
    if (it.kind == K_MARK && gSt[i] == ST_ABSENT) return wcsstr(it.probe, L"Red Dead Online") ? T(L"PRECISA DO RDO LIGADO") : T(L"PRECISA DO PED DAMAGE");
    switch (gSt[i]) { case ST_ON: return T(L"LIGADO"); case ST_OFF: return T(L"DESLIGADO"); case ST_ABSENT: return T(L"NÃO INSTALADO"); default: return nullptr; }
}
// Botoes visiveis do item (some LIGAR se ja esta ligado, some DESLIGAR se nao esta ligado)
static int visibleActs(int i, int out[3]) {
    const Item& it = ITEMS[i]; int n = 0; bool saved = gSavedMode();
    if ((it.kind == K_PRIVATE || it.kind == K_SESSION) && gSessionBlockedNow()) {   // so sobra "voltar ao publico", que e inofensivo
        if (it.kind == K_PRIVATE && gPrivate && !gPirateNow()) { for (int k = 0; k < 3 && it.acts[k].label; ++k) if (!strcmp(it.acts[k].op, "!publica")) { out[n++] = k; } return n; }
        return 0; }
    for (int k = 0; k < 3 && it.acts[k].label; ++k) {
        const char* op = it.acts[k].op;
        if (op[0] == '+' && gSt[i] == ST_ON) continue;
        if (op[0] == '+' && gSt[i] == ST_ABSENT) continue;
        if (op[0] == '-' && it.kind != K_NONE && gSt[i] != ST_ON) continue;
        if (saved && strcmp(op, "#restaurar") && strcmp(op, "#remover") && strcmp(op, "!privada") && strcmp(op, "!publica") && strcmp(op, "!jogo") && strcmp(op, "!mods") && strcmp(op, "#inbox") && strcmp(op, "#adicionar") && strcmp(op, "#idioma") && strcmp(op, "#conta") && strncmp(op, "#gente:", 7) && strncmp(op, "#sala:", 6) && strcmp(op, "#trocarjogo") && strncmp(op, "#p:", 3)) continue;
        if (!strcmp(op, "!publica") && !gPrivate) continue;
        out[n++] = k;
    }
    return n;
}
static std::wstring actLabel(int i, int k) {
    const Item& it = ITEMS[i]; const char* op = it.acts[k].op;
    if (k == 0 && op[0] != '!' && it.kind == K_ASI && gSt[i] == ST_OFF && !it.acts[1].label) return T(L"LIGAR");
    if (k == 0 && op[0] != '!' && it.kind == K_ASI && gSt[i] == ST_OFF && it.acts[1].op[0] == '-') return T(L"LIGAR");
    if (!strcmp(op, "!privada") && gPrivate) return T(L"TROCAR CÓDIGO");
    if (k == 0 && it.kind == K_MARK && gSt[i] == ST_OFF) return T(L"LIGAR");
    if (k == 0 && (it.kind == K_ASI || it.kind == K_LML || it.kind == K_BASE || it.kind == K_MARK) && gSt[i] == ST_ON) return T(L"REINSTALAR");
    return it.acts[k].label;
}

// ============================================================ layout
static void layout() {
    gRowH = P(34); gSecH = P(46);
    rList = {P(262), P(HEADER_RULE_Y + 14), P(690), P(636)};
    rDetail = {P(736), P(HEADER_RULE_Y + 14), P(1232), P(636)};
    rFooter = {P(48), P(652), P(1232), P(700)};
    rClose = {W - P(52), P(18), W - P(18), P(52)};
    rMin = {W - P(92), P(18), W - P(58), P(52)};
    gRowRects.assign(NITEMS, RECT{});
    int y = 0;
    for (int i = 0; i < NITEMS; ++i) {
        if (ITEMS[i].section) y += gSecH;
        gRowRects[i] = {0, y, rList.right - rList.left, y + gRowH};
        y += gRowH;
    }
}
static int contentHeight() { return gRowRects.empty() ? 0 : gRowRects.back().bottom + P(10); }
static float maxScroll() { int m = contentHeight() - (rList.bottom - rList.top); return m > 0 ? (float)m : 0.f; }
static void ensureVisible(int i) {
    float top = (float)gRowRects[i].top - (ITEMS[i].section ? gSecH : 0), bot = (float)gRowRects[i].bottom + P(6);
    float view = (float)(rList.bottom - rList.top);
    float t = gScrollTarget;
    if (top < t) t = top; if (bot > t + view) t = bot - view;
    if (t < 0) t = 0; if (t > maxScroll()) t = maxScroll();
    if (t != gScrollTarget) { aScroll.go(aScroll.val(), t, 0.22); gScrollTarget = t; }
}

// ============================================================ fundo (gerado uma vez)
static void buildBackground() {
    if (gBg) { DeleteDC(gBg); DeleteObject(gBgBmp); }
    gBgBmp = makeDib(W, H, &gBgBits, &gBg);
    uint32_t* px = (uint32_t*)gBgBits;
    float cx = W * 0.42f, cy = H * 0.40f, rmax = sqrtf((float)W * W + (float)H * H) * 0.62f;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        float blot = vnoise2(x / (W * 0.18f), y / (H * 0.18f), 5) * 0.6f + vnoise2(x / (W * 0.05f), y / (H * 0.05f), 9) * 0.4f;
        float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)) / rmax;
        float vig = 1.f - 0.62f * smooth(0.25f, 1.05f, d);
        float grain = (rnd(x + y * 7919, 3) - 0.5f) * 9.f;
        float r = (17 + blot * 13) * vig + grain, g = (14 + blot * 10) * vig + grain, b = (12 + blot * 8) * vig + grain;
        if (y < P(HEADER_RULE_Y)) { float k = 1 - (float)y / P(HEADER_RULE_Y); r -= 4 * k; g -= 4 * k; b -= 4 * k; }
        auto cl = [](float v) { return (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v); };
        px[y * W + x] = 0xFF000000 | (cl(r) << 16) | (cl(g) << 8) | cl(b);
    }
    // moldura fina
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(48, 42, 36)); HGDIOBJ op = SelectObject(gBg, pen); HGDIOBJ ob = SelectObject(gBg, GetStockObject(NULL_BRUSH));
    Rectangle(gBg, 0, 0, W, H); SelectObject(gBg, op); SelectObject(gBg, ob); DeleteObject(pen);
}

static float gForceScale = 0;   // --scale (teste)
static void createResources() {
    HDC sdc = GetDC(nullptr); int dpi = GetDeviceCaps(sdc, LOGPIXELSY); ReleaseDC(nullptr, sdc);
    S = dpi / 96.f;
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    float maxS = ((wa.bottom - wa.top) * 0.94f) / BH; if (S > maxS) S = maxS;
    float maxSw = ((wa.right - wa.left) * 0.96f) / BW; if (S > maxSw) S = maxSw;
    if (gForceScale > 0) S = gForceScale;
    W = P(BW); H = P(BH);
    gBackBmp = makeDib(W, H, &gBackBits, &gBack);
    buildBackground();
    gBrushW = P(530); gBrushH = P(40);
    gBrushRed = makeBrush(gBrushW, gBrushH, 172, 22, 20, 1234, 0.92f);
    gBrushDark = makeBrush(P(900), P(130), 6, 5, 4, 777, 1.0f);
    gRuleW = P(1184); gRule = makeRule(gRuleW, 2);
    void* b1; gWhite1 = makeDib(1, 1, &b1);
    { HDC fdc = GetDC(nullptr); LOGFONTW lf{}; lf.lfCharSet = DEFAULT_CHARSET; wcscpy(lf.lfFaceName, L"Chinese Rocks"); bool has = false;   // fonte do estilo do RDR2, se o jogador instalou
      EnumFontFamiliesExW(fdc, &lf, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) -> int { *(bool*)p = true; return 0; }, (LPARAM)&has, 0); ReleaseDC(nullptr, fdc);
      if (has) gDisplayFace = L"Chinese Rocks"; }
    float dk = wcscmp(gDisplayFace, L"Bebas Neue") ? 0.92f : 1.f;
    fTitle = mkFont(gDisplayFace, 64 * dk); fH2 = mkFont(gDisplayFace, 46 * dk); fSection = mkFont(gDisplayFace, 21 * dk); fToast = mkFont(gDisplayFace, 52 * dk);
    fBtn = mkFont(gDisplayFace, 25 * dk); fTab = mkFont(gDisplayFace, 29 * dk);
    fItem = mkFont(L"Arvo", 16.5f); fItemB = mkFont(L"Arvo", 16.5f, FW_BOLD); fBody = mkFont(L"Arvo", 15.5f);
    fSmall = mkFont(L"Arvo", 12.5f); fSmallB = mkFont(L"Arvo", 12.5f, FW_BOLD); fLog = mkFont(L"Arvo", 12.5f, FW_NORMAL, true);
    layout();
}

// ============================================================ desenho
// Onde a tinta do texto cai de verdade, em pixels a partir do ponto em que ele e desenhado. O retangulo da fonte tem folga
// diferente em cada lado: centralizar por ele deixa a letra torta dentro da tecla.
struct Ink { int l, t, r, b; };
static Ink inkOf(HDC dc, HFONT f, const std::wstring& s) {
    static std::map<std::pair<HFONT, std::wstring>, Ink> cache; auto it = cache.find({f, s}); if (it != cache.end()) return it->second;
    SIZE z = textSize(dc, f, s); int m = P(8), w = z.cx + 2 * m, h = z.cy + 2 * m; void* bits; HDC d; HBITMAP bmp = makeDib(w, h, &bits, &d);
    RECT all = {0, 0, w, h}; FillRect(d, &all, (HBRUSH)GetStockObject(WHITE_BRUSH)); text(d, f, m, m, s, RGB(0, 0, 0)); GdiFlush();
    Ink k = {w, h, 0, 0}; const uint32_t* px = (const uint32_t*)bits;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { uint32_t p = px[y * w + x]; if (((p >> 16) & 255) + ((p >> 8) & 255) + (p & 255) > 384) continue;
        k.l = std::min(k.l, x); k.t = std::min(k.t, y); k.r = std::max(k.r, x + 1); k.b = std::max(k.b, y + 1); }
    if (k.r <= k.l) k = {m, m, m + (int)z.cx, m + (int)z.cy};
    k.l -= m; k.r -= m; k.t -= m; k.b -= m; DeleteDC(d); DeleteObject(bmp); return cache[{f, s}] = k;
}
static int capsTop(HDC dc, int yMid) { Ink e = inkOf(dc, fSmallB, L"E"); return yMid - (e.b - e.t) / 2 - e.t; }   // y do texto para as MAIUSCULAS ficarem no meio de yMid
static void drawRound(HDC dc, int x, int y, int w, int h, float r, COLORREF c) {   // retangulo de cantos lisos (o RoundRect do GDI serrilha)
    static std::map<std::vector<int>, HBITMAP> cache; HBITMAP& bmp = cache[{w, h, (int)(r * 16), (int)c}];
    if (!bmp) { void* bits; bmp = makeDib(w, h, &bits); uint32_t* px = (uint32_t*)bits;
        for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) {
            float dx = std::max({r - (i + .5f), (i + .5f) - (w - r), 0.f}), dy = std::max({r - (j + .5f), (j + .5f) - (h - r), 0.f}), a = std::min(1.f, std::max(0.f, r + .5f - sqrtf(dx * dx + dy * dy)));
            px[j * w + i] = ((uint32_t)(a * 255 + .5f) << 24) | ((uint32_t)(GetRValue(c) * a) << 16) | ((uint32_t)(GetGValue(c) * a) << 8) | (uint32_t)(GetBValue(c) * a); }
        GdiFlush(); }
    blendBmp(dc, x, y, w, h, bmp, w, h, 255);
}
static int keyW(HDC dc, const std::wstring& key) { if (key == L"UPDN" || key == L"LFRT") return P(40); Ink k = inkOf(dc, fSmallB, key); return k.r - k.l + 2 * P(7); }
static void drawKeyCap(HDC dc, int x, int yMid, const std::wstring& key) {   // [ENTER] no estilo dos atalhos do jogo
    Ink e = inkOf(dc, fSmallB, L"E"); int w = keyW(dc, key), cap = e.b - e.t, h = cap + 2 * P(6.5f), top = yMid - cap / 2 - P(6.5f);   // mesma folga em cima e embaixo
    const COLORREF ink = RGB(16, 14, 12); drawRound(dc, x, top, w, h, 3.f * S, RGB(214, 208, 196));
    if (key == L"UPDN" || key == L"LFRT") {   // setas desenhadas (as fontes nao tem o glifo)
        HBRUSH k = CreateSolidBrush(ink); HGDIOBJ o2 = SelectObject(dc, k), p2 = SelectObject(dc, GetStockObject(NULL_PEN));
        int s = P(5), t = P(7), g = P(2.5f), cx = x + w / 2, cy = top + h / 2;
        if (key == L"LFRT") { POINT lf[3] = {{cx - g, cy - s}, {cx - g, cy + s}, {cx - g - t, cy}}, rt[3] = {{cx + g, cy - s}, {cx + g, cy + s}, {cx + g + t, cy}}; Polygon(dc, lf, 3); Polygon(dc, rt, 3); }
        else { int u = t / 2; POINT up[3] = {{cx - g - 2 * s, cy + u}, {cx - g, cy + u}, {cx - g - s, cy + u - t}}, dn[3] = {{cx + g, cy + u - t}, {cx + g + 2 * s, cy + u - t}, {cx + g + s, cy + u}}; Polygon(dc, up, 3); Polygon(dc, dn, 3); }
        SelectObject(dc, o2); SelectObject(dc, p2); DeleteObject(k); return;
    }
    text(dc, fSmallB, x + P(7) - inkOf(dc, fSmallB, key).l, capsTop(dc, yMid), key, ink);
}
static int labelW(HDC dc, const std::wstring& label) { return textSize(dc, fSmallB, label).cx + P(1) * (int)label.size(); }
static int promptWidth(HDC dc, const std::wstring& label, const std::wstring& key) { return labelW(dc, label) + P(10) + keyW(dc, key); }
static void drawPrompt(HDC dc, int x, int yMid, const std::wstring& label, const std::wstring& key, COLORREF c) {
    text(dc, fSmallB, x, capsTop(dc, yMid), label, c, P(1));
    drawKeyCap(dc, x + labelW(dc, label) + P(10), yMid, key);
}

#include "olho.inc"
static HBITMAP eyeBmp(int w, int h) {   // desenha 8 vezes maior e reduz, para a borda ficar lisa em qualquer escala
    static std::map<std::pair<int, int>, HBITMAP> cache; HBITMAP& out = cache[{w, h}]; if (out) return out;
    const int K = 8; void *big, *bits; HDC d; HBITMAP b = makeDib(w * K, h * K, &big, &d); memset(big, 0, (size_t)w * K * h * K * 4); SelectObject(d, GetStockObject(NULL_PEN));
    auto fill = [&](const POINT* p, int n, COLORREF c) { std::vector<POINT> v(p, p + n); for (auto& q : v) q = {MulDiv(q.x, w * K, OLHO_W), MulDiv(q.y, h * K, OLHO_H)};
        HBRUSH k = CreateSolidBrush(c); HGDIOBJ o = SelectObject(d, k); Polygon(d, v.data(), n); SelectObject(d, o); DeleteObject(k); };
    fill(OLHO, (int)std::size(OLHO), RGB(255, 0, 0)); fill(OLHO_VAZADO, (int)std::size(OLHO_VAZADO), RGB(0, 0, 0));
    fill(OLHO_X1, (int)std::size(OLHO_X1), RGB(0, 255, 0)); fill(OLHO_X2, (int)std::size(OLHO_X2), RGB(0, 255, 0)); GdiFlush();
    const COLORREF ink = C_WHITE, mark = RGB(172, 22, 20);   // cor do titulo e vermelho da pincelada
    out = makeDib(w, h, &bits); uint32_t* px = (uint32_t*)bits; const uint32_t* src = (const uint32_t*)big;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        int e = 0, m = 0; for (int j = 0; j < K; ++j) for (int i = 0; i < K; ++i) { uint32_t p = src[(y * K + j) * w * K + x * K + i]; e += (p >> 16 & 255) != 0; m += (p >> 8 & 255) != 0; }
        const int t = K * K; auto ch = [&](int a, int r) { return (uint32_t)((a * e + r * m) / t); };
        px[y * w + x] = (uint32_t)(255 * (e + m) / t) << 24 | ch(GetRValue(ink), GetRValue(mark)) << 16 | ch(GetGValue(ink), GetGValue(mark)) << 8 | ch(GetBValue(ink), GetBValue(mark)); }
    GdiFlush(); DeleteDC(d); DeleteObject(b); return out;
}
static void drawWinButtons(HDC dc);
static void drawHeader(HDC dc, float open) {
    int dy = (int)((1 - open) * P(10));
    Ink cap = inkOf(dc, fTitle, L"D"); int eh = cap.b - cap.t, ew = MulDiv(eh, OLHO_W, OLHO_H), tx = P(48) + ew + P(14);   // o olho tem a altura das letras
    blendBmp(dc, P(48), P(20) + dy + cap.t, ew, eh, eyeBmp(ew, eh), ew, eh, 255);
    text(dc, fTitle, tx, P(20) + dy, L"DEADEYE LAUNCHER", C_WHITE, P(2)); ++gHeaderTitleTexts;
    drawWinButtons(dc);
    blendBmp(dc, P(48), P(HEADER_RULE_Y), gRuleW, 2, gRule, gRuleW, 2, (int)(255 * open));
}
static void drawWinButtons(HDC dc) {   // minimizar / fechar
    COLORREF cm = gHoverBtn == 100 ? C_WHITE : C_DIM, cc = gHoverBtn == 101 ? C_REDHI : C_DIM;
    HPEN pm = CreatePen(PS_SOLID, P(2), cm); HGDIOBJ o1 = SelectObject(dc, pm);
    MoveToEx(dc, rMin.left + P(10), (rMin.top + rMin.bottom) / 2 + P(4), nullptr); LineTo(dc, rMin.right - P(10), (rMin.top + rMin.bottom) / 2 + P(4));
    SelectObject(dc, o1); DeleteObject(pm);
    HPEN pc = CreatePen(PS_SOLID, P(2), cc); o1 = SelectObject(dc, pc);
    int m = P(11);
    MoveToEx(dc, rClose.left + m, rClose.top + m, nullptr); LineTo(dc, rClose.right - m, rClose.bottom - m);
    MoveToEx(dc, rClose.right - m, rClose.top + m, nullptr); LineTo(dc, rClose.left + m, rClose.bottom - m);
    SelectObject(dc, o1); DeleteObject(pc);
}

static void drawList(HDC dc, float open) {
    int scroll = (int)aScroll.val();
    HRGN clip = CreateRectRgn(rList.left - P(8), rList.top, rList.right + P(8), rList.bottom); SelectClipRgn(dc, clip);
    int ox = rList.left + (int)((1 - open) * -P(18));
    // destaque de passagem do mouse
    if (gHoverRow >= 0 && gHoverRow != gSel && !gModal) {
        RECT r = gRowRects[gHoverRow]; OffsetRect(&r, ox, rList.top - scroll);
        fillAlpha(dc, r, C_WHITE, 14);
    }
    // pincelada vermelha que desliza ate o item escolhido
    float sy = aSel.val();
    int by = rList.top - scroll + (int)sy - (gBrushH - gRowH) / 2;
    blendBmp(dc, ox - P(14), by, gBrushW, gBrushH, gBrushRed, gBrushW, gBrushH, (int)(255 * open));
    for (int i = 0; i < NITEMS; ++i) {
        const Item& it = ITEMS[i];
        RECT r = gRowRects[i]; OffsetRect(&r, ox, rList.top - scroll);
        if (r.bottom < rList.top - gSecH || r.top > rList.bottom + gSecH) continue;
        if (it.section) {
            textCapsV(dc, fSection, r.left, r.top - gSecH + P(8), gSecH - P(12), it.section, C_DIM, P(3));
            if (int ms = i == 0 ? modsState() : 0) {   // estado dos mods, na linha do primeiro grupo
                const wchar_t* t = modsStateText(ms); COLORREF mc = ms == 1 ? C_REDHI : ms == 2 ? C_GOLD : C_GREEN; int x = r.right - P(18) - textW(dc, fSection, t, P(2)) + P(2), top = r.top - gSecH + P(8), h = gSecH - P(12), d = P(9);
                textCapsV(dc, fSection, x, top, h, t, mc, P(2)); drawRound(dc, x - P(9) - d, top + (h - d) / 2, d, d, d / 2.f, mc);
                checkFit(L"estado dos mods", textW(dc, fSection, it.section, P(3)) + P(30) + (r.right - x), r.right - r.left); }
        }
        bool sel = i == gSel;
        int ty = r.top + (gRowH - P(21)) / 2;
        COLORREF c = sel ? RGB(255, 250, 242) : (i == gHoverRow ? C_WHITE : RGB(206, 199, 186));
        int nameRight = r.right - P(18);   // nome corta com "..." antes do marcador da direita
        { const wchar_t* mk = it.kind == K_DYN ? dynMarkAt(it.dyn) : (gSt[i] == ST_ON || gSt[i] == ST_OFF) ? T(L"DESLIGADO") : nullptr;
          if (it.kind == K_PRIVATE && gPrivate) mk = T(L"PRIVADA");
          if (it.kind == K_LANG) mk = langMark(); if (it.kind == K_PERSON) mk = personMark(it.dyn);
          if (mk) nameRight -= textW(dc, fSection, mk, P(2)) + P(14); }
        { RECT nr = {r.left + P(14), ty - P(2), nameRight, ty + P(26)}; HGDIOBJ of = SelectObject(dc, sel ? fItemB : fItem); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT);
          DrawTextW(dc, it.name, -1, &nr, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | DT_TOP); SelectObject(dc, of); }
        if (it.kind == K_FIND) { int nw = textSize(dc, fItemB, it.name).cx; drawFindField(dc, r, ty, sel, nw); checkFit(L"campo de procurar", nw + P(230), r.right - r.left); continue; }
        // marcador de estado a direita
        const wchar_t* mark = nullptr; COLORREF mc = C_FAINT;
        if (it.kind == K_ASI || it.kind == K_LML || it.kind == K_BASE || it.kind == K_RDO || it.kind == K_WHY || it.kind == K_MARK) {
            if (gSt[i] == ST_ON) { mark = T(L"LIGADO"); mc = sel ? RGB(255, 236, 200) : C_GOLD; }
            else if (gSt[i] == ST_OFF) { mark = T(L"DESLIGADO"); mc = sel ? RGB(240, 220, 214) : C_DIM; }
        }
        if (it.kind == K_PRIVATE && gPrivate) { mark = T(L"PRIVADA"); mc = sel ? RGB(255, 236, 200) : C_GOLD; }
        if (it.kind == K_LANG) { mark = langMark(); mc = sel ? RGB(255, 236, 200) : C_GOLD; }
        if (it.kind == K_PERSON && (mark = personMark(it.dyn))) mc = personGold(it.dyn) ? (sel ? RGB(255, 236, 200) : C_GOLD) : sel ? RGB(240, 220, 214) : C_DIM;
        if (it.kind == K_DYN) { mark = dynMarkAt(it.dyn); int s2 = gSt[i]; mc = s2 == ST_ON ? (sel ? RGB(255, 236, 200) : C_GOLD) : s2 == ST_OFF ? (sel ? RGB(240, 220, 214) : C_DIM) : dynBad(it.dyn) ? (sel ? RGB(255, 210, 200) : C_REDHI) : (sel ? RGB(255, 236, 200) : C_GOLD); }
        if (gSavedMode() && mark && (!wcscmp(mark, T(L"LIGADO")) || !wcscmp(mark, T(L"DESLIGADO"))) && it.kind != K_DYN) mark = nullptr;
        if (mark) { int mw = textW(dc, fSection, mark, P(2)) - P(2); textCapsV(dc, fSection, r.right - mw - P(18), r.top, gRowH, mark, mc, P(2)); }
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip);
    // barra de rolagem fina
    float ms = maxScroll();
    if (ms > 0) {
        int vh = rList.bottom - rList.top; float frac = vh / (float)(vh + ms);
        int th = (int)(vh * frac), ty = rList.top + (int)((vh - th) * (aScroll.val() / ms));
        RECT t = {rList.right + P(16), ty, rList.right + P(19), ty + th};
        fillAlpha(dc, RECT{rList.right + P(16), rList.top, rList.right + P(19), rList.bottom}, C_WHITE, 18);
        fillAlpha(dc, t, C_WHITE, 90);
    }
}

static void drawWrapped(HDC dc, HFONT f, RECT r, const std::wstring& s, COLORREF c) {
    HGDIOBJ o = SelectObject(dc, f); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s.c_str(), (int)s.size(), &r, DT_WORDBREAK | DT_NOPREFIX | DT_EXPANDTABS);
    SelectObject(dc, o);
}
static int wrappedHeight(HDC dc, HFONT f, int w, const std::wstring& s) {
    RECT r = {0, 0, w, 0}; HGDIOBJ o = SelectObject(dc, f);
    DrawTextW(dc, s.c_str(), (int)s.size(), &r, DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT); SelectObject(dc, o); return r.bottom;
}

static void drawDetail(HDC dc, int i, float alpha, int slide) {
    if (alpha <= 0.01f) return;
    // desenha num buffer separado e mistura com a opacidade da animacao
    int w = rDetail.right - rDetail.left, h = rDetail.bottom - rDetail.top;
    void* bits; HDC m; HBITMAP bmp = makeDib(w, h, &bits, &m);
    BitBlt(m, 0, 0, w, h, dc, rDetail.left, rDetail.top, SRCCOPY);
    const Item& it = ITEMS[i];
    int y = P(2) + slide, x = 0; std::wstring name = it.name;
    if (it.kind == K_PERSON) y = drawPersonHead(m, it.dyn, y, w);
    else {
    if (!name.empty()) CharUpperBuffW(&name[0], (DWORD)name.size());
    // titulo pode quebrar em 2 linhas
    int th = wrappedHeight(m, fH2, w, name);
    drawWrapped(m, fH2, RECT{0, y, w, y + th}, name, C_WHITE);
    y += th + P(4);
    const wchar_t* st = statusText(i);
    if (it.tag) {
        int tw = textW(m, fSection, it.tag, P(2)) - P(2);
        RECT tr = {x, y, x + tw + P(18), y + P(24)};
        HBRUSH b = CreateSolidBrush(C_RED); FillRect(m, &tr, b); DeleteObject(b);
        textCapsV(m, fSection, x + P(9), tr.top, P(24), it.tag, RGB(255, 244, 236), P(2));
        x += tw + P(30);
    }
    if (st) {
        COLORREF c = gSt[i] == ST_ON ? C_GOLD : gSt[i] == ST_OFF ? C_DIM : C_FAINT;
        textCapsV(m, fSection, x, y, P(24), st, c, P(2)); checkFit(L"estado: " + std::wstring(st), x + textW(m, fSection, st, P(2)) - P(2), w);
    }
    y += st || it.tag ? P(36) : P(10);   // sem estado: a linha vem logo abaixo do titulo
    }
    blendBmp(m, 0, y, w, 2, gRule, gRuleW, 2, 200);
    y += P(18);
    bool hasDesc = it.desc && *it.desc; int dh = hasDesc ? wrappedHeight(m, fBody, w - P(10), it.desc) : 0;
    if (hasDesc) drawWrapped(m, fBody, RECT{0, y, w - P(10), y + dh}, it.desc, RGB(214, 207, 194));
    y += dh + P(hasDesc ? 26 : 8);
    // botoes de acao
    int acts[3]; int n = visibleActs(i, acts); gNBtn = n;
    int bx = 0;
    for (int k = 0; k < n; ++k) {
        std::wstring lab = actLabel(i, acts[k]);
        int lw = textW(m, fBtn, lab, P(2)) - P(2);
        int bw = lw + P(44), bh = P(42);
        if (bx > 0 && bx + bw > w) { bx = 0; y += bh + P(12); }   // nao cabe: proxima linha
        RECT br = {bx, y, bx + bw, y + bh};
        float hv = aHover[k].val();
        bool enabled = !gRunning;
        if (enabled && hv > 0.01f) blendBmp(m, br.left - P(4), br.top - P(2), bw + P(8), bh + P(4), gBrushRed, gBrushW, gBrushH, (int)(235 * hv));
        HPEN pen = CreatePen(PS_SOLID, 1, mix(RGB(120, 112, 100), C_WHITE, hv)); HGDIOBJ op = SelectObject(m, pen); HGDIOBJ ob = SelectObject(m, GetStockObject(NULL_BRUSH));
        if (hv < 0.5f) Rectangle(m, br.left, br.top, br.right, br.bottom);
        SelectObject(m, op); SelectObject(m, ob); DeleteObject(pen);
        COLORREF tc = enabled ? mix(RGB(226, 219, 206), RGB(255, 252, 246), hv) : C_FAINT;
        textCapsV(m, fBtn, br.left + (bw - lw) / 2, br.top, bh, lab, tc, P(2));
        gBtn[k] = {br.left + rDetail.left, br.top + rDetail.top, br.right + rDetail.left, br.bottom + rDetail.top}; gBtnAct[k] = acts[k];
        bx += bw + P(14);
    }
    y += P(62);
    if (n) checkFit(L"detalhe: " + name, y - P(20), h);
    // saida da ultima operacao
    if (!gLog.empty() || gRunning) {
        text(m, fSection, 0, y, gRunning ? T(L"EXECUTANDO") : (gLastRc == 0 ? T(L"ÚLTIMA OPERAÇÃO · OK") : T(L"ÚLTIMA OPERAÇÃO · COM ERRO")), gRunning ? C_WHITE : (gLastRc == 0 ? C_GOLD : C_REDHI), P(2));
        if (gRunning) {   // barra indeterminada, como o carregamento do jogo
            int lw = w - P(10), ly = y + P(28);
            fillAlpha(m, RECT{0, ly, lw, ly + P(2)}, C_WHITE, 30);
            float ph = (float)fmod((now() - gRunStart) * 0.7, 1.0);
            int seg = lw / 4, sx = (int)(ph * (lw + seg)) - seg;
            RECT sr = {sx < 0 ? 0 : sx, ly, sx + seg > lw ? lw : sx + seg, ly + P(2)};
            if (sr.right > sr.left) fillAlpha(m, sr, C_WHITE, 200);
        }
        int ly = y + P(38), maxLines = (h - ly) / P(19);
        int start = (int)gLog.size() - maxLines; if (start < 0) start = 0;
        for (int k = start; k < (int)gLog.size(); ++k) {
            const std::wstring& L = gLog[k];
            auto has = [&](const wchar_t* t) { return L.find(t) != std::wstring::npos; };   // o INSTALAR.bat escreve sempre em portugues
            COLORREF c = has(L"ERRO") || has(L"FALTA") || has(L"ERRADO") || L.find(T(L"ERRO")) == 1 ? C_REDHI : L.find(L"OK") == 1 || has(L"PRONTO") ? C_GOLD : C_DIM;
            text(m, fLog, 0, ly, L, c); ly += P(19);
        }
    }
    BLENDFUNCTION bf{AC_SRC_OVER, 0, (BYTE)(alpha * 255), 0};
    AlphaBlend(dc, rDetail.left, rDetail.top, w, h, m, 0, 0, w, h, bf);
    DeleteDC(m); DeleteObject(bmp);
}

// acao "desligar" do item (tecla DEL); -1 se o item nao tem
static int delAct(int i) {
    if (i < 0) return -1;
    int a[3]; int n = visibleActs(i, a);
    for (int k = 0; k < n; ++k) { const char* op = ITEMS[i].acts[a[k]].op; if (op[0] == '-' || !strcmp(op, "0") || !strcmp(op, "D") || !strcmp(op, "!publica")) return a[k]; }
    return -1;
}
static bool onSettingsTab();
static void drawFooter(HDC dc, float open) {
    blendBmp(dc, P(48), rFooter.top - P(4), gRuleW, 2, gRule, gRuleW, 2, (int)(255 * open));
    int ym = (rFooter.top + rFooter.bottom) / 2 + P(2);
    std::wstring hint = gRunning ? T(L"Instalando... não feche o jogo nem esta janela.") : T(L"Feche o jogo antes de instalar ou desligar.");
    if (!onSettingsTab() || gRunning) text(dc, fSmall, rFooter.left, ym - P(8), hint, C_FAINT); else hint.clear();
    struct { const wchar_t* l; const wchar_t* k; } pr[] = {{findActive() ? T(L"PROCURAR") : T(L"SELECIONAR"), L"ENTER"}, {T(L"DESLIGAR"), L"DEL"}, {T(L"NAVEGAR"), L"UPDN"}, {T(L"ABAS"), findActive() ? L"TAB" : L"Q / E"}, {T(L"SAIR"), L"ESC"}};
    int x = rFooter.right;
    int dk = delAct(gSel); bool hasDel = dk >= 0;
    if (hasDel && !strcmp(ITEMS[gSel].acts[dk].op, "!publica")) pr[1].l = T(L"VOLTAR AO PÚBLICO");
    for (int k = 4; k >= 0; --k) {
        if (k == 1 && !hasDel) { gFootBtn[1] = RECT{}; continue; }
        int pw = promptWidth(dc, pr[k].l, pr[k].k); x -= pw;
        gFootBtn[k] = {x - P(6), ym - P(15), x + pw + P(6), ym + P(15)};
        if (gHoverBtn == 200 + k) fillAlpha(dc, gFootBtn[k], C_RED, 190);
        drawPrompt(dc, x, ym, pr[k].l, pr[k].k, C_WHITE); x -= P(26);
    }
    checkFit(L"rodape", rFooter.left + textSize(dc, fSmall, hint).cx, x);
}

static void drawToast(HDC dc) {
    double t = now() - gToastStart; if (t > 3.2) return;
    float a = t < 0.25 ? (float)(t / 0.25) : t > 2.7 ? (float)(1 - (t - 2.7) / 0.5) : 1.f;
    if (a <= 0) return;
    int bw = P(900), bh = P(130), x = (W - bw) / 2, y = P(240) + (int)((1 - a) * -P(16));
    fillAlpha(dc, RECT{0, 0, W, H}, RGB(0, 0, 0), (int)(150 * a));
    fillAlpha(dc, RECT{x + P(60), y + P(22), x + bw - P(70), y + bh - P(22)}, RGB(8, 7, 6), (int)(225 * a));
    blendBmp(dc, x, y, bw, bh, gBrushDark, P(900), P(130), (int)(255 * a));
    blendBmp(dc, x + P(4), y + P(3), bw - P(8), bh - P(6), gBrushDark, P(900), P(130), (int)(255 * a));
    SIZE z = textSize(dc, fToast, gToastTitle);
    // texto direto com cor misturada ao fundo para simular a opacidade
    text(dc, fToast, (W - z.cx) / 2, y + P(22), gToastTitle, mix(RGB(10, 9, 8), gToastBad ? C_REDHI : C_WHITE, a), P(3));
    SIZE z2 = textSize(dc, fSmall, gToastSub); checkFit(L"aviso: " + gToastTitle, z.cx + P(3) * (int)gToastTitle.size(), bw - P(130)); checkFit(L"aviso: " + gToastSub, z2.cx + (int)gToastSub.size(), bw - P(130));
    text(dc, fSmall, (W - z2.cx) / 2, y + P(84), gToastSub, mix(RGB(10, 9, 8), C_DIM, a), P(1));
}

static void drawModal(HDC dc) {
    float a = aModal.val(); if (gModal == M_NONE && a <= 0.01f) return;
    fillAlpha(dc, RECT{0, 0, W, H}, RGB(0, 0, 0), (int)(170 * a));
    const COLORREF bg = RGB(16, 14, 12);
    int bw = gMList.empty() && gModalText.size() < 220 ? P(640) : P(800);
    { int need = P(80); for (auto& b : gMB) need += promptWidth(dc, b.label, b.key) + P(34); bw = std::max(bw, std::min(need, W - P(60))); checkFit(L"botoes: " + gMTitle, need - P(34), bw); }   // botoes longos (alemao, frances): janela mais larga
    int tw = bw - P(80);
    int textH = wrappedHeight(dc, fBody, tw, gModalText);
    int rowH = P(28), rows = gMList.empty() ? 0 : (int)std::min<size_t>(gMList.size(), 8);
    int listH = rows ? rows * rowH + P(16) : 0, pwdH = (gModal == M_PASSWORD || gModal == M_TEXTNAME) ? P(54) : 0;
    int bh = P(84) + textH + P(14) + listH + pwdH + P(70);
    if (bh > H - P(40)) bh = H - P(40);
    int x = (W - bw) / 2, y = (H - bh) / 2 + (int)((1 - a) * P(14));
    fillAlpha(dc, RECT{x, y, x + bw, y + bh}, bg, (int)(250 * a));
    blendBmp(dc, x, y, bw, 2, gRule, gRuleW, 2, (int)(255 * a));
    blendBmp(dc, x, y + bh - 2, bw, 2, gRule, gRuleW, 2, (int)(255 * a));
    SIZE z = textSize(dc, fH2, gMTitle);
    checkFit(L"titulo: " + gMTitle, z.cx + P(2) * (int)gMTitle.size(), bw - P(40)); checkFit(L"altura: " + gMTitle, textH, y + bh - P(70) - listH - pwdH - (y + P(84)));
    text(dc, fH2, x + (bw - z.cx - P(2) * ((int)gMTitle.size() - 1)) / 2, y + P(20), gMTitle, mix(bg, C_WHITE, a), P(2));
    int cy = y + P(84);
    int maxText = y + bh - P(70) - listH - pwdH - cy;
    RECT tr = {x + P(40), cy, x + bw - P(40), cy + std::min(textH, maxText)};
    HGDIOBJ o = SelectObject(dc, fBody); SetTextColor(dc, mix(bg, RGB(214, 207, 194), a)); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, gModalText.c_str(), -1, &tr, DT_WORDBREAK | DT_NOPREFIX | (gModalText.size() < 220 && gMList.empty() ? DT_CENTER : DT_LEFT) | DT_END_ELLIPSIS); SelectObject(dc, o);
    cy = tr.bottom + P(14);
    if (rows) {   // lista (pastas encontradas, variantes, plano)
        if (gMSel < gMScroll) gMScroll = gMSel; if (gMSel >= gMScroll + rows) gMScroll = gMSel - rows + 1;
        bool pick = gModal != M_PLAN;
        for (int r = 0; r < rows; ++r) {
            int k = gMScroll + r; if (k >= (int)gMList.size()) break;
            int ry = cy + r * rowH;
            if (pick && k == gMSel) blendBmp(dc, x + P(26), ry - P(5), bw - P(52), rowH + P(10), gBrushRed, gBrushW, gBrushH, (int)(235 * a));
            std::wstring s = gMList[k]; HFONT f = pick ? (k == gMSel ? fItemB : fItem) : fSmall;
            RECT lr = {x + P(44), ry, x + bw - P(44), ry + rowH};
            HGDIOBJ o2 = SelectObject(dc, f); SetTextColor(dc, mix(bg, k == gMSel && pick ? RGB(255, 250, 242) : RGB(206, 199, 186), a));
            DrawTextW(dc, s.c_str(), -1, &lr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_PATH_ELLIPSIS); SelectObject(dc, o2);
        }
        if ((int)gMList.size() > rows) { std::wstring more = F(L"{}-{} de {}", {std::to_wstring(gMScroll + 1), std::to_wstring(std::min<int>(gMScroll + rows, (int)gMList.size())), std::to_wstring(gMList.size())}); SIZE mz = textSize(dc, fSmall, more); text(dc, fSmall, x + bw - P(40) - mz.cx, cy + rows * rowH, more, mix(bg, C_DIM, a)); }
        cy += listH;
    }
    if (gModal == M_PASSWORD || gModal == M_TEXTNAME) {   // campo de texto
        RECT fr = {x + P(160), cy, x + bw - P(160), cy + P(36)};
        fillAlpha(dc, fr, RGB(0, 0, 0), (int)(200 * a));
        HPEN pen = CreatePen(PS_SOLID, 1, mix(bg, C_WHITE, a * 0.6f)); HGDIOBJ op = SelectObject(dc, pen); HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, fr.left, fr.top, fr.right, fr.bottom); SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(pen);
        std::wstring shown = gPwdInput + L"|"; SIZE zs = textSize(dc, fItemB, shown);
        text(dc, fItemB, (fr.left + fr.right - zs.cx) / 2, (fr.top + fr.bottom - zs.cy) / 2, shown, mix(bg, C_WHITE, a), P(1));
    }
    // botoes
    int ym = y + bh - P(38), gap = P(34), total = 0; std::vector<int> ws;
    for (auto& b : gMB) { int w = promptWidth(dc, b.label, b.key); ws.push_back(w); total += w; }
    total += gap * (int)(gMB.size() > 0 ? gMB.size() - 1 : 0);
    int sx = x + (bw - total) / 2;
    for (size_t k = 0; k < gMB.size() && k < 4; ++k) {
        RECT br = {sx - P(10), ym - P(16), sx + ws[k] + P(10), ym + P(16)};
        if (gModalHover == (int)k) fillAlpha(dc, br, C_RED, (int)(200 * a));
        drawPrompt(dc, sx, ym, gMB[k].label, gMB[k].key, mix(bg, C_WHITE, a)); gMBR[k] = br; sx += ws[k] + gap;
    }
}

static void drawSidebar(HDC dc, float open); static void drawTip(HDC dc); static void drawPicker(HDC dc, float open); static bool pickerOpen(); static void drawConta(HDC dc, float open); static bool contaOpen();
static void render() {
    BitBlt(gBack, 0, 0, W, H, gBg, 0, 0, SRCCOPY);
    float open = aOpen.val();
    if (pickerOpen()) { drawPicker(gBack, open); return; }
    if (contaOpen()) { drawConta(gBack, open); return; }
    drawHeader(gBack, open);
    drawSidebar(gBack, open);
    drawList(gBack, open);
    float d = aDetail.val();
    drawDetail(gBack, gSel, d * open, (int)((1 - d) * P(8)));
    drawFooter(gBack, open);
    drawToast(gBack);
    drawModal(gBack);
    drawTip(gBack);
}

// ============================================================ animacao: timer so quando precisa
static bool contaBusy();
static bool anyAnim() {
    bool a = false;
    for (Anim* x : {&aOpen, &aSel, &aScroll, &aDetail, &aModal, &aTab, &aConta}) a |= x->live();
    for (auto& h : aHover) a |= h.live();
    if (now() - gToastStart < 3.3) a = true;
    if (gRunning || contaBusy()) a = true;
    return a;
}
static void kick() {
    InvalidateRect(gWnd, nullptr, FALSE);
    if (!gTimer && anyAnim()) { SetTimer(gWnd, 1, 15, nullptr); gTimer = true; }
}

// ============================================================ execucao do INSTALAR.bat
static bool gameRunning() {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{sizeof pe}; bool f = false;
    for (BOOL ok = Process32FirstW(s, &pe); ok; ok = Process32NextW(s, &pe)) if (!_wcsicmp(pe.szExeFile, L"RDR2.exe")) { f = true; break; }
    CloseHandle(s); return f;
}
#define WM_APP_LINE (WM_APP + 1)
#define WM_APP_DONE (WM_APP + 2)
struct RunCtx { HANDLE proc, rd; };
static void emitLines(std::string& acc, bool flush) {
    size_t pos;
    while ((pos = acc.find('\n')) != std::string::npos || (flush && !acc.empty())) {
        std::string line = pos == std::string::npos ? acc : acc.substr(0, pos);
        acc.erase(0, pos == std::string::npos ? acc.size() : pos + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line.find("Not same device") != std::string::npos) continue;
        PostMessageW(gWnd, WM_APP_LINE, 0, (LPARAM)new std::wstring(widen(line.c_str())));
    }
}
// Le a saida sem depender do fim do pipe: quando o processo termina, esvazia o que sobrou e encerra.
// (um processo neto que herdou o pipe nao consegue prender a janela em "EXECUTANDO")
static DWORD WINAPI reader(LPVOID p) {
    RunCtx* c = (RunCtx*)p; std::string acc; char buf[1024];
    for (;;) {
        DWORD avail = 0, n = 0;
        bool pipeOk = PeekNamedPipe(c->rd, nullptr, 0, nullptr, &avail, nullptr) != 0;
        if (pipeOk && avail) { if (ReadFile(c->rd, buf, avail < sizeof buf ? avail : sizeof buf, &n, nullptr) && n) { acc.append(buf, n); emitLines(acc, false); } continue; }
        if (WaitForSingleObject(c->proc, pipeOk ? 40 : 200) == WAIT_OBJECT_0) {
            for (int k = 0; k < 10; ++k) {   // ultimas linhas
                if (!PeekNamedPipe(c->rd, nullptr, 0, nullptr, &avail, nullptr) || !avail) break;
                if (ReadFile(c->rd, buf, avail < sizeof buf ? avail : sizeof buf, &n, nullptr) && n) acc.append(buf, n);
            }
            break;
        }
    }
    emitLines(acc, true);
    DWORD rc = 1; GetExitCodeProcess(c->proc, &rc);
    CloseHandle(c->proc); CloseHandle(c->rd); delete c;
    PostMessageW(gWnd, WM_APP_DONE, rc, 0);
    return 0;
}
static void toast(const std::wstring& t, const std::wstring& s, bool bad) { gToastTitle = t; gToastSub = s; gToastBad = bad; gToastStart = now(); kick(); }
static void startOp(int item, int act);
#include "manager.inc"
#include "tabs.inc"
#include "idioma.inc"
#include "nuvem.inc"
#include "conta.inc"
#include "amigos.inc"
#include "convites.inc"
static bool inFriendsTab();
static bool pickerOpen() { return gPick; }
static bool onSettingsTab() { return gTab == TAB_AJUSTES || inFriendsTab(); }   // abas que nao mexem no jogo
static bool gPirateNow() { return gPirate.pirate; }
static bool gSessionBlockedNow() { return sessionBlocked(); }
static bool gSavedMode() { return gS.mode == "guardado"; }
static St dynState(int n) { if (n < 0 || n >= (int)gDyn.size()) return ST_UNKNOWN; auto s = gDyn[n].ev.st; return s == mm::St::Installed ? ST_ON : s == mm::St::Off ? ST_OFF : ST_ABSENT; }
static const wchar_t* dynStatusAt(int n) { return n >= 0 && n < (int)gDyn.size() ? dynStatus(gDyn[n]) : nullptr; }
static const wchar_t* dynMarkAt(int n) { return n >= 0 && n < (int)gDyn.size() ? dynMark(gDyn[n]) : nullptr; }
static bool dynBad(int n) { if (n < 0 || n >= (int)gDyn.size()) return false; auto s = gDyn[n].ev.st; return s == mm::St::Conflict || s == mm::St::MissingDep || s == mm::St::Review || s == mm::St::Unsupported; }
static void writePrivateSession();
static void askCode() {
    openModal(M_PASSWORD, T(L"SESSÃO PRIVADA"), T(L"Digite o código de sessão (de 4 a 32 letras ou números; maiúsculas viram minúsculas). Para entrar na sessão de um amigo, use o código dele. Para criar a sua, um código difícil deixa estranhos de fora."), {{T(L"CRIAR OU ENTRAR"), L"ENTER", B_CREATE_PWD}, {T(L"GERAR CÓDIGO"), L"F2", B_GENPWD}, {T(L"CANCELAR"), L"ESC", B_CANCEL}});
}
static void startOp(int item, int act) {
    const Item& it = ITEMS[item]; const char* op = it.acts[act].op;
    if (managerOp(item, op)) return;
    if (gSavedMode() && strcmp(op, "!jogo") && strcmp(op, "!mods") && strcmp(op, "!privada") && strcmp(op, "!publica")) { info(T(L"MODS GUARDADOS"), T(L"Os mods estão guardados para o Online. Use \"Restaurar mods\" antes de instalar, ligar ou desligar.")); return; }
    if (!strcmp(op, "!jogo") || !strcmp(op, "!mods")) {
        std::wstring path = !strcmp(op, "!jogo") ? gGame : gDir;
        ShellExecuteW(gWnd, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL); return;
    }
    if (!strcmp(op, "!privada") || !strcmp(op, "!publica")) {
        if (gSessionBlockedNow() && !(!strcmp(op, "!publica") && !gPirateNow())) { info(gPirateNow() ? T(L"CÓPIA PIRATA") : T(L"MODS INSTALADOS"), blockText()); return; }
        if (gameRunning()) { info(T(L"O JOGO ESTÁ ABERTO"), T(L"Feche o Red Dead Redemption 2 antes de mudar a sessão do Online.")); return; }
        if (!ensureGameWritable()) return;
        if (!strcmp(op, "!publica")) {
            bool ok = DeleteFileW(privateFile().c_str()) || !exists(privateFile());
            refreshStatus();
            gLog.clear(); gLog.push_back(ok ? T(L" OK    startup.meta apagado: o Online volta para as sessões públicas.") : T(L" ERRO  não consegui apagar o startup.meta."));
            gLastRc = ok ? 0 : 1; toast(ok ? T(L"SESSÃO PÚBLICA") : T(L"ALGO DEU ERRADO"), ok ? T(L"O arquivo da sessão privada foi apagado") : T(L"Veja a linha em vermelho"), !ok); if (ok) roomTouched();
            return;
        }
        gPwdInput = gPrivatePwd; gModalItem = item; gModalAct = act; askCode();
        return;
    }
    if (gRunning) return;
    if (!exists(gBat)) { info(T(L"ATENÇÃO"), T(L"Não achei o INSTALAR.bat ao lado deste programa. Deixe os dois na mesma pasta.")); return; }
    if (gameRunning()) { info(T(L"O JOGO ESTÁ ABERTO"), T(L"Feche o Red Dead Redemption 2 antes de instalar, ligar ou desligar mods.")); return; }
    if (!ensureGameWritable()) return;
    std::wstring cmd = L"cmd.exe /d /c \"" + gBat + L"\" gui " + widen(op);
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE}; HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{sizeof si}; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    si.hStdOutput = wr; si.hStdError = wr; si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cl(cmd.begin(), cmd.end()); cl.push_back(0);
    if (!CreateProcessW(nullptr, cl.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, gDir.c_str(), &si, &pi)) { CloseHandle(rd); CloseHandle(wr); return; }
    CloseHandle(wr); CloseHandle(pi.hThread);
    gLog.clear(); gRunning = true; gRunStart = now(); gRunLabel = it.name;
    RunCtx* c = new RunCtx{pi.hProcess, rd};
    HANDLE th = CreateThread(nullptr, 0, reader, c, 0, nullptr); if (th) CloseHandle(th);
    kick();
}
static void requestAct(int item, int act) {
    if (gRunning || item < 0) return;
    const Item& it = ITEMS[item];
    if (it.confirmCloth && it.acts[act].op[0] != '!' && it.acts[act].op[0] != '#' && !gSavedMode()) {
        gModalItem = item; gModalAct = act;
        openModal(M_CLOTH, T(L"TROCAR O MOD DE ROUPA"), T(L"Antes de trocar o mod de roupa: no jogo, vista uma roupa ORIGINAL do jogo e salve. Se ainda não usou nenhuma roupa de mod, pode seguir."), {{T(L"CONTINUAR"), L"ENTER", B_CONTINUE}, {T(L"CANCELAR"), L"ESC", B_CANCEL}});
        return;
    }
    startOp(item, act);
}
// Sessao privada do Online: startup.meta em x64\data com a senha depois do fechamento do XML.
// Conteudo conforme o arquivo compartilhado por jogadores (Steam, discussao do RDR2).
const char* STARTUP_META =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n"
    "<CDataFileMgr__ContentsOfDataFileXml>\r\n"
    " <disabledFiles />\r\n"
    " <includedXmlFiles itemType=\"CDataFileMgr__DataFileArray\" />\r\n"
    " <includedDataFiles />\r\n"
    " <dataFiles itemType=\"CDataFileMgr__DataFile\">\r\n"
    "  <Item>\r\n   <filename>platform:/data/cdimages/scaleform_platform_pc.rpf</filename>\r\n   <fileType>RPF_FILE</fileType>\r\n  </Item>\r\n"
    "  <Item>\r\n   <filename>platform:/data/ui/value_conversion.rpf</filename>\r\n   <fileType>RPF_FILE</fileType>\r\n  </Item>\r\n"
    "  <Item>\r\n   <filename>platform:/data/ui/widgets.rpf</filename>\r\n   <fileType>RPF_FILE</fileType>\r\n  </Item>\r\n"
    "  <Item>\r\n   <filename>platform:/textures/ui/ui_photo_stickers.rpf</filename>\r\n   <fileType>RPF_FILE</fileType>\r\n  </Item>\r\n"
    "  <Item>\r\n   <filename>platform:/textures/ui/ui_platform.rpf</filename>\r\n   <fileType>RPF_FILE</fileType>\r\n  </Item>\r\n"
    "  <Item>\r\n   <filename>platform:/data/ui/stylesCatalog</filename>\r\n   <fileType>aWeaponizeDisputants</fileType> <!-- collision -->\r\n  </Item>\r\n"
    "  <Item>\r\n   <filename>platform:/data/cdimages/scaleform_frontend.rpf</filename>\r\n   <fileType>RPF_FILE_PRE_INSTALL</fileType>\r\n  </Item>\r\n"
    "  <Item>\r\n   <filename>platform:/textures/ui/ui_startup_textures.rpf</filename>\r\n   <fileType>RPF_FILE</fileType>\r\n  </Item>\r\n"
    "  <Item>\r\n   <filename>platform:/data/ui/startup_data.rpf</filename>\r\n   <fileType>RPF_FILE</fileType>\r\n  </Item>\r\n"
    " </dataFiles>\r\n"
    " <contentChangeSets itemType=\"CDataFileMgr__ContentChangeSet\" />\r\n"
    " <patchFiles />\r\n"
    "</CDataFileMgr__ContentsOfDataFileXml>\r\n";
static bool writeStartup(const std::string& pwd) {
    std::wstring dir = gGame + L"\\x64\\data";
    CreateDirectoryW((gGame + L"\\x64").c_str(), nullptr); CreateDirectoryW(dir.c_str(), nullptr);
    std::wstring tmp = privateFile() + L".tmp";
    bool ok = false;
    if (FILE* f = _wfopen(tmp.c_str(), L"wb")) {
        ok = fputs(STARTUP_META, f) >= 0 && fputs((pwd + "\r\n").c_str(), f) >= 0;
        ok = (fclose(f) == 0) && ok;
        if (ok) ok = MoveFileExW(tmp.c_str(), privateFile().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        if (!ok) { DWORD e = GetLastError(); DeleteFileW(tmp.c_str()); SetLastError(e); }
    }
    return ok;
}
static void writePrivateSession() {
    std::string pwd; for (wchar_t c : gPwdInput) pwd.push_back((char)c);
    bool ok = writeStartup(pwd); DWORD err = GetLastError(); refreshStatus();
    gLog.clear();
    if (ok) { gLog.push_back(F(L" OK    Sessão privada criada: {}", {privateFile()})); gLog.push_back(F(L"       Código: {}", {gPwdInput})); }
    else gLog.push_back(F(L" ERRO  não consegui gravar {} (erro {})", {privateFile(), std::to_wstring(err)}));
    gLastRc = ok ? 0 : 1;
    toast(ok ? T(L"SESSÃO PRIVADA") : T(L"ALGO DEU ERRADO"), ok ? F(L"Código: {}", {gPwdInput}) : T(L"Veja a linha em vermelho"), !ok);
}

// ============================================================ selecao e entrada
static void select(int i) { select(i, true); }
static void select(int i, bool animate) {
    if (i < 0) i = 0; if (i >= NITEMS) i = NITEMS - 1;
    if (i == gSel) return;
    gPrevSel = gSel; gSel = i;
    float from = aSel.val();
    if (animate) aSel.go(from, (float)gRowRects[i].top, 0.17); else aSel.go((float)gRowRects[i].top, (float)gRowRects[i].top, 0.001);
    aDetail.go(0, 1, 0.20);
    for (auto& h : aHover) h.go(0, 0, 0.001);
    gHoverBtn = -1;
    ensureVisible(i); kick();
}
static int rowAt(int x, int y) {
    if (x < rList.left - P(8) || x > rList.right || y < rList.top || y > rList.bottom) return -1;
    int cy = y - rList.top + (int)aScroll.val(), cx = x - rList.left;
    for (int i = 0; i < NITEMS; ++i) { const RECT& r = gRowRects[i]; if (cy >= r.top && cy < r.bottom && cx >= -P(8) && cx <= r.right) return i; }
    return -1;
}
static int btnAt(int x, int y) { POINT p{x, y}; for (int k = 0; k < gNBtn; ++k) if (PtInRect(&gBtn[k], p)) return k; return -1; }
static void setHoverBtn(int k) {
    if (k == gHoverBtn) return;
    for (int j = 0; j < 3; ++j) { float v = aHover[j].val(); aHover[j].go(v, j == k ? 1.f : 0.f, 0.12); }
    gHoverBtn = k; kick();
}

// ------------------------------------------------------------ copiar e colar nas caixas de texto
static std::wstring codeChars(const std::wstring& t) {   // so o que o codigo de sessao aceita; minusculas, porque a fonte do titulo mostra tudo em maiusculas
    std::wstring o; for (wchar_t c : t) { if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a'); if ((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9')) o += c; }
    return o.substr(0, 32);
}
static std::wstring codeFrom(const std::wstring& t) {   // colou o convite inteiro: vale a linha "Código: xxxx", em qualquer idioma
    std::wistringstream f(t); std::wstring l;
    while (std::getline(f, l)) { size_t p = l.rfind(L':'); if (p == std::wstring::npos) continue; std::wstring v = l.substr(p + 1); while (!v.empty() && iswspace(v.back())) v.pop_back(); while (!v.empty() && iswspace(v[0])) v.erase(0, 1);
        if (v.size() >= 4 && codeChars(v).size() == v.size()) return codeChars(v); }
    return codeChars(t);
}
static void modalType(const std::wstring& t) {
    if (gModal == M_PASSWORD) gPwdInput = (gPwdInput + codeChars(t)).substr(0, 32);
    else for (wchar_t c : t) { if (c == L'\r' || c == L'\n') break; if (c >= 32 && c != 127 && gPwdInput.size() < 30) gPwdInput.push_back(c); }
    kick();
}
static bool modalClip(WPARAM key) {   // Ctrl+C, Ctrl+X e Ctrl+V; true = tratado
    bool ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0, shift = GetKeyState(VK_SHIFT) < 0;
    if ((ctrl && key == 'V') || (shift && key == VK_INSERT)) {
        std::wstring s = pasteText().substr(0, 2000);
        if (gModal == M_PASSWORD) { std::wstring c = codeFrom(s); if (!c.empty()) gPwdInput = c; kick(); }   // o codigo colado substitui o que estava la
        else modalType(s);
        return true; }
    if (ctrl && (key == 'C' || key == 'X' || key == VK_INSERT)) { if (!gPwdInput.empty()) copyText(gPwdInput); if (key == 'X') gPwdInput.clear(); kick(); return true; }
    return false;
}

// ============================================================ janela
static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (gPick && pickInput(msg, wp, lp)) return 0;
    if (!gPick && contaOpen() && contaInput(msg, wp, lp)) return 0;
    switch (msg) {
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; ScreenToClient(h, &p);
        if (PtInRect(&rClose, p) || PtInRect(&rMin, p)) return HTCLIENT;
        if (p.y < P(HEADER_RULE_Y) && !gModal) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        render(); BitBlt(dc, 0, 0, W, H, gBack, 0, 0, SRCCOPY);
        EndPaint(h, &ps); return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSELEAVE: gHoverRow = -1; gTabHover = -1; gTip.clear(); setHoverBtn(-1); kick(); return 0;
    case WM_TIMER: {
        if (wp == TIMER_BEAT) { friendsBeat(); return 0; } if (wp == TIMER_FIND) { findNow(); return 0; }
        if (!anyAnim()) { KillTimer(h, 1); gTimer = false; }
        if (aOpen.val() >= 1.f && (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_LAYERED)) SetWindowLongW(h, GWL_EXSTYLE, GetWindowLongW(h, GWL_EXSTYLE) & ~WS_EX_LAYERED);
        else if (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_LAYERED) SetLayeredWindowAttributes(h, 0, (BYTE)(255 * aOpen.val()), LWA_ALPHA);
        InvalidateRect(h, nullptr, FALSE); return 0;
    }
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp); POINT p{x, y};
        TRACKMOUSEEVENT tme{sizeof tme, TME_LEAVE, h, 0}; TrackMouseEvent(&tme);
        if (gModal) { int mh = -1; for (int k = 0; k < (int)gMB.size() && k < 4; ++k) if (PtInRect(&gMBR[k], p)) mh = k; if (mh != gModalHover) { gModalHover = mh; kick(); } SetCursor(LoadCursor(nullptr, mh >= 0 ? IDC_HAND : IDC_ARROW)); return 0; }
        int r = rowAt(x, y); if (r != gHoverRow) { gHoverRow = r; kick(); }
        int b = PtInRect(&rMin, p) ? 100 : PtInRect(&rClose, p) ? 101 : btnAt(x, y);
        for (int k = 0; k < 5 && b < 0; ++k) if (PtInRect(&gFootBtn[k], p)) b = 200 + k;
        int th = -1; for (int k = 0; k < TAB_N; ++k) if (PtInRect(&gTabRect[k], p)) th = k; if (PtInRect(&gProfRect, p)) th = PROF_HOVER;
        if (th != gTabHover) { gTabHover = th; kick(); }
        std::wstring tip = gSessionBlockedNow() && (th == TAB_SESSAO || (gTab == TAB_SESSAO && PtInRect(&rDetail, p))) ? blockText() : L"";
        if (tip != gTip || (!tip.empty() && (abs(p.x - gTipAt.x) > 2 || abs(p.y - gTipAt.y) > 2))) { gTip = tip; gTipAt = p; kick(); }
        if (th >= 0) { SetCursor(LoadCursor(nullptr, IDC_HAND)); }
        if (b >= 100) { if (gHoverBtn != b) { gHoverBtn = b; for (auto& a : aHover) a.go(a.val(), 0, .12); kick(); } }
        else setHoverBtn(gRunning ? -1 : b);
        SetCursor(LoadCursor(nullptr, (b >= 0 || r >= 0) ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT) return TRUE; break;
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp); POINT p{x, y};
        if (gModal) { for (int k = 0; k < (int)gMB.size() && k < 4; ++k) if (PtInRect(&gMBR[k], p)) { modalButton(gMB[k].id); break; } return 0; }
        if (PtInRect(&rClose, p)) { PostMessageW(h, WM_CLOSE, 0, 0); return 0; }
        if (PtInRect(&rMin, p)) { ShowWindow(h, SW_MINIMIZE); return 0; }
        int b = btnAt(x, y); if (b >= 0) { requestAct(gSel, gBtnAct[b]); return 0; }
        static const WPARAM footKeys[5] = {VK_RETURN, VK_DELETE, VK_DOWN, 'E', VK_ESCAPE};
        for (int k = 0; k < 5; ++k) if (PtInRect(&gFootBtn[k], p)) { SendMessageW(h, WM_KEYDOWN, footKeys[k], 0); return 0; }
        if (PtInRect(&gProfRect, p)) { openConta(false); return 0; }
        for (int k = 0; k < TAB_N; ++k) if (PtInRect(&gTabRect[k], p)) { switchTab(k); return 0; }
        int r = rowAt(x, y); if (r >= 0) select(r);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        int r = rowAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (r >= 0 && !gModal) { select(r); int a[3]; if (visibleActs(r, a)) requestAct(r, a[0]); }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (gModal) return 0;
        float d = -GET_WHEEL_DELTA_WPARAM(wp) / 120.f * gRowH * 3;
        float t = gScrollTarget + d; if (t < 0) t = 0; if (t > maxScroll()) t = maxScroll();
        gScrollTarget = t; aScroll.go(aScroll.val(), t, 0.18); kick(); return 0;
    }
    case WM_KEYDOWN: {
        if (gModal) {
            if (gModal == M_PASSWORD || gModal == M_TEXTNAME) {
                if (modalClip(wp)) return 0;
                if (wp == VK_BACK) { if (!gPwdInput.empty()) gPwdInput.pop_back(); kick(); return 0; } }
            if (!gMList.empty() && (wp == VK_UP || wp == VK_DOWN || wp == VK_PRIOR || wp == VK_NEXT)) {
                int d = wp == VK_UP ? -1 : wp == VK_DOWN ? 1 : wp == VK_PRIOR ? -8 : 8;
                gMSel = std::max(0, std::min((int)gMList.size() - 1, gMSel + d)); kick(); return 0; }
            std::wstring key = wp == VK_RETURN ? L"ENTER" : wp == VK_ESCAPE ? L"ESC" : wp == VK_F2 ? L"F2" : L"";
            if (key.empty() && wp >= 'A' && wp <= 'Z' && gModal != M_PASSWORD && gModal != M_TEXTNAME) key = std::wstring(1, (wchar_t)wp);
            for (auto& b : gMB) if (b.key == key) { modalButton(b.id); return 0; }
            if (wp == VK_ESCAPE) modalButton(B_CANCEL);   // Esc sempre fecha sem mudar nada
            return 0;
        }
        if (findActive() && findKey(wp)) return 0;
        if (wp == 'C' && GetKeyState(VK_CONTROL) < 0) {   // com "Sessão privada" escolhida, Ctrl+C copia o codigo dela
            if (gSel >= 0 && gSel < NITEMS && ITEMS[gSel].kind == K_PRIVATE && !gPrivatePwd.empty() && copyText(gPrivatePwd)) toast(T(L"CÓDIGO COPIADO"), F(L"Código: {}", {gPrivatePwd}), false);
            return 0; }
        switch (wp) {
            case 'P': openConta(false); break;
            case VK_UP: select(gSel - 1); break;
            case VK_DOWN: select(gSel + 1); break;
            case VK_PRIOR: select(gSel - 8); break;
            case VK_NEXT: select(gSel + 8); break;
            case 'Q': switchTab(((int)gTab + TAB_N - 1) % TAB_N); break;
            case 'E': case VK_TAB: switchTab(((int)gTab + 1) % TAB_N); break;
            case VK_HOME: select(0); break;
            case VK_END: select(NITEMS - 1); break;
            case VK_RETURN: case VK_SPACE: { int a[3]; if (visibleActs(gSel, a)) requestAct(gSel, a[0]); break; }
            case VK_DELETE: case VK_BACK: {
                int k = delAct(gSel); if (k >= 0) requestAct(gSel, k);
                break;
            }
            case VK_ESCAPE: PostMessageW(h, WM_CLOSE, 0, 0); break;
        }
        return 0;
    }
    case WM_CHAR: {
        if (findActive()) { findType(std::wstring(1, (wchar_t)wp)); return 0; }
        if ((gModal == M_TEXTNAME || gModal == M_PASSWORD) && wp >= 32) modalType(std::wstring(1, (wchar_t)wp));
        return 0;
    }
    case WM_APP_LINE: {
        std::wstring* w = (std::wstring*)lp; gLog.push_back(*w); delete w;
        if (gLog.size() > 300) gLog.erase(gLog.begin());
        kick(); return 0;
    }
    case WM_APP_CORE: coreDone((CoreJob*)lp); return 0;
    case WM_APP_CONTA: contaDone((CtJob*)lp); return 0;
    case WM_APP_PROG: { if (gRunning && !gLog.empty()) { gLog.resize(1); gLog.push_back(F(L"       {} arquivo(s)...", {std::to_wstring((int)wp)})); kick(); } return 0; }
    case WM_APP_FOUND: { auto* v = (std::vector<mm::Found>*)lp; if (gSearching) { gSearching = false; gLog.clear(); } showFound(*v); delete v; kick(); return 0; }
    case WM_APP_INBOX: {
        EnterCriticalSection(&gPkgCs); gPkgs = gPkgsShared; LeaveCriticalSection(&gPkgCs);
        if (!gRunning) mm::loadState(gL, gS);
        rebuildAll(); showAdded(); kick(); return 0; }
    case WM_APP_DONE: {
        gRunning = false; gLastRc = (int)wp; updateSessionBlock(); refreshStatus();
        if (gLastRc == 0) toast(T(L"PRONTO"), gRunLabel, false); else toast(T(L"ALGO DEU ERRADO"), T(L"Veja as linhas em vermelho"), true);
        kick(); return 0;
    }
    case WM_ACTIVATEAPP: if (wp) dropNotices(); if (wp && !gRunning) { if (gHaveGame) mm::loadState(gL, gS); if (gScanEvt) SetEvent(gScanEvt); rebuildAll(); kick(); } return 0;
    case WM_CLOSE:
        if (gRunning) { toast(T(L"AGUARDE"), T(L"Espere a operação terminar antes de fechar"), true); return 0; }
        DestroyWindow(h); return 0;
    case WM_APP_NOTICE: noticeMsg(lp); return 0;
    case WM_DESTROY: dropNotices(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void loadFonts() {
    int ids[] = {IDR_FONT_BEBAS, IDR_FONT_ARVO, IDR_FONT_ARVOB, IDR_FONT_ARVOI};
    for (int id : ids) {
        HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA); if (!r) continue;
        HGLOBAL g = LoadResource(nullptr, r); DWORD sz = SizeofResource(nullptr, r); DWORD n = 0;
        AddFontMemResourceEx(LockResource(g), sz, nullptr, &n);
    }
}
static bool saveShot(const wchar_t* path) {
    BITMAPFILEHEADER fh{}; BITMAPINFOHEADER ih{}; ih.biSize = sizeof ih; ih.biWidth = W; ih.biHeight = -H; ih.biPlanes = 1; ih.biBitCount = 32;
    DWORD sz = W * H * 4; fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + sz;
    for (int i = 0; i < W * H; ++i) ((uint32_t*)gBackBits)[i] |= 0xFF000000u;   // GDI zera o alfa; o BMP nao deve
    FILE* f = _wfopen(path, L"wb"); if (!f) return false;
    fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(gBackBits, sz, 1, f); fclose(f); return true;
}

static void selectByName(const std::wstring& nm) { for (int i = 0; i < NITEMS; ++i) if (std::wstring(ITEMS[i].name).find(nm) == 0) { gSel = i; break; } }
static void testCore(const std::wstring& op) {   // operacoes de teste (--core), executadas na hora
    std::string o = N8(op);
    size_t at = o.find('@');   // "i@Nome" -> indice do mod baixado pelo titulo
    if (at != std::string::npos) { std::string nm = o.substr(at + 1), tail; size_t c = nm.find(':'); if (c != std::string::npos) { tail = nm.substr(c); nm = nm.substr(0, c); }
        int idx = -1; for (int k = 0; k < (int)gDyn.size(); ++k) if (N8(gDyn[k].title).rfind(nm, 0) == 0) { idx = k; break; }
        o = o.substr(0, at) + ":" + std::to_string(idx) + tail; if (idx < 0) { gLog.push_back(L" ERRO  (teste) mod não achado: " + W8(nm)); return; } }
    if (o == "salvar") modalButton((gModal = M_REMOVEALL, B_SAVE_REMOVE));
    else if (o == "sobras") modalButton((gModal = M_REMOVEALL, B_SAVE_REST));
    else if (o == "apagar") modalButton((gModal = M_FOREVER, B_FOREVER_GO));
    else if (o == "restaurar") doRestore(false);
    else if (o == "restaurar!") doRestore(true);
    else if (o == "dialogo-remover") askRemoveAll();
    else if (o == "dialogo-sempre") askForever();
    else if (o == "dialogo-pasta") showFound(mm::discover(windowsSources()));
    else if (o == "dialogo-admin") { openModal(M_ADMIN, T(L"PERMISSÃO DO WINDOWS"), T(L"A pasta do jogo fica em um lugar protegido do Windows. Para instalar, ligar, desligar ou remover mods, abra esta janela como administrador.\n\nA Pasta de mods e a lista funcionam sem isso."), {{T(L"REABRIR COMO ADMINISTRADOR"), L"ENTER", B_ADMIN}, {T(L"CANCELAR"), L"ESC", B_CANCEL}}); }
    else if (o.rfind("v:", 0) == 0) { int n = atoi(o.c_str() + 2); size_t c2 = o.find(':', 2); int k = c2 == std::string::npos ? 0 : atoi(o.c_str() + c2 + 1); if (n < (int)gDyn.size()) { gVariant[gDyn[n].pkg.fingerprint] = k; rebuildAll(); } }
    else if (o.rfind("u!:", 0) == 0 || o.rfind("u:", 0) == 0) { bool wipe = o[1] == '!'; int n = atoi(o.c_str() + (wipe ? 3 : 2)); if (n < (int)gDyn.size()) { std::string mid = gDyn[n].modId; runCore(T(L"Desinstalar"), [mid, wipe]() { mm::Layout L = gL; mm::State s; mm::loadState(L, s); return mm::uninstall(L, s, mid, wipe); }); } }
    else managerOp(-1, ("#" + o).c_str());
    rebuildAll();
}
static std::string gMoveErr;
static void initLog() {   // avisos da abertura, no idioma atual
    if (!gRecovered.empty()) { gLog.push_back(logLine(gRecoveredOk, gRecovered)); gLastRc = gRecoveredOk ? 0 : 1; }
    if (!gMissingGame.empty()) { gLog.push_back(F(L" ERRO  Pasta do jogo não encontrada: {}", {gMissingGame})); gLog.push_back(L"       " + TR(gMissingWhy)); gLastRc = 1; }
    if (!gMoveErr.empty()) gLog.push_back(F(L" AVISO  {}", {C8(gMoveErr)}));
}
static void firstRun() {   // depois do idioma: acha a pasta do jogo, ou avisa que ela sumiu
    if (gAskFolder) { gLog.clear(); gLog.push_back(T(L" Procurando o jogo...")); HANDLE th = CreateThread(nullptr, 0, discoverThread, nullptr, 0, nullptr); if (th) CloseHandle(th); }
    else if (!gMissingGame.empty()) ensureGameWritable();
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR, int) {
    QueryPerformanceFrequency(&gFreq);
    int argc; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const wchar_t* shot = nullptr; int shotSel = -1; const wchar_t* autoOp = nullptr; bool shotModal = false, shotToast = false, shotModalPwd = false, checkHeader = false; const wchar_t* senhaArg = nullptr;
    const wchar_t* appArg = nullptr; const wchar_t* baseArg = nullptr; const wchar_t* langArg = nullptr; bool shotPick = false; const wchar_t* selName = nullptr; bool meioTroca = false; std::vector<std::wstring> coreOps, contaSteps; bool testCloud = false;
    for (int i = 1; i < argc; ++i) {   // opcoes de teste (nao aparecem para o usuario)
        if (!wcscmp(argv[i], L"--shot") && i + 1 < argc) shot = argv[++i];
        else if (!wcscmp(argv[i], L"--sel") && i + 1 < argc) shotSel = _wtoi(argv[++i]);
        else if (!wcscmp(argv[i], L"--selnome") && i + 1 < argc) selName = argv[++i];
        else if (!wcscmp(argv[i], L"--auto") && i + 1 < argc) autoOp = argv[++i];
        else if (!wcscmp(argv[i], L"--core") && i + 1 < argc) coreOps.push_back(argv[++i]);
        else if (!wcscmp(argv[i], L"--appdata") && i + 1 < argc) appArg = argv[++i];
        else if (!wcscmp(argv[i], L"--base") && i + 1 < argc) baseArg = argv[++i];   // teste: faz o papel do %LOCALAPPDATA%
        else if (!wcscmp(argv[i], L"--modal")) shotModal = true;
        else if (!wcscmp(argv[i], L"--modal-senha")) shotModalPwd = true;
        else if (!wcscmp(argv[i], L"--scale") && i + 1 < argc) gForceScale = (float)_wtof(argv[++i]);
        else if (!wcscmp(argv[i], L"--check-header")) checkHeader = true;
        else if (!wcscmp(argv[i], L"--senha") && i + 1 < argc) senhaArg = argv[++i];
        else if (!wcscmp(argv[i], L"--toast")) shotToast = true;
        else if (!wcscmp(argv[i], L"--aba") && i + 1 < argc) { std::wstring a = argv[++i]; gTab = a == L"sessao" ? TAB_SESSAO : a == L"ajustes" ? TAB_AJUSTES : a == L"amigos" ? TAB_AMIGOS : a == L"pedidos" ? TAB_PEDIDOS : a == L"convites" ? TAB_CONVITES : TAB_MODS; }
        else if (!wcscmp(argv[i], L"--lang") && i + 1 < argc) langArg = argv[++i];
        else if (!wcscmp(argv[i], L"--tela-idioma")) shotPick = true;
        else if (!wcscmp(argv[i], L"--conta") && i + 1 < argc) contaSteps.push_back(argv[++i]);
        else if (!wcscmp(argv[i], L"--nuvem") && i + 1 < argc) testCloud = cloudTestServer(argv[++i]);   // teste: servidor falso neste PC
        else if (!wcscmp(argv[i], L"--tip-pirata")) { gTip = L"#"; }
        else if (!wcscmp(argv[i], L"--meio-troca")) { meioTroca = true; }
    }
    gShotMode = shot != nullptr; gCloudOff = gShotMode && !testCloud;   // foto de teste nunca fala com o servidor de verdade
    int other = takeInstance();
    if (!shot && other == 1) { HWND o = FindWindowW(WND_CLASS, nullptr); if (o) { ShowWindow(o, SW_RESTORE); SetForegroundWindow(o); } return 0; }
    if (!shot && other == 2) { MessageBoxW(nullptr, L"O app antigo, Mods do RDR2, está aberto. Feche-o e abra o DeadEye Launcher de novo." /* o app antigo so existe em portugues */, L"DeadEye Launcher", MB_OK | MB_ICONINFORMATION); return 0; }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    gDir = exe; gDir = gDir.substr(0, gDir.find_last_of(L"\\/"));
    gBat = gDir + L"\\INSTALAR.bat";
    // pasta do app: %LOCALAPPDATA%\DeadEyeLauncher (resolvida pelo Windows); a do nome antigo e renomeada
    fs::path appRoot;
    if (appArg) appRoot = appArg;
    else if (baseArg) appRoot = mm::appDataRoot(baseArg, &gMoveErr);
    else { PWSTR la = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &la))) { appRoot = mm::appDataRoot(la, &gMoveErr); CoTaskMemFree(la); } }
    std::string initErr; gL.init(appRoot, &initErr);
    initPhrases(); bool askLang = !loadLang() && !gShotMode;
    if (langArg) for (int l = 0; l < LANG_N; ++l) if (widen(LANG_CODE[l]) == langArg) { gLang = (Lang)l; askLang = false; }
    gHasLauncher = exists(gBat) && exists(gDir + L"\\arquivos");
    loadGuests();
    setupTools(); setupProgress();
    gCur.build(fs::path(gDir) / L"arquivos");
    { fs::path g; if (mm::loadConfig(gL.app, g)) { std::string why; if (mm::isGameRoot(g, &why)) bindGame(g); else { gMissingGame = g.wstring(); gMissingWhy = W8(why); } } else gAskFolder = true; }
    gLog.clear(); initLog();
    if (gShotMode) scanInboxNow();
    loadFonts();
    buildDyn(); buildItems();
    createResources(); buildFlags();
    contaStart();   // depois da escala: a foto ja e lida no tamanho certo
    refreshStatus();
    rebuildAll();   // de novo, agora com o estado lido (sessao privada, mods no jogo)
    if (selName) selectByName(selName);
    if (!gHasLauncher && !selName) gSel = 0;   // so com mods baixados a lista ainda vai crescer: comeca no topo
    if (gSel < 0 || gSel >= NITEMS) gSel = 0;
    aSel.go((float)gRowRects[gSel].top, (float)gRowRects[gSel].top, 0.001);
    aDetail.go(1, 1, 0.001); aScroll.go(0, 0, 0.001); aModal.go(0, 0, 0.001);

    WNDCLASSEXW wc{sizeof wc}; wc.style = CS_DBLCLKS | CS_DROPSHADOW; wc.lpfnWndProc = wndProc; wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.lpszClassName = WND_CLASS;
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APP)); wc.hIconSm = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    RegisterClassExW(&wc);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - W) / 2, y = wa.top + ((wa.bottom - wa.top) - H) / 2;
    gWnd = CreateWindowExW(shot ? 0 : WS_EX_LAYERED, wc.lpszClassName, L"DeadEye Launcher", WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU, x, y, W, H, nullptr, nullptr, hi, nullptr);
    if (shot) {
        aOpen.go(1, 1, 0.001);
        for (auto& op : coreOps) { testCore(op); if (selName) selectByName(selName); }
        if (!coreOps.empty()) gToastStart = now() - 10;
        if (selName) selectByName(selName);
        if (shotSel < 0 && (selName || !coreOps.empty())) shotSel = gSel;
        if (shotSel >= 0) { gSel = shotSel; aSel.go((float)gRowRects[gSel].top, (float)gRowRects[gSel].top, 0.001); ensureVisible(gSel); aScroll.go(gScrollTarget, gScrollTarget, 0.001); }
        if (autoOp) {   // executa uma opcao de verdade e espera terminar
            for (int i = 0; i < NITEMS; ++i) for (int k = 0; k < 3 && ITEMS[i].acts[k].label; ++k)
                if (widen(ITEMS[i].acts[k].op) == autoOp) { gSel = i; aSel.go((float)gRowRects[i].top, (float)gRowRects[i].top, 0.001); ensureVisible(i); aScroll.go(gScrollTarget, gScrollTarget, 0.001); startOp(i, k); }
            MSG m; double t0 = now();
            while ((gRunning || now() - gToastStart < 0.6) && now() - t0 < 120) { while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(20); }
            gToastStart = now() - 1.0;
        }
        if (shotToast) { gToastTitle = T(L"PRONTO"); gToastSub = L"No Wanted in Blackwater"; gToastStart = now() - 1.0; }
        if (shotModal) openModal(M_CLOTH, T(L"TROCAR O MOD DE ROUPA"), T(L"Antes de trocar o mod de roupa: no jogo, vista uma roupa ORIGINAL do jogo e salve. Se ainda não usou nenhuma roupa de mod, pode seguir."), {{T(L"CONTINUAR"), L"ENTER", B_CONTINUE}, {T(L"CANCELAR"), L"ESC", B_CANCEL}});
        if (senhaArg) { for (int i = 0; i < NITEMS; ++i) if (ITEMS[i].kind == K_PRIVATE) { gSel = i; aSel.go((float)gRowRects[i].top, (float)gRowRects[i].top, 0.001); ensureVisible(i); aScroll.go(gScrollTarget, gScrollTarget, 0.001); } gPwdInput = senhaArg; writePrivateSession(); gToastStart = now() - 1.0; }
        if (shotModalPwd) { int k = -1; for (int i = 0; i < NITEMS; ++i) if (ITEMS[i].kind == K_PRIVATE) k = i; if (k >= 0) { gSel = k; startOp(k, 0); } genPassword(); }
        if (gModal) aModal.go(1, 1, 0.001);
        if (meioTroca) { switchTab(TAB_SESSAO); Sleep(90); aDetail.go(1, 1, 0.001); }
        if (gTip == L"#") { gTip = blockText(); gTipAt = {gTabRect[TAB_SESSAO].left + P(60), gTabRect[TAB_SESSAO].top + P(20)}; }
        if (testCloud) contaResume();
        for (auto& st : contaSteps) contaTest(st, shot);
        if (shotPick) { openPicker(true); aOpen.go(1, 1, 0.001); }
        gHoverBtn = -1;
        gHeaderTitleTexts = 0; gNoFit.clear();
        render();
        if (checkHeader) {   // autoteste do cabecalho: um titulo so, nada escrito entre o titulo e a linha, lista logo abaixo
            int titles = gHeaderTitleTexts;
            TEXTMETRICW tm; HGDIOBJ of = SelectObject(gBack, fTitle); GetTextMetricsW(gBack, &tm); SelectObject(gBack, of);
            int titleBottom = P(20) + tm.tmAscent, rule = P(HEADER_RULE_Y);   // linha de base das maiusculas
            bool ok = titles == 1 && titleBottom <= rule + P(4) && rList.top > rule && rList.top - rule <= P(20) && rDetail.top == rList.top;
            FILE* f = _wfopen((std::wstring(shot) + L".header.txt").c_str(), L"w");
            if (f) { fwprintf(f, L"%ls titulos=%d titulo_fim=%d linha=%d lista=%d detalhe=%d escala=%.2f W=%d H=%d\n", ok ? L"PASS" : L"FAIL", titles, titleBottom, rule, (int)rList.top, (int)rDetail.top, S, W, H); for (auto& l : gNoFit) fprintf(f, "NAO CABE %s\n", N8(l).c_str()); fclose(f); }
        }
        render();
        saveShot(shot);
        if (autoOp || senhaArg || !coreOps.empty()) { FILE* f = _wfopen((std::wstring(shot) + L".txt").c_str(), L"w"); if (f) { fwprintf(f, L"rc=%d\n", gLastRc); for (auto& l : gLog) fwprintf(f, L"%ls\n", l.c_str()); fclose(f); } }
        return 0;
    }
    aOpen.go(0, 1, 0.35);
    bool askConta = !askLang && contaAsk();   // depois do idioma, a propria tela dele abre a da conta
    if (askLang) openPicker(true); else if (askConta) openConta(true);   // antes de mostrar a janela
    SetLayeredWindowAttributes(gWnd, 0, 0, LWA_ALPHA);
    ShowWindow(gWnd, SW_SHOW); UpdateWindow(gWnd); kick();
    startInbox(); contaResume();
    if (!askLang && !askConta) firstRun();
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    releaseInstance();
    return 0;
}
