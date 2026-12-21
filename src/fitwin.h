/* ------------------------------------------------------------------ */
/* Fenêtre aux proportions de l'image                                  */
/* ------------------------------------------------------------------ */
/* Tirer un coin de l'image (ou un bord de la fenêtre) redimensionne la fenêtre en gardant les proportions de
   l'image affichée : plus de bandes noires.  Si une chaîne d'un autre format suit, la fenêtre ajustée s'y adapte. */

static double g_ar = 16.0 / 9;            /* proportions de l'image affichée */
static int    g_fitV;                     /* largeur de l'image choisie à la souris (0 : pas encore connue) */

/* Proportions de la zone des images : deux 16:9 l'une à côté de l'autre, sinon celles de l'image. */
static double FitAr(void) { return SideOn() ? 32.0 / 9 : g_ar; }

/* Largeur la plus petite des deux images côte à côte (MPC refuse une image trop étroite). */
static int SideMinW(void) { int w = S(160); if (g_engine && g_mpc2MinW > w) w = g_mpc2MinW; return 2 * (w + 2 * SIDE_B); }

/* Proportions de l'image : format forcé, sinon celles de la piste vidéo (pixels non carrés compris). */
static double ImageRatio(void)
{
    int a = 0, b = 0;
    if (!g_engine && ASPECT_OPTS[C.aspect].val && sscanf(ASPECT_OPTS[C.aspect].val, "%d:%d", &a, &b) == 2 && a > 0 && b > 0) return (double)a / b;
    unsigned w = 0, h = 0;
    if (g_engine || EngVideoSize(&w, &h) != 0 || !w || !h) return 0;
    double sar = 0;
    libvlc_media_t *m = p_libvlc_media_player_get_media(g_mp);
    if (m) {
        libvlc_media_track_t **tr = NULL;
        unsigned n = p_libvlc_media_tracks_get(m, &tr);
        for (unsigned i = 0; i < n; i++) {
            if (tr[i]->i_type != 1 || !tr[i]->p_detail) continue;
            const unsigned *v = (const unsigned *)tr[i]->p_detail;   /* libvlc_video_track_t : hauteur, largeur, pixel (num, den) */
            if (v[2] && v[3]) sar = (double)v[2] / v[3];
            break;
        }
        if (tr) p_libvlc_media_tracks_release(tr, n);
        p_libvlc_media_release(m);
    }
    if (sar <= 0.2 || sar > 5) sar = h == 576 && (w == 720 || w == 704) ? 16.0 / 9 * h / w : 1;   /* TNT SD sans information : 16:9 */
    double r = sar * w / h;
    return r > 0.3 && r < 4 ? r : 0;
}

/* Tout ce qui n'est pas l'image : cadre de la fenêtre, liseré, barre fixe, bandeau (une barre qui se masque toute
   seule ne compte pas).  La liste est comptée à part. */
static SIZE FitExtra(void)
{
    RECT w, c; GetWindowRect(g_main, &w); GetClientRect(g_main, &c);
    int b = 2 * ThinB();
    SIZE s = { (w.right - w.left) - c.right + b, (w.bottom - w.top) - c.bottom + b
               + (AutoBar() ? 0 : S(46)) + (g_bannerOn && !g_uiHidden ? S(38) : 0) };
    return s;
}

/* Largeur image + liste pour une image large de v (la liste fait 240, au plus la moitié : voir LayoutMain). */
static int FitWithList(int v) { return ListOn() || g_nav ? v + (v < S(240) ? v : S(240)) : v; }

/* Largeur de l'image quand image + liste font W. */
static int FitVideoW(int W)
{
    if (!ListOn() && !g_nav) return W;
    return W - (S(240) < W / 2 ? S(240) : W / 2);
}

/* Taille de la fenêtre pour une image large de v, dans la limite de l'écran. */
static SIZE FitWindow(int v, SIZE ex)
{
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(g_main, MONITOR_DEFAULTTONEAREST), &mi);
    int maxH = mi.rcWork.bottom - mi.rcWork.top - ex.cy, minV = SideOn() ? SideMinW() : S(200);
    double ar = FitAr();
    int maxV = FitVideoW(mi.rcWork.right - mi.rcWork.left - ex.cx);
    if (v > maxV) v = maxV;
    if (v > maxH * ar) v = (int)(maxH * ar + 0.5);
    if (v < minV) v = minV;
    SIZE s = { FitWithList(v) + ex.cx, (int)(v / ar + 0.5) + ex.cy };
    return s;
}

