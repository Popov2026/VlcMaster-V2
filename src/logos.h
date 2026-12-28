/*
 * logos.h — logos des chaînes du guide TV (inclus dans vlcmaster.c)
 *
 * Adresse donnée par le guide (ImageURL de SiliconDust, <icon> d'un guide XMLTV).  Un logo n'est demandé que
 * lorsque sa ligne est affichée ; il est lu par WIC, débarrassé de ses marges transparentes, réduit à la taille
 * de la grille et gardé 30 jours dans %TEMP%\HomeRunPlayer-logos\.
 */
#define COBJMACROS
#include <wincodec.h>

#define LOGO_MAX 600                         /* logos en mémoire ; au-delà, le moins récemment affiché cède sa place */
enum { LG_FREE, LG_WAIT, LG_LOAD, LG_READY, LG_FAIL };
typedef struct { char url[256]; int st, w, h, bw, bh; HBITMAP bm; ULONGLONG used; } Logo;
static Logo             g_lg[LOGO_MAX];
static CRITICAL_SECTION g_lgCs;
static int              g_lgInit, g_lgThreads;
static const GUID LG_FACTORY = { 0xcacaf262, 0x9370, 0x4615, { 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a } };
static const GUID LG_IFACTORY = { 0xec5ec8a9, 0xc395, 0x4314, { 0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70 } };
static const GUID LG_PBGRA = { 0x6fddc324, 0x4e03, 0x4bfe, { 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10 } };

