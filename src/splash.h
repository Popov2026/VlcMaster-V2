/* splash.h — animation de lancement (2 s) au-dessus de la fenêtre principale, puis fondu.
 *
 * Même déroulé sur les quatre systèmes (temps en secondes) :
 *   0    – 0,45 : le téléviseur apparaît en rebondissant (échelle 0,7 → 1) ;
 *   0,15 – 0,65 : les antennes oscillent (−12° → +6° → 0°) ;
 *   0,3  – 0,65 : l'écran s'allume comme un vieux téléviseur (point blanc → ligne → écran bleu) ;
 *   0,6  – 0,9  : le triangle « lecture » glisse en place ;
 *   0,8  – 1,05 : le point rouge d'enregistrement apparaît ;
 *   0,85 / 1,0  : le nom puis la version montent en fondu ;
 *   1,5  – 2    : tout disparaît en fondu et laisse voir l'appli.
 * Fenêtre « calque » sans activation (ne prend jamais le focus) ; un clic la ferme.  L'icône est dessinée
 * en GDI 4× plus grande puis réduite (bords lissés) ; coordonnées de l'icône : 0..108, comme ic_launcher.
 */

#include <math.h>

static HWND g_splash;
static ULONGLONG g_splT0;

#define SPL_BG    RGB(0x14, 0x18, 0x1C)
#define SPL_BLUE  RGB(0x1E, 0x88, 0xE5)
#define SPL_LIGHT RGB(0x64, 0xB5, 0xF6)
#define SPL_RED   RGB(0xE5, 0x39, 0x35)
#define SPL_WHITE RGB(0xFF, 0xFF, 0xFF)
#define SPL_GRAY  RGB(0x8A, 0x96, 0xA3)

static double SplClamp(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static double SplSeg(double t, double a, double d) { return SplClamp((t - a) / d); }
static double SplOut(double x) { x = 1 - x; return 1 - x * x * x; }
static double SplBack(double x) { const double c1 = 1.70158 * 1.3, c3 = c1 + 1; x -= 1; return 1 + c3 * x * x * x + c1 * x * x; }
static COLORREF SplMix(COLORREF a, COLORREF b, double k)      /* a → b */
{
    k = SplClamp(k);
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * k + .5),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * k + .5),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * k + .5));
}

/* Transformation d'un élément (coordonnées ×10) : échelle sx, sy et rotation autour de (cx, cy), puis décalage. */
static void SplXf(HDC dc, const XFORM *base, double sx, double sy, double deg, double cx, double cy, double dx, double dy)
{
    double a = deg * 3.14159265358979 / 180, c = cos(a), s = sin(a);
    XFORM e, r;
    e.eM11 = (FLOAT)(c * sx); e.eM12 = (FLOAT)(s * sx);
    e.eM21 = (FLOAT)(-s * sy); e.eM22 = (FLOAT)(c * sy);
    e.eDx = (FLOAT)(cx - (cx * e.eM11 + cy * e.eM21) + dx);
    e.eDy = (FLOAT)(cy - (cx * e.eM12 + cy * e.eM22) + dy);
    CombineTransform(&r, &e, base);
    SetWorldTransform(dc, &r);
}

static void SplFill(HDC dc, COLORREF c) { SelectObject(dc, GetStockObject(DC_BRUSH)); SetDCBrushColor(dc, c); }

