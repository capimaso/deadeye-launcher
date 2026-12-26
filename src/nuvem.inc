// ============================================================ conta: internet, sessao guardada e foto (parte do Windows)
// Sem conta o app nao abre nenhuma conexao. A chave abaixo e publica: quem protege os dados sao as regras do banco (docs/supabase.sql).
#include <winhttp.h>
#include <wincrypt.h>
#include <wincodec.h>
#include "../core/conta.hpp"
#define CLOUD_KEY "sb_publishable_G_kUYhaAkwnDZV44dpyBbw_3CwA6e9V"
static std::wstring gCloudHost = L"tvnnfqrrpdpudnjdtned.supabase.co"; static INTERNET_PORT gCloudPort = INTERNET_DEFAULT_HTTPS_PORT; static bool gCloudTls = true, gCloudOff = false;

static bool cloudTestServer(const std::wstring& url) {   // --nuvem: so aceita um servidor deste computador ("real" = o de verdade, para conferir a conexao a mao)
    if (url == L"real") return true;
    const std::wstring pre = L"http://127.0.0.1:"; if (url.compare(0, pre.size(), pre)) return false;
    int port = _wtoi(url.c_str() + pre.size()); if (port <= 0 || port > 65535) return false;
    gCloudHost = L"127.0.0.1"; gCloudPort = (INTERNET_PORT)port; gCloudTls = false; return true;
}
static mm::HttpRes cloudHttp(const mm::HttpReq& q) {
    mm::HttpRes r; if (gCloudOff) return r;
    static HINTERNET ses = nullptr;
    if (!ses) {
        ses = WinHttpOpen(L"DeadEyeLauncher/" TEXT(APP_VERSION), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!ses) ses = WinHttpOpen(L"DeadEyeLauncher/" TEXT(APP_VERSION), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);   // Windows 7 e 8
        if (!ses) return r;
        WinHttpSetTimeouts(ses, 8000, 8000, 15000, 15000);
    }
    HINTERNET con = WinHttpConnect(ses, gCloudHost.c_str(), gCloudPort, 0); if (!con) return r;
    HINTERNET req = WinHttpOpenRequest(con, W8(q.method).c_str(), W8(q.path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, gCloudTls ? WINHTTP_FLAG_SECURE : 0);
    if (req) {
        DWORD no = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES; WinHttpSetOption(req, WINHTTP_OPTION_DISABLE_FEATURE, &no, sizeof no);   // o token nunca segue para outro endereco
        std::wstring h; for (auto& kv : q.headers) h += W8(kv.first + ": " + kv.second + "\r\n");
        if (WinHttpSendRequest(req, h.c_str(), (DWORD)-1, q.body.empty() ? WINHTTP_NO_REQUEST_DATA : (void*)q.body.data(), (DWORD)q.body.size(), (DWORD)q.body.size(), 0) && WinHttpReceiveResponse(req, nullptr)) {
            DWORD st = 0, n = sizeof st; WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &n, WINHTTP_NO_HEADER_INDEX);
            char buf[16384]; DWORD got = 0; bool ok = true;
            while ((ok = WinHttpReadData(req, buf, sizeof buf, &got) != 0) && got && r.body.size() < 2 * 1024 * 1024) r.body.append(buf, got);
            r.status = ok ? (int)st : 0;   // resposta pela metade conta como sem conexao
        }
        WinHttpCloseHandle(req);
    }
    WinHttpCloseHandle(con); return r;
}