/* Image en mémoire → bitmap 32 bits (alpha prémultiplié) qui tient dans bw × bh ; NULL si illisible. */
static HBITMAP LogoDecode(IWICImagingFactory *f, char *data, size_t len, int bw, int bh, int *ow, int *oh)
{
    IWICStream *s = NULL; IWICBitmapDecoder *d = NULL; IWICBitmapFrameDecode *fr = NULL;
    IWICFormatConverter *c = NULL; IWICBitmapClipper *cl = NULL; IWICBitmapScaler *sc = NULL;
    HBITMAP bm = NULL; BYTE *px = NULL; UINT w = 0, h = 0;
    if (FAILED(IWICImagingFactory_CreateStream(f, &s)) || FAILED(IWICStream_InitializeFromMemory(s, (BYTE *)data, (DWORD)len))) goto end;
    if (FAILED(IWICImagingFactory_CreateDecoderFromStream(f, (IStream *)s, NULL, WICDecodeMetadataCacheOnDemand, &d))) goto end;
    if (FAILED(IWICBitmapDecoder_GetFrame(d, 0, &fr)) || FAILED(IWICImagingFactory_CreateFormatConverter(f, &c))) goto end;
    if (FAILED(IWICFormatConverter_Initialize(c, (IWICBitmapSource *)fr, &LG_PBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) goto end;
    if (FAILED(IWICFormatConverter_GetSize(c, &w, &h)) || !w || !h || w > 4096 || h > 4096) goto end;
    if (!(px = (BYTE *)malloc((size_t)w * h * 4)) || FAILED(IWICFormatConverter_CopyPixels(c, NULL, w * 4, w * h * 4, px))) goto end;
    int x0 = (int)w, x1 = -1, y0 = (int)h, y1 = -1;      /* partie visible */
    for (int y = 0; y < (int)h; y++) for (int x = 0; x < (int)w; x++) if (px[((size_t)y * w + (size_t)x) * 4 + 3] > 16) {
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    if (x1 < 0) goto end;
    WICRect r = { x0, y0, x1 - x0 + 1, y1 - y0 + 1 };
    double k = (double)bw / r.Width; if ((double)bh / r.Height < k) k = (double)bh / r.Height;
    if (k > 1.5) k = 1.5;                                /* petit logo : pas agrandi à l'excès */
    int tw = (int)(r.Width * k + .5), th = (int)(r.Height * k + .5); if (tw < 1) tw = 1; if (th < 1) th = 1;
    if (FAILED(IWICImagingFactory_CreateBitmapClipper(f, &cl)) || FAILED(IWICBitmapClipper_Initialize(cl, (IWICBitmapSource *)c, &r))) goto end;
    if (FAILED(IWICImagingFactory_CreateBitmapScaler(f, &sc))
        || FAILED(IWICBitmapScaler_Initialize(sc, (IWICBitmapSource *)cl, (UINT)tw, (UINT)th, WICBitmapInterpolationModeFant))) goto end;
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = tw; bi.bmiHeader.biHeight = -th;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    bm = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (bm && FAILED(IWICBitmapScaler_CopyPixels(sc, NULL, (UINT)tw * 4, (UINT)(tw * th * 4), (BYTE *)bits))) { DeleteObject(bm); bm = NULL; }
    *ow = tw; *oh = th;
end:
    free(px);
    if (sc) IWICBitmapScaler_Release(sc);
    if (cl) IWICBitmapClipper_Release(cl);
    if (c)  IWICFormatConverter_Release(c);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (d)  IWICBitmapDecoder_Release(d);
    if (s)  IWICStream_Release(s);
    return bm;
}

/* Logo du cache disque, sinon téléchargé (et rangé). */
static HBITMAP LogoLoad(IWICImagingFactory *f, const char *url, int bw, int bh, int *w, int *h)
{
    unsigned long long k = 14695981039346656037ull;
    for (const char *p = url; *p; p++) k = (k ^ (unsigned char)*p) * 1099511628211ull;
    wchar_t tmp[MAX_PATH], file[MAX_PATH + 64], e[256], wu[256];
    GetTempPathW(MAX_PATH, tmp);
    swprintf(file, MAX_PATH + 64, L"%lsHomeRunPlayer-logos", tmp); CreateDirectoryW(file, NULL);
    swprintf(file, MAX_PATH + 64, L"%lsHomeRunPlayer-logos\\%016llx", tmp, k);
    WIN32_FILE_ATTRIBUTE_DATA a; int have = GetFileAttributesExW(file, GetFileExInfoStandard, &a), fresh = 0;
    if (have) {
        ULARGE_INTEGER t; t.LowPart = a.ftLastWriteTime.dwLowDateTime; t.HighPart = a.ftLastWriteTime.dwHighDateTime;
        fresh = NowEpoch() - ((long long)(t.QuadPart / 10000000ULL) - 11644473600LL) < 30 * 86400;
    }
    HBITMAP bm = NULL; size_t n = 0; char *b;
    if (fresh && (b = ReadLocalEx(file, &n, e, 1u << 20))) { bm = LogoDecode(f, b, n, bw, bh, w, h); free(b); if (bm) return bm; }
    Utf8ToW(url, wu, 256);
    if ((b = ReadHttpEx(wu, &n, e, 1u << 20))) {
        if ((bm = LogoDecode(f, b, n, bw, bh, w, h))) {
            HANDLE o = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            if (o != INVALID_HANDLE_VALUE) { DWORD wr; WriteFile(o, b, (DWORD)n, &wr, NULL); CloseHandle(o); }
        }
        free(b);
    }
    if (!bm && have && !fresh && (b = ReadLocalEx(file, &n, e, 1u << 20))) { bm = LogoDecode(f, b, n, bw, bh, w, h); free(b); }  /* hors ligne */
    return bm;
}

static DWORD WINAPI LogoThread(LPVOID unused)
{
    (void)unused;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *f = NULL;
    if (FAILED(CoCreateInstance(&LG_FACTORY, NULL, CLSCTX_INPROC_SERVER, &LG_IFACTORY, (void **)&f))) f = NULL;
    for (;;) {
        int k = -1; char url[256]; int bw = 0, bh = 0;
        EnterCriticalSection(&g_lgCs);
        for (int i = 0; i < LOGO_MAX; i++) if (g_lg[i].st == LG_WAIT && (k < 0 || g_lg[i].used > g_lg[k].used)) k = i;
        if (k >= 0) { g_lg[k].st = LG_LOAD; strcpy(url, g_lg[k].url); bw = g_lg[k].bw; bh = g_lg[k].bh; }
        else g_lgThreads--;
        LeaveCriticalSection(&g_lgCs);
        if (k < 0) break;
        int w = 0, h = 0;
        HBITMAP bm = f ? LogoLoad(f, url, bw, bh, &w, &h) : NULL;
        EnterCriticalSection(&g_lgCs);
        g_lg[k].bm = bm; g_lg[k].w = w; g_lg[k].h = h; g_lg[k].st = bm ? LG_READY : LG_FAIL;
        LeaveCriticalSection(&g_lgCs);
        HWND g = g_grid;
        if (bm && g) InvalidateRect(g, NULL, FALSE);
    }
    if (f) IWICImagingFactory_Release(f);
    CoUninitialize();
    return 0;
}

/* Dessine le logo centré dans la case ; s'il n'est pas encore là, il est demandé (la grille se redessinera). */
static void LogoDraw(HDC dc, const char *url, int x, int y, int bw, int bh)
{
    if (_strnicmp(url, "http://", 7) && _strnicmp(url, "https://", 8)) return;
    if (!g_lgInit) { InitializeCriticalSection(&g_lgCs); g_lgInit = 1; }
    Logo *l = NULL, *old = NULL; int go = 0;
    EnterCriticalSection(&g_lgCs);
    for (int i = 0; i < LOGO_MAX && !l; i++) {
        if (g_lg[i].st != LG_FREE && g_lg[i].bw == bw && g_lg[i].bh == bh && !strcmp(g_lg[i].url, url)) l = &g_lg[i];
        else if (g_lg[i].st != LG_LOAD && (!old || g_lg[i].used < old->used)) old = &g_lg[i];
    }
    if (!l && old) {
        if (old->bm) DeleteObject(old->bm);
        memset(old, 0, sizeof *old);
        snprintf(old->url, sizeof old->url, "%s", url); old->bw = bw; old->bh = bh; old->st = LG_WAIT;
        l = old;
        if (g_lgThreads < 3) { g_lgThreads++; go = 1; }
    }
    if (l) {
        l->used = GetTickCount64();
        if (l->st == LG_READY) {
            HDC md = CreateCompatibleDC(dc); HGDIOBJ ob = SelectObject(md, l->bm);
            BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
            AlphaBlend(dc, x + (bw - l->w) / 2, y + (bh - l->h) / 2, l->w, l->h, md, 0, 0, l->w, l->h, bf);
            SelectObject(md, ob); DeleteDC(md);
        }
    }
    LeaveCriticalSection(&g_lgCs);
    if (go) { HANDLE t = CreateThread(NULL, 0, LogoThread, NULL, 0, NULL); if (t) CloseHandle(t); else { EnterCriticalSection(&g_lgCs); g_lgThreads--; LeaveCriticalSection(&g_lgCs); } }
}