/* L'icône à l'instant t, dans un carré de côté px (coin ox, oy). */
static void SplDrawIcon(HDC dc, double t, double px, int ox, int oy)
{
    double U = px / 108, p = SplSeg(t, 0, .45), k = .7 + .3 * SplBack(p), op = SplOut(p);
    XFORM base = { (FLOAT)(U * k / 10), 0, 0, (FLOAT)(U * k / 10),
                   (FLOAT)(ox + U * 54 * (1 - k)), (FLOAT)(oy + U * 54 * (1 - k)) };
    SetGraphicsMode(dc, GM_ADVANCED);
    SelectObject(dc, GetStockObject(NULL_PEN));

    COLORREF sq = SplMix(SPL_BG, SPL_BLUE, op), white = SplMix(SPL_BG, SPL_WHITE, op);
    SplXf(dc, &base, 1, 1, 0, 0, 0, 0, 0);
    SplFill(dc, sq);
    RoundRect(dc, 140, 140, 940, 940, 360, 360);

    /* antennes */
    double e = SplOut(SplSeg(t, .15, .5)), rot, ao;
    if (e < .6) { rot = -12 + 18 * e / .6; ao = e / .6; } else { rot = 6 - 6 * (e - .6) / .4; ao = 1; }
    if (ao > 0) {
        COLORREF ac = SplMix(sq, white, ao);
        LOGBRUSH lb = { BS_SOLID, ac, 0 };
        HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND, 30, &lb, 0, NULL);
        SplXf(dc, &base, 1, 1, rot, 540, 380, 0, 0);
        HGDIOBJ old = SelectObject(dc, pen);
        MoveToEx(dc, 460, 360, NULL); LineTo(dc, 380, 260);
        MoveToEx(dc, 620, 360, NULL); LineTo(dc, 700, 260);
        SelectObject(dc, old);
        DeleteObject(pen);
        SplFill(dc, ac);
        Ellipse(dc, 350, 230, 410, 290);
        Ellipse(dc, 670, 230, 730, 290);
    }

    /* cadre blanc */
    SplXf(dc, &base, 1, 1, 0, 0, 0, 0, 0);
    SplFill(dc, white);
    RoundRect(dc, 260, 380, 820, 740, 80, 80);

    /* écran qui s'allume : point blanc → ligne → écran bleu */
    e = SplOut(SplSeg(t, .3, .35));
    double sx, sy; COLORREF sc;
    if (e < .5) { sx = .05 + .95 * e / .5; sy = .02 + .02 * e / .5; sc = SPL_WHITE; }
    else { sx = 1; sy = .04 + .96 * (e - .5) / .5; sc = SplMix(SPL_WHITE, SPL_BLUE, (e - .5) / .5); }
    COLORREF scr = SplMix(SPL_BG, sc, op);
    SplXf(dc, &base, sx, sy, 0, 540, 550, 0, 0);
    SplFill(dc, scr);
    Rectangle(dc, 330, 420, 750, 680);

    /* triangle « lecture » */
    e = SplOut(SplSeg(t, .6, .3));
    if (e > 0) {
        POINT tri[3] = { { 480, 470 }, { 620, 550 }, { 480, 630 } };
        SplXf(dc, &base, 1, 1, 0, 0, 0, -80 * (1 - e), 0);
        SplFill(dc, SplMix(scr, SplMix(SPL_BG, SPL_LIGHT, op), e));
        Polygon(dc, tri, 3);
    }

    /* point rouge */
    e = SplOut(SplSeg(t, .8, .25));
    if (e > 0) {
        double s = e < .7 ? 1.5 * e / .7 : 1.5 - .5 * (e - .7) / .3, o = e < .7 ? e / .7 : 1;
        int r = (int)(26 * s + .5);
        SplXf(dc, &base, 1, 1, 0, 0, 0, 0, 0);
        SplFill(dc, SplMix(scr, SplMix(SPL_BG, SPL_RED, op), o));
        Ellipse(dc, 720 - r, 460 - r, 720 + r, 460 + r);
    }
    ModifyWorldTransform(dc, NULL, MWT_IDENTITY);
}