// ------------------------------------------------------------ sessao guardada: cifrada pelo Windows, so este usuario deste PC abre
static fs::path accountFile() { return gL.app / "conta.dat"; }
static fs::path photoFile() { return gL.app / "foto.jpg"; }
static std::string dpapi(const std::string& in, bool protect) {
    static const char SALT[] = "DeadEyeLauncher conta"; DATA_BLOB a{(DWORD)in.size(), (BYTE*)in.data()}, s{sizeof SALT, (BYTE*)SALT}, o{};
    if (!(protect ? CryptProtectData(&a, L"DeadEye Launcher", &s, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o) : CryptUnprotectData(&a, nullptr, &s, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &o))) return "";
    std::string r((char*)o.pbData, o.cbData); SecureZeroMemory(o.pbData, o.cbData); LocalFree(o.pbData); return r;
}
static std::string readBin(const fs::path& p) { std::ifstream f(p, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); }
static bool writeBin(const fs::path& p, const std::string& s) {   // grava ao lado e troca: uma queda no meio nao estraga o arquivo
    fs::path t = p; t += L".novo"; { std::ofstream f(t, std::ios::binary | std::ios::trunc); f << s; if (!f.flush()) return false; }
    return MoveFileExW(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}
static void saveAccount(const mm::Account& a) {
    std::error_code ec; if (a.refresh.empty()) { fs::remove(accountFile(), ec); fs::remove(photoFile(), ec); return; }
    std::string c = dpapi(mm::packAccount(a), true); if (!c.empty()) writeBin(accountFile(), c);
}

// ------------------------------------------------------------ foto (WIC do Windows)
template <class I> struct Com { I* p = nullptr; ~Com() { if (p) p->Release(); } I** operator&() { return &p; } I* operator->() { return p; } operator I*() { return p; } };
static const int PHOTO_PX = 256;
static bool wicFactory(Com<IWICImagingFactory>& f) { return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))); }
// recorta o quadrado do meio, reduz para px e devolve BGRA; a transparencia vira preto
static bool wicSquare(IWICImagingFactory* f, IWICBitmapDecoder* d, int px, std::vector<BYTE>& out, UINT most = 20000) {
    Com<IWICBitmapFrameDecode> fr; if (FAILED(d->GetFrame(0, &fr))) return false;
    WICBitmapTransformOptions turn = WICBitmapTransformRotate0;   // foto de celular deitada: a posicao certa vem no EXIF
    { Com<IWICMetadataQueryReader> q; PROPVARIANT v; PropVariantInit(&v);
      if (SUCCEEDED(fr->GetMetadataQueryReader(&q)) && (SUCCEEDED(q->GetMetadataByName(L"/app1/ifd/{ushort=274}", &v)) || SUCCEEDED(q->GetMetadataByName(L"/ifd/{ushort=274}", &v))) && v.vt == VT_UI2) {
          static const int T[9] = {0, 0, WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate180, WICBitmapTransformFlipVertical, WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate90, WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate270};
          if (v.uiVal <= 8) turn = (WICBitmapTransformOptions)T[v.uiVal]; }
      PropVariantClear(&v); }
    UINT w = 0, h = 0; fr->GetSize(&w, &h); if (!w || !h || w > most || h > most) return false; UINT q = std::min(w, h);
    Com<IWICBitmapClipper> c; Com<IWICBitmapScaler> s; Com<IWICFormatConverter> k; Com<IWICBitmapFlipRotator> t; Com<IWICBitmap> mem;
    WICRect rc = {(INT)(w - q) / 2, (INT)(h - q) / 2, (INT)q, (INT)q};
    if (FAILED(f->CreateBitmapClipper(&c)) || FAILED(c->Initialize(fr, &rc)) || FAILED(f->CreateFormatConverter(&k)) || FAILED(k->Initialize(c, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(f->CreateBitmapScaler(&s)) || FAILED(s->Initialize(k, px, px, WICBitmapInterpolationModeFant)) || FAILED(f->CreateBitmapFromSource(s, WICBitmapCacheOnLoad, &mem)) ||
        FAILED(f->CreateBitmapFlipRotator(&t)) || FAILED(t->Initialize(mem, turn))) return false;
    out.resize((size_t)px * px * 4); return SUCCEEDED(t->CopyPixels(nullptr, px * 4, (UINT)out.size(), out.data()));
}
// arquivo escolhido -> JPEG de 256x256. Regravar tambem tira os dados escondidos da foto (local, aparelho)
static bool photoToJpeg(const std::wstring& path, std::string& jpeg) {
    Com<IWICImagingFactory> f; Com<IWICBitmapDecoder> d; std::vector<BYTE> px;
    if (!wicFactory(f) || FAILED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) || !wicSquare(f, d, PHOTO_PX, px)) return false;
    std::vector<BYTE> bgr((size_t)PHOTO_PX * PHOTO_PX * 3); for (size_t i = 0; i < (size_t)PHOTO_PX * PHOTO_PX; ++i) for (int c = 0; c < 3; ++c) bgr[i * 3 + c] = px[i * 4 + c];
    Com<IStream> st; Com<IWICBitmapEncoder> e; Com<IWICBitmapFrameEncode> fr; Com<IPropertyBag2> bag; WICPixelFormatGUID fmt = GUID_WICPixelFormat24bppBGR;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &st)) || FAILED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &e)) || FAILED(e->Initialize(st, WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&fr, &bag)) || FAILED(fr->Initialize(bag)) ||
        FAILED(fr->SetSize(PHOTO_PX, PHOTO_PX)) || FAILED(fr->SetPixelFormat(&fmt)) || fmt != GUID_WICPixelFormat24bppBGR || FAILED(fr->WritePixels(PHOTO_PX, PHOTO_PX * 3, (UINT)bgr.size(), bgr.data())) || FAILED(fr->Commit()) || FAILED(e->Commit())) return false;
    STATSTG ss{}; LARGE_INTEGER z{}; ULONG n = 0; if (FAILED(st->Stat(&ss, STATFLAG_NONAME)) || FAILED(st->Seek(z, STREAM_SEEK_SET, nullptr))) return false;
    jpeg.resize((size_t)ss.cbSize.QuadPart); return SUCCEEDED(st->Read(&jpeg[0], (ULONG)jpeg.size(), &n)) && n == jpeg.size();
}
static const UINT FACE_MOST = 1024;   // o app envia 256 x 256: maior que isto e estrago ou alguem querendo travar a janela dos amigos
static HBITMAP jpegBitmap(const std::string& jpeg, int px) {   // foto que veio da internet. nullptr se nao for um JPEG ou PNG de tamanho normal
    if (jpeg.compare(0, 3, "\xFF\xD8\xFF") && jpeg.compare(0, 8, "\x89PNG\r\n\x1A\n")) return nullptr;
    Com<IWICImagingFactory> f; Com<IWICStream> st; Com<IWICBitmapDecoder> d; std::vector<BYTE> b;
    if (!wicFactory(f) || FAILED(f->CreateStream(&st)) || FAILED(st->InitializeFromMemory((BYTE*)jpeg.data(), (DWORD)jpeg.size())) || FAILED(f->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, &d)) || !wicSquare(f, d, px, b, FACE_MOST)) return nullptr;
    void* bits; HBITMAP h = makeDib(px, px, &bits); for (size_t i = 3; i < b.size(); i += 4) b[i] = 255; memcpy(bits, b.data(), b.size()); return h;
}
static bool choosePhoto(std::wstring& path) {
    IFileOpenDialog* d = nullptr; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return false;
    COMDLG_FILTERSPEC t[] = {{T(L"Imagens"), L"*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.webp;*.heic"}}; d->SetFileTypes(1, t); d->SetTitle(T(L"Escolha a sua foto"));
    DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_DONTADDTORECENT); bool ok = false;
    if (SUCCEEDED(d->Show(gWnd))) { IShellItem* it = nullptr; if (SUCCEEDED(d->GetResult(&it))) { PWSTR p = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { path = p; CoTaskMemFree(p); ok = true; } it->Release(); } }
    d->Release(); return ok;
}