/* Côte à côte avec MPC : fenêtre élargie si ses images ne peuvent pas être aussi étroites. */
static void SideGrow(void)
{
    if (!SideOn() || g_full || IsZoomed(g_main) || IsIconic(g_main) || g_area.right - g_area.left >= SideMinW()) return;
    RECT w; GetWindowRect(g_main, &w);
    SIZE s = FitWindow(SideMinW(), FitExtra());
    SetWindowPos(g_main, NULL, 0, 0, s.cx, max(s.cy, w.bottom - w.top), SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
}

/* WM_SIZING : le rectangle proposé prend les proportions de l'image ; le côté opposé ne bouge pas. */
static void FitSizing(WPARAM edge, RECT *r)
{
    SIZE ex = FitExtra();
    int vw = FitVideoW(r->right - r->left - ex.cx), vh = r->bottom - r->top - ex.cy;
    int byH = (int)(vh * FitAr() + 0.5), v = vw;
    if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM) v = byH;
    else if (edge != WMSZ_LEFT && edge != WMSZ_RIGHT && byH > vw) v = byH;      /* coin : le plus grand des deux */
    SIZE s = FitWindow(v, ex);
    if (edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT) r->left = r->right - s.cx; else r->right = r->left + s.cx;
    if (edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT) r->top = r->bottom - s.cy; else r->bottom = r->top + s.cy;
}

/* Fenêtre déjà ajustée (C.fitWin) : remise aux proportions de l'image, l'image gardant sa largeur.  Appelée quand
   l'image change de format, ou quand la liste, le cadre ou le bandeau apparaissent ou disparaissent. */
static void FitApply(void)
{
    if (!C.fitWin || g_full || IsZoomed(g_main) || IsIconic(g_main)) return;
    RECT w; GetWindowRect(g_main, &w);
    if (!g_fitV) g_fitV = g_area.right - g_area.left;
    SIZE s = FitWindow(g_fitV, FitExtra());
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(g_main, MONITOR_DEFAULTTONEAREST), &mi);
    int x = w.left, y = w.top;
    if (y + s.cy > mi.rcWork.bottom) y = mi.rcWork.bottom - s.cy;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    SetWindowPos(g_main, NULL, x, y, s.cx, s.cy, SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
}

/* Les proportions de l'image sont connues ou ont changé. */
static void FitImageChanged(void)
{
    double ar = ImageRatio();
    if (ar <= 0) return;
    g_ar = ar;
    FitApply();
}

/* Fin d'un redimensionnement à la souris : la fenêtre est-elle ajustée à l'image ?  (non après un ancrage de Windows) */
static void FitSized(void)
{
    RECT hc = { 0, 0, g_area.right - g_area.left, g_area.bottom - g_area.top };
    if (AutoBar() && g_fsBar) hc.bottom += S(46);
    C.fitWin = !IsZoomed(g_main) && abs((int)(hc.right / FitAr() + 0.5) - hc.bottom) <= 2;
    g_fitV = hc.right;
}

/* Coin de la zone des images sous le point (l : coordonnées dans la fenêtre h) : HTTOPLEFT…, 0 ailleurs. */
static int FitCorner(HWND h, LPARAM l)
{
    if (g_full || IsZoomed(g_main)) return 0;
    POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    if (h != g_main) MapWindowPoints(h, g_main, &p, 1);
    RECT c = { 0, 0, g_area.right - g_area.left, g_area.bottom - g_area.top };
    int x = p.x - g_area.left, y = p.y - g_area.top;
    double ar = FitAr();
    RECT i = c;                                                               /* image, centrée entre ses bandes noires */
    if (c.right > c.bottom * ar) InflateRect(&i, -(int)((c.right - c.bottom * ar) / 2), 0);
    else InflateRect(&i, 0, -(int)((c.bottom - c.right / ar) / 2));
    int g = S(18), e = S(7);
    const RECT *rs[2] = { &i, &c };
    for (int k = 0; k < 2; k++) {
        int L = abs(x - rs[k]->left) <= g, R = abs(x - rs[k]->right) <= g, T = abs(y - rs[k]->top) <= g, B = abs(y - rs[k]->bottom) <= g;
        if (T && L) return HTTOPLEFT;
        if (T && R) return HTTOPRIGHT;
        if (B && L) return HTBOTTOMLEFT;
        if (B && R) return HTBOTTOMRIGHT;
    }
    for (int k = 0; k < 2; k++) {                                             /* bords de l'image : un seul côté */
        const RECT *r = rs[k];
        int inX = x > r->left && x < r->right, inY = y > r->top && y < r->bottom;
        if (inY && x >= r->left - e && x <= r->left + e) return HTLEFT;
        if (inY && x >= r->right - e && x <= r->right + e) return HTRIGHT;
        if (inX && y >= r->top - e && y <= r->top + e) return HTTOP;
        if (inX && y >= r->bottom - e && y <= r->bottom + e) return HTBOTTOM;
    }
    return 0;
}

/* Curseur de redimensionnement sur les coins de l'image. */
static int FitCursor(void)
{
    POINT p; GetCursorPos(&p); ScreenToClient(g_main, &p);
    int c = FitCorner(g_main, MAKELPARAM(p.x, p.y));
    if (!c) return 0;
    SetCursor(LoadCursorW(NULL, c == HTTOPLEFT || c == HTBOTTOMRIGHT ? IDC_SIZENWSE : c == HTTOPRIGHT || c == HTBOTTOMLEFT ? IDC_SIZENESW :
                                c == HTLEFT || c == HTRIGHT ? IDC_SIZEWE : IDC_SIZENS));
    return 1;
}