static void SplText(HDC dc, const wchar_t *s, int h, int weight, COLORREF c, double p, RECT rc, int dpi)
{
    double e = SplOut(p);
    if (e <= 0) return;
    HFONT f = CreateFontW(-h, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HGDIOBJ old = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, SplMix(SPL_BG, c, e));
    OffsetRect(&rc, 0, (int)(MulDiv(8, dpi, 96) * (1 - e)));
    DrawTextW(dc, s, -1, &rc, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
    DeleteObject(f);
}

static void SplPaint(HWND w, HDC out)
{
    RECT rc; GetClientRect(w, &rc);
    int W = rc.right, H = rc.bottom;
    if (W <= 0 || H <= 0) return;
    double t = (GetTickCount64() - g_splT0) / 1000.0;
    int dpi = (int)GetDpiForWindow(w);
    int B = MulDiv(150, dpi, 96), th = MulDiv(24, dpi, 96), vh = MulDiv(13, dpi, 96);
    int total = B + MulDiv(10, dpi, 96) + th * 4 / 3 + MulDiv(2, dpi, 96) + vh * 4 / 3;
    int ix = (W - B) / 2, iy = (H - total) / 2;

    HDC m = CreateCompatibleDC(out);
    HBITMAP bm = CreateCompatibleBitmap(out, W, H);
    HGDIOBJ ob = SelectObject(m, bm);
    SetDCBrushColor(m, SPL_BG);
    FillRect(m, &rc, (HBRUSH)GetStockObject(DC_BRUSH));

    /* icône 4× puis réduction lissée */
    int S = B * 4;
    HDC ss = CreateCompatibleDC(out);
    HBITMAP sb = CreateCompatibleBitmap(out, S, S);
    HGDIOBJ os = SelectObject(ss, sb);
    RECT sr = { 0, 0, S, S };
    SetDCBrushColor(ss, SPL_BG);
    FillRect(ss, &sr, (HBRUSH)GetStockObject(DC_BRUSH));
    SplDrawIcon(ss, t, S, 0, 0);
    SetStretchBltMode(m, HALFTONE);
    SetBrushOrgEx(m, 0, 0, NULL);
    StretchBlt(m, ix, iy, B, B, ss, 0, 0, S, S, SRCCOPY);
    SelectObject(ss, os); DeleteObject(sb); DeleteDC(ss);

    RECT tr = { 0, iy + B + MulDiv(10, dpi, 96), W, H };
    SplText(m, APP_NAME, th, FW_SEMIBOLD, SPL_WHITE, SplSeg(t, .85, .35), tr, dpi);
    tr.top += th * 4 / 3 + MulDiv(2, dpi, 96);
    SplText(m, L"v" APP_VER, vh, FW_NORMAL, SPL_GRAY, SplSeg(t, 1.0, .35), tr, dpi);

    BitBlt(out, 0, 0, W, H, m, 0, 0, SRCCOPY);
    SelectObject(m, ob); DeleteObject(bm); DeleteDC(m);
}

/* Recouvre exactement la zone client de la fenêtre principale (suit un déplacement pendant l'animation). */
static void SplPlace(void)
{
    RECT rc; GetClientRect(g_main, &rc);
    MapWindowPoints(g_main, NULL, (POINT *)&rc, 2);
    SetWindowPos(g_splash, HWND_TOP, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                 SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

static LRESULT CALLBACK SplashProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        DestroyWindow(w);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps);
        SplPaint(w, dc);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_TIMER: {
        double t = (GetTickCount64() - g_splT0) / 1000.0;
        if (t >= 2.0 || !IsWindowVisible(g_main) || IsIconic(g_main)) { DestroyWindow(w); return 0; }
        SetLayeredWindowAttributes(w, 0, (BYTE)(t < 1.5 ? 255 : 255 * (1 - (t - 1.5) / .5)), LWA_ALPHA);
        SplPlace();
        InvalidateRect(w, NULL, FALSE);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(w, 1);
        g_splash = NULL;
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

static void SplashStart(HINSTANCE hi, HWND owner)
{
    if (!IsWindowVisible(owner) || IsIconic(owner)) return;     /* lancée réduite : pas d'animation */
    WNDCLASSEXW wc; memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc; wc.hInstance = hi; wc.lpfnWndProc = SplashProc;
    wc.lpszClassName = L"VlcMasterSplash"; wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassExW(&wc);
    g_splash = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"VlcMasterSplash", NULL,
                               WS_POPUP, 0, 0, 10, 10, owner, NULL, hi, NULL);
    if (!g_splash) return;
    g_splT0 = GetTickCount64();
    SetLayeredWindowAttributes(g_splash, 0, 255, LWA_ALPHA);
    SplPlace();
    ShowWindow(g_splash, SW_SHOWNOACTIVATE);
    UpdateWindow(g_splash);
    SetTimer(g_splash, 1, 15, NULL);
}
