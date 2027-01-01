/*
 * pip.h — image dans l'image (PIP) : une seconde chaîne du tuner incrustée
 * dans un coin de l'image (second tuner ; moteur VLC : second lecteur libVLC ;
 * moteur MPC-HC / MPC-BE : seconde instance de MPC incrustée, voir mpc.h).
 *
 * Une seule des deux images a le son : un clic sur une image lui donne le son
 * (Tab bascule).  L'image qui a le son est aussi celle que pilotent le zapping,
 * la saisie du numéro et la liste des chaînes.  Double-clic sur l'encart (ou W) :
 * échange des deux chaînes.
 *
 * Tirer l'encart à la souris le déplace ; lâché, il se cale dans le coin le plus proche.  Au passage de la
 * souris, une barre « ◀ chaîne ▾ ▶ » s'y affiche : elle change la chaîne de l'encart sans toucher au son.
 *
 * Inclus par vlcmaster.c après record.h.  État : g_pipOn, g_pipCh, g_pipActive.
 */
static const wchar_t *PIP_POS_NAMES[4] = { L"En haut à gauche", L"En haut à droite", L"En bas à gauche", L"En bas à droite" };
static const int PIP_SIZES[5] = { 20, 25, 30, 35, 40 };

/* Sélectionne la chaîne ch dans la liste de la fenêtre principale. */
static void ListSelect(int ch)
{
    if (!g_list) return;
    int v = ch >= 0 ? VisPos(ch) : -1;
    SendMessageW(g_list, LB_SETCURSEL, (WPARAM)v, 0);
}

/* Enfonce / relâche le bouton PIP selon l'état. */
static void PipSyncButton(void)
{
    HWND b = g_main ? GetDlgItem(g_main, IDC_PIPBTN) : NULL;
    if (b) Button_SetCheck(b, g_pipOn ? BST_CHECKED : BST_UNCHECKED);
    b = g_main ? GetDlgItem(g_main, IDC_SIDEBTN) : NULL;
    if (b) Button_SetCheck(b, SideOn() ? BST_CHECKED : BST_UNCHECKED);
}

/* Demande au thread libVLC d'ouvrir (stop = 0) ou d'arrêter la chaîne PIP. */
static void PipRequest(int stop)
{
    if (g_vlcState != 1) return;
    if (g_engine) {                     /* MPC : seconde instance dans l'encart */
        wchar_t u[1024] = L"";
        if (!stop && g_pipCh >= 0 && g_pipCh < g_nch) Utf8ToW(g_ch[g_pipCh].url, u, 1024);
        Mpc2Request(stop || !u[0] ? NULL : u);
        return;
    }
    if (!g_mp2) return;
    /* son AC-4 : converti seulement si c'est le PIP qu'on écoute */
    char relay[64] = "";
    if (stop || !PipHasSound() || g_pipCh >= g_nch) Ac4StopR(&g_acR[1]);
    else Ac4PlayUrl(&g_acR[1], &g_ch[g_pipCh], relay, sizeof relay);
    EnterCriticalSection(&g_cs);
    g_req2.has = 1; g_req2.stop = stop; g_req2.caching = C.caching;
    if (!stop && g_pipCh >= 0 && g_pipCh < g_nch) snprintf(g_req2.url, sizeof g_req2.url, "%s", relay[0] ? relay : g_ch[g_pipCh].url);
    strncpy(g_req2.hw, HW_OPTS[C.hw].val, sizeof g_req2.hw - 1);
    LeaveCriticalSection(&g_cs);
    SetEvent(g_wake);
}

static int  FitCorner(HWND h, LPARAM l);     /* fitwin.h */
static int  FitCursor(void);
static void SideGrow(void);
static int  NearMainEdge(LPARAM l);

/* Déplacement de l'encart à la souris : g_pdArm = bouton enfoncé, g_pdOn = l'encart suit la souris. */
static int   g_pdArm, g_pdOn;
static POINT g_pdFrom, g_pdOrg;               /* souris et encart au début (écran) */
static void  PipBarPlace(void);

static void BarClip(HWND h, int on);
static void PipPlaceBox(void);
/* Encart et sa barre de chaînes (suivent fenêtre, plein écran, bordure fine). */
static void PipPlace(void)
{
    PipPlaceBox();
    PipBarPlace();
}

/* Encart dans le coin choisi de la zone vidéo, ou moitié droite en côte à côte. */
static void PipPlaceBox(void)
{
    if (!g_pip) return;
    if (!g_pipOn || g_quitting || !IsWindowVisible(g_main) || IsIconic(g_main) || !IsWindowVisible(g_host)) {
        ShowWindow(g_pip, SW_HIDE); return;
    }
    RECT r; GetWindowRect(g_host, &r);
    if (SideOn()) {
        RECT c = SideCell(1); int sb = SIDE_B;
        MapWindowPoints(g_main, NULL, (POINT *)&c, 2);
        int cw = c.right - c.left, ch = c.bottom - c.top;
        SetWindowPos(g_pip, HWND_TOP, c.left - sb, c.top - sb, cw + 2 * sb, ch + 2 * sb, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        SetWindowPos(g_pipVid, NULL, sb, sb, cw, ch, SWP_NOZORDER | SWP_NOACTIVATE);
        BarClip(g_pip, BarOver());
        if (g_engine) Mpc2Fit();
        if (g_hud && IsWindowVisible(g_hud)) SetWindowPos(g_hud, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        return;
    }
    SetWindowRgn(g_pip, NULL, TRUE);
    if (BarOver()) r.bottom -= S(46);                   /* au-dessus de la barre passagère */
    if (g_pdOn) return;                                 /* tenu par la souris : placé quand on le lâche */
    int W = r.right - r.left, H = r.bottom - r.top, m = S(14), b = S(3);
    int w = W * C.pipSize / 100;
    if (w < S(160)) w = S(160);
    if (g_engine && w < g_mpc2MinW) w = g_mpc2MinW;     /* MPC : pas plus étroit que sa largeur minimale */
    int h = w * 9 / 16, fw = w + 2 * b, fh = h + 2 * b;
    if (fw > W - 2 * m || fh > H - 2 * m) { ShowWindow(g_pip, SW_HIDE); return; }
    int x = (C.pipCorner & 1) ? r.right - m - fw : r.left + m;
    int y = (C.pipCorner & 2) ? r.bottom - m - fh : r.top + m;
    SetWindowPos(g_pip, HWND_TOP, x, y, fw, fh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetWindowPos(g_pipVid, NULL, b, b, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    if (g_engine) Mpc2Fit();
    if (g_hud && IsWindowVisible(g_hud))     /* le HUD reste au-dessus */
        SetWindowPos(g_hud, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* Redessine l'encart, la liste et la barre d'état après un changement du PIP. */
static void PipRefresh(void)
{
    if (g_pip) InvalidateRect(g_pip, NULL, TRUE);
    if (SideOn()) InvalidateRect(g_main, &g_area, TRUE);     /* liseré de l'image de gauche */
    if (g_pipVid) InvalidateRect(g_pipVid, NULL, TRUE);
    if (g_list) InvalidateRect(g_list, NULL, FALSE);
    UpdateStatus();
}

/* Encart <-> côte à côte : l'image principale change de taille, puis la fenêtre ajustée prend les bonnes proportions. */
static void SideLayout(void)
{
    LayoutMain(); FitApply(); SideGrow(); PipPlace();     /* MPC : fenêtre trop étroite pour ses deux images */
    if (g_hud && IsWindowVisible(g_hud)) HudPlace();
    TsBadgeUpdate();
}

/* Ouvre le PIP (si besoin) sur la chaîne ch. */
static void PipPlay(int ch)
{
    if (ch < 0 || ch >= g_nch || DrmRefuse(ch)) return;
    int opened = !g_pipOn;
    g_pipOn = 1; C.pip = 1;
    if (opened && C.pipSide) SideLayout();
    g_pipCh = ch; C.pipKey = g_ch[ch].key;
    g_pipPlaying = 0; g_pipRetries = 0;
    KillTimer(g_main, TMR_PIPRETRY); KillTimer(g_main, TMR_PIPAC4);
    swprintf(g_pipMsg, 200, TR(L"Ouverture de « %ls »…"), g_ch[ch].name);
    wcscpy(g_pipState, TR(L"Ouverture…"));
    PipPlace();
    PipRequest(0);
    if (PipHasSound()) { ListSelect(ch); ShowHud(); }
    PipSyncButton();
    PipRefresh();
}

/* Ferme le PIP et rend le son à l'image principale. */
static void PipOff(void)
{
    if (!g_pipOn) { PipSyncButton(); return; }
    int side = SideOn();
    g_pipOn = 0; C.pip = 0; g_pipActive = 0; g_pipPlaying = 0;
    KillTimer(g_main, TMR_PIPRETRY); KillTimer(g_main, TMR_PIPAC4);
    PipRequest(1);
    g_pdArm = g_pdOn = 0;
    if (g_pip) ShowWindow(g_pip, SW_HIDE);
    PipBarPlace();
    if (side) SideLayout();
    ApplyAudio();
    ListSelect(g_cur);
    PipSyncButton();
    PipRefresh();
    Flash(TR(L"PIP fermé"));
}

/* Chaîne proposée à l'ouverture du PIP : la dernière utilisée, sinon la suivante. */
static int PipDefaultCh(void)
{
    if (C.pipKey)
        for (int v = 0; v < g_nvis; v++) if (g_ch[g_vis[v]].key == C.pipKey && g_vis[v] != g_cur && !g_ch[g_vis[v]].drm) return g_vis[v];
    if (!g_nvis) return -1;
    int p = VisPos(g_cur);
    for (int k = 1; k <= g_nvis; k++) if (!g_ch[g_vis[(p + k) % g_nvis]].drm) return g_vis[(p + k) % g_nvis];
    return -1;
}

/* Bouton / touche X : ouvre ou ferme le PIP. */
static void PipToggle(void)
{
    if (g_pipOn) PipOff();
    else {
        int ch = PipDefaultCh();
        if (ch < 0) { Flash(TR(L"Choisissez d'abord une chaîne")); PipSyncButton(); return; }
        PipPlay(ch);
    }
}

/* Bouton / touche J : deux images de même taille côte à côte, ou retour à l'encart.  PIP fermé : l'ouvre ainsi. */
static void SideToggle(void)
{
    if (!g_pipOn) { C.pipSide = 1; PipToggle(); PipSyncButton(); return; }
    C.pipSide = !C.pipSide;
    SideLayout();
    PipSyncButton(); PipRefresh();
    Flash(C.pipSide ? TR(L"Deux images côte à côte") : TR(L"Image dans l'image (PIP)"));
}

/* Reprise au démarrage si le PIP était ouvert à la fermeture. */
static void PipResume(void)
{
    if (!C.pip || g_pipOn || g_vlcState != 1 || (g_engine == ENG_VLC && !g_mp2) || !g_nvis) return;
    int ch = PipDefaultCh();
    if (ch >= 0) PipPlay(ch);
}

/* Donne le son (et le zapping) à l'image principale (0) ou au PIP (1). */
static void PipSetActive(int a)
{
    if (!g_pipOn) a = 0;
    if (a == g_pipActive) return;
    g_pipActive = a;
    ApplyAudio();
    ListSelect(HudCh());
    int ch = HudCh();
    wchar_t t[200];
    swprintf(t, 200, a ? TR(L"Son : PIP — %ls") : TR(L"Son : image principale — %ls"), ch >= 0 && ch < g_nch ? g_ch[ch].name : L"");
    PipRefresh();
    Flash(t);
    if (a) PipAc4();
}

/* Échange des deux chaînes ; le son suit l'image qu'il accompagnait. */
static void PipSwap(void)
{
    if (!g_pipOn || g_pipCh < 0 || g_cur < 0) return;
    if (g_fileMode) { Flash(TR(L"Inversion impossible pendant la lecture d'un enregistrement")); return; }
    int a = g_cur, b = g_pipCh;
    g_pipActive = !g_pipActive;
    PlayChannel(b);
    PipPlay(a);
    ApplyAudio();
    ListSelect(HudCh());
    PipRefresh();
}

/* Joue une chaîne dans l'image qui a le son. */
static void PlayActive(int ch)
{
    if (PipHasSound()) PipPlay(ch);
    else PlayChannel(ch);
}

/* Chaîne précédente (-1) ou suivante (+1) dans l'encart, sans toucher au son ; celle de l'image principale est sautée. */
static void PipZap(int step)
{
    if (!g_pipOn || !g_nvis) return;
    int p = VisPos(g_pipCh);
    if (p < 0) p = step > 0 ? -1 : 0;
    for (int k = 0; k < g_nvis; k++) {
        p = (p + step + g_nvis) % g_nvis;
        if ((g_fileMode || g_vis[p] != g_cur) && !g_ch[g_vis[p]].drm) break;
    }
    if (g_vis[p] != g_pipCh) PipPlay(g_vis[p]);
}

/* Événement du lecteur du PIP : état, nouvelle tentative en cas d'erreur. */
static void OnPipEvent(int type, int val)
{
    if (!g_pipOn) return;
    switch (type) {
    case EV_Opening: g_pipPlaying = 0; wcscpy(g_pipState, TR(L"Ouverture…")); break;
    case EV_Buffering:
        if (!g_pipPlaying) swprintf(g_pipState, 96, TR(L"Mise en mémoire %d %%"), val);
        if (!g_pipPlaying) ApplyAudio();    /* coupe le son du PIP dès que sa sortie audio existe */
        break;
    case EV_Playing:
        g_pipPlaying = 1; g_pipRetries = 0;
        wcscpy(g_pipState, TR(L"En lecture"));
        ApplyAudio(); ApplyVideoOpts();
        if (PipHasSound()) SetTimer(g_main, TMR_TRACKS, 1500, NULL);
        if (!g_engine && !g_acR[1].on) SetTimer(g_main, TMR_PIPAC4, 4000, NULL);     /* son AC-4 (ATSC 3.0) ? */
        EnumChildWindows(g_pipVid, DisableProc, 0);
        break;
    case EV_Vout:
        EnumChildWindows(g_pipVid, DisableProc, 0);
        ApplyAudio(); ApplyVideoOpts();
        break;
    case EV_Paused: wcscpy(g_pipState, TR(L"En pause")); break;
    case EV_Stopped: g_pipPlaying = 0; wcscpy(g_pipState, TR(L"Arrêté")); break;
    case EV_EndReached:
    case EV_Error:
        g_pipPlaying = 0;
        if (g_pipRetries < 4) {
            g_pipRetries++;
            swprintf(g_pipMsg, 200, TR(L"%ls — nouvelle tentative…"), type == EV_Error ? TR(L"Erreur de lecture") : TR(L"Flux interrompu"));
            SetTimer(g_main, TMR_PIPRETRY, 2000u * (unsigned)g_pipRetries, NULL);
        } else wcscpy(g_pipMsg, TR(L"Impossible de lire cette chaîne en PIP\n(tuner libre ?)"));
        if (g_acR[1].on) Ac4FailText(&g_acR[1], g_pipMsg, 200);        /* la cause donnée par ffmpeg */
        wcscpy(g_pipState, type == EV_Error ? TR(L"Erreur de lecture") : TR(L"Fin du flux"));
        break;
    }
    if (g_pipVid) InvalidateRect(g_pipVid, NULL, TRUE);
    if (PipHasSound()) UpdateStatus();
}

/* ------------------------------------------------------------------ */
/* Menu de l'encart et commandes                                       */
/* ------------------------------------------------------------------ */
/* En tête des menus du clic droit (image principale et encart) : d'où vient le son.
   Deux choix à puce avec le nom de chaque chaîne ; Tab bascule aussi. */
static void PipSoundItems(HMENU m)
{
    if (!g_pipOn) return;
    wchar_t a[200], b[200];
    const wchar_t *mainName = g_fileMode ? g_fileTitle : (g_cur >= 0 && g_cur < g_nch ? g_ch[g_cur].name : L"");
    const wchar_t *pipName = g_pipCh >= 0 && g_pipCh < g_nch ? g_ch[g_pipCh].name : L"";
    swprintf(a, 200, TR(L"Son : image principale — %ls"), mainName);
    swprintf(b, 200, TR(L"Son : PIP — %ls"), pipName);
    wcscat(a, L"\tTab"); wcscat(b, L"\tTab");
    AppendMenuW(m, MF_STRING, IDM_PIPSNDMAIN, a);
    AppendMenuW(m, MF_STRING, IDM_PIPSNDPIP, b);
    CheckMenuRadioItem(m, IDM_PIPSNDMAIN, IDM_PIPSNDPIP, PipHasSound() ? IDM_PIPSNDPIP : IDM_PIPSNDMAIN, MF_BYCOMMAND);
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
}

/* Liste des chaînes affichées, cur cochée ; commandes à partir de id0 (IDM_PIPCH0 : encart, IDM_MAINCH0 : image principale). */
static HMENU ChMenu(int id0, int cur)
{
    HMENU m = CreatePopupMenu();
    for (int v = 0; v < g_nvis && v < PIPCH_MAX; v++) {
        const Channel *c = &g_ch[g_vis[v]];
        wchar_t t[200], e[400]; int n = 0;
        swprintf(t, 200, L"%ls  %ls", c->num, c->name);
        for (const wchar_t *q = t; *q; q++) { if (*q == L'&') e[n++] = L'&'; e[n++] = *q; }
        e[n] = 0;
        AppendMenuW(m, MF_STRING | (g_vis[v] == cur ? MF_CHECKED : 0), id0 + v, e);
    }
    return m;
}

/* Encart : chaîne, échange, position, taille, fermeture (clic droit sur l'encart, ou sur l'image › PIP). */
static void PipMenuFill(HMENU m)
{
    HMENU pos = CreatePopupMenu(), sz = CreatePopupMenu();
    AppendMenuW(m, MF_POPUP, (UINT_PTR)ChMenu(IDM_PIPCH0, g_pipCh), TR(L"Changer de chaîne"));
    AppendMenuW(m, MF_STRING | (g_fileMode ? MF_GRAYED : 0), IDM_PIPSWAP, TR(L"Inverser avec l'image principale\tW"));
    AppendMenuW(m, MF_STRING | (C.pipSide ? MF_CHECKED : 0), IDM_PIPSIDE, TR(L"Deux images côte à côte\tJ"));
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    for (int i = 0; i < 4; i++)
        AppendMenuW(pos, MF_STRING | (C.pipCorner == i ? MF_CHECKED : 0), IDM_PIPPOS0 + i, TR(PIP_POS_NAMES[i]));
    for (int i = 0; i < 5; i++) {
        wchar_t t[16]; swprintf(t, 16, L"%d %%", PIP_SIZES[i]);
        AppendMenuW(sz, MF_STRING | (C.pipSize == PIP_SIZES[i] ? MF_CHECKED : 0), IDM_PIPSIZE0 + i, t);
    }
    AppendMenuW(m, MF_POPUP | (C.pipSide ? MF_GRAYED : 0), (UINT_PTR)pos, TR(L"Position"));
    AppendMenuW(m, MF_POPUP | (C.pipSide ? MF_GRAYED : 0), (UINT_PTR)sz, TR(L"Taille"));
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_PIPOFF, TR(L"Fermer le PIP\tX"));
}

static void PipMenu(int x, int y)
{
    HMENU m = CreatePopupMenu();
    PipSoundItems(m);
    PipMenuFill(m);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, x, y, 0, g_main, NULL);
    DestroyMenu(m);
}

/* Commandes PIP (menus, bouton) ; renvoie 1 si traitée. */
static int PipCommand(int id)
{
    if (id >= IDM_PIPCH0 && id < IDM_PIPCH0 + PIPCH_MAX) { if (id - IDM_PIPCH0 < g_nvis) PipPlay(g_vis[id - IDM_PIPCH0]); return 1; }
    if (id == IDM_PIPCH) { PipPlay(g_menuCh); return 1; }
    if (id == IDM_PIPSWAP) { PipSwap(); return 1; }
    if (id == IDM_PIPSIDE) { SideToggle(); return 1; }
    if (id == IDM_PIPOFF) { PipOff(); return 1; }
    if (id == IDM_PIPTOGGLE) { PipToggle(); return 1; }
    if (id == IDM_PIPSOUND) { PipSetActive(!g_pipActive); return 1; }
    if (id == IDM_PIPSNDMAIN) { PipSetActive(0); return 1; }
    if (id == IDM_PIPSNDPIP) { PipSetActive(1); return 1; }
    if (id >= IDM_PIPPOS0 && id < IDM_PIPPOS0 + 4) { C.pipCorner = id - IDM_PIPPOS0; PipPlace(); SettingsSync(); return 1; }
    if (id >= IDM_PIPSIZE0 && id < IDM_PIPSIZE0 + 5) { C.pipSize = PIP_SIZES[id - IDM_PIPSIZE0]; PipPlace(); SettingsSync(); return 1; }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Barre de l'encart : ◀ chaîne ▾ ▶, au passage de la souris           */
/* ------------------------------------------------------------------ */
static HWND  g_pipBar;                        /* par-dessus la vidéo : fenêtre à part, comme le HUD */
static int   g_pipBarHot = -1;                /* zone sous la souris : 0 = ◀, 1 = nom, 2 = ▶ */
static int   g_pipBarOn;

/* Zone (0, 1, 2) de l'abscisse x. */
static int PipBarZone(int x)
{
    RECT c; GetClientRect(g_pipBar, &c);
    int a = S(38);
    return x < a ? 0 : x >= c.right - a ? 2 : 1;
}

/* En bas de l'image de l'encart ; cachée avec lui, ou pendant qu'on le déplace. */
static void PipBarPlace(void)
{
    if (!g_pipBar) return;
    if (!g_pipOn) g_pipBarOn = 0;
    if (!g_pipBarOn || g_pdOn || !IsWindowVisible(g_pip)) { ShowWindow(g_pipBar, SW_HIDE); return; }
    RECT r; GetWindowRect(g_pipVid, &r);
    int h = S(30);
    SetWindowPos(g_pipBar, HWND_TOP, r.left, r.bottom - h, r.right - r.left, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_pipBar, NULL, FALSE);
}

/* La souris a bougé sur l'encart ou sur la barre : la montrer, puis la cacher 2,5 s après le dernier mouvement. */
static void PipBarWake(HWND h, LPARAM l)
{
    static POINT last = { -1, -1 };
    POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ClientToScreen(h, &p);
    if (p.x == last.x && p.y == last.y) return;   /* Windows renvoie WM_MOUSEMOVE quand une fenêtre apparaît */
    last = p;
    SetTimer(g_main, TMR_PIPBAR, 2500, NULL);
    if (!g_pipBarOn) { g_pipBarOn = 1; g_pipBarHot = -1; PipBarPlace(); }
}

static void PipBarHide(void)
{
    KillTimer(g_main, TMR_PIPBAR);
    g_pipBarOn = 0;
    PipBarPlace();
}

static void PipBarPaint(HDC dc, RECT rc)
{
    HBRUSH b = CreateSolidBrush(RGB(16, 17, 22)); FillRect(dc, &rc, b); DeleteObject(b);
    int a = S(38);
    RECT z[3] = { { 0, 0, a, rc.bottom }, { a, 0, rc.right - a, rc.bottom }, { rc.right - a, 0, rc.right, rc.bottom } };
    if (g_pipBarHot >= 0) { b = CreateSolidBrush(RGB(62, 66, 82)); FillRect(dc, &z[g_pipBarHot], b); DeleteObject(b); }
    wchar_t t[200] = L"";
    if (g_pipCh >= 0 && g_pipCh < g_nch) swprintf(t, 200, L"%ls  %ls", g_ch[g_pipCh].num, g_ch[g_pipCh].name);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(245, 245, 250));
    HGDIOBJ of = SelectObject(dc, g_font);
    UINT f = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
    DrawTextW(dc, L"\u25C0", -1, &z[0], f);
    DrawTextW(dc, L"\u25B6", -1, &z[2], f);
    RECT d = z[1]; d.left = d.right - S(18);                 /* ▾ : un clic ouvre la liste */
    DrawTextW(dc, L"\u25BE", -1, &d, f);
    z[1].left += S(4); z[1].right = d.left;
    DrawTextW(dc, t, -1, &z[1], f | DT_END_ELLIPSIS);
    SelectObject(dc, of);
}

static LRESULT CALLBACK PipBarProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: {
        PipBarWake(h, l);
        int z = PipBarZone(GET_X_LPARAM(l));
        if (z != g_pipBarHot) { g_pipBarHot = z; InvalidateRect(h, NULL, FALSE); }
        return 0; }
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {     /* clics rapides : chacun compte */
        int z = PipBarZone(GET_X_LPARAM(l));
        SetTimer(g_main, TMR_PIPBAR, 2500, NULL);
        if (z != 1) { PipZap(z ? 1 : -1); InvalidateRect(h, NULL, FALSE); return 0; }
        RECT r; GetWindowRect(h, &r);
        HMENU m = ChMenu(IDM_PIPCH0, g_pipCh);
        TrackPopupMenu(m, TPM_LEFTBUTTON | TPM_BOTTOMALIGN, r.left + S(38), r.top, 0, g_main, NULL);
        DestroyMenu(m);
        return 0; }
    case WM_RBUTTONUP: { POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ClientToScreen(h, &p); PipMenu(p.x, p.y); return 0; }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        HDC md = CreateCompatibleDC(dc);
        HBITMAP bm = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ ob = SelectObject(md, bm);
        PipBarPaint(md, rc);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, md, 0, 0, SRCCOPY);
        SelectObject(md, ob); DeleteObject(bm); DeleteDC(md);
        EndPaint(h, &ps);
        return 0; }
    }
    return DefWindowProcW(h, msg, w, l);
}

/* ------------------------------------------------------------------ */
/* Fenêtres : cadre (liseré orange quand le PIP a le son) + zone vidéo */
/* ------------------------------------------------------------------ */
/* L'encart suit la souris (p : écran), sans sortir de l'image principale. */
static void PipDrag(POINT p)
{
    int dx = p.x - g_pdFrom.x, dy = p.y - g_pdFrom.y;
    if (!g_pdOn) {
        if (SideOn() || (abs(dx) <= GetSystemMetrics(SM_CXDRAG) && abs(dy) <= GetSystemMetrics(SM_CYDRAG))) return;
        g_pdOn = 1;
        PipBarPlace();
    }
    SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
    RECT h, r; GetWindowRect(g_host, &h); GetWindowRect(g_pip, &r);
    int w = r.right - r.left, ht = r.bottom - r.top;
    int x = Clamp(g_pdOrg.x + dx, h.left, max(h.left, h.right - w)), y = Clamp(g_pdOrg.y + dy, h.top, max(h.top, h.bottom - ht));
    SetWindowPos(g_pip, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/* Bouton relâché : l'encart se cale dans le coin le plus proche ; sans déplacement, c'était un clic (son). */
static void PipDrop(void)
{
    int on = g_pdOn, arm = g_pdArm;
    g_pdOn = g_pdArm = 0;
    if (arm) ReleaseCapture();
    if (on) {
        RECT h, r; GetWindowRect(g_host, &h); GetWindowRect(g_pip, &r);
        C.pipCorner = (r.left + r.right > h.left + h.right ? 1 : 0) | (r.top + r.bottom > h.top + h.bottom ? 2 : 0);
        PipPlace(); SettingsSync();
    } else if (arm) PipSetActive(1);
}

static LRESULT PipMouse(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: if (NearMainEdge(l)) return HTTRANSPARENT; break;   /* bords de la fenêtre principale */
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT && FitCursor()) return TRUE; break;   /* encart posé sur un coin : aussi */
    case WM_LBUTTONDOWN: {
        int c = FitCorner(h, l);
        if (c) {                                   /* coin ou bord des images : redimensionner la fenêtre */
            POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ClientToScreen(h, &p);
            SendMessageW(g_main, WM_NCLBUTTONDOWN, (WPARAM)c, MAKELPARAM(p.x, p.y));
            return 0;
        }
        RECT r; GetWindowRect(g_pip, &r);
        g_pdFrom.x = GET_X_LPARAM(l); g_pdFrom.y = GET_Y_LPARAM(l); ClientToScreen(h, &g_pdFrom);
        g_pdOrg.x = r.left; g_pdOrg.y = r.top;
        g_pdArm = 1; SetCapture(h);
        return 0; }
    case WM_MOUSEMOVE:
        if (g_pdArm && (w & MK_LBUTTON)) {
            POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ClientToScreen(h, &p);
            PipDrag(p);
        } else if (!g_pdArm) PipBarWake(h, l);
        return 0;
    case WM_LBUTTONUP: PipDrop(); return 0;
    case WM_CAPTURECHANGED: if (g_pdArm) { g_pdArm = g_pdOn = 0; PipPlace(); } return 0;   /* interrompu : il revient */
    case WM_LBUTTONDBLCLK: if (!FitCorner(h, l)) PipSwap(); return 0;
    case WM_RBUTTONUP: { POINT p; GetCursorPos(&p); PipMenu(p.x, p.y); return 0; }
    case WM_MOUSEWHEEL: SetVolume(C.volume + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 5 : -5)); return 0;
    }
    return -1;
}

/* Cadre de l'encart PIP (liseré orange quand il a le son). */
static LRESULT CALLBACK PipProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    LRESULT r = PipMouse(h, msg, w, l);
    if (r != -1) return r;
    switch (msg) {
    case WM_ERASEBKGND: {
        RECT rc; GetClientRect(h, &rc);
        HBRUSH b = CreateSolidBrush(PipHasSound() ? RGB(255, 150, 30) : RGB(70, 72, 82));
        FillRect((HDC)w, &rc, b); DeleteObject(b);
        return 1; }
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps); return 0; }
    }
    return DefWindowProcW(h, msg, w, l);
}

/* Zone vidéo de l'encart PIP (message d'attente, clics). */
static LRESULT CALLBACK PipVidProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    LRESULT r = PipMouse(h, msg, w, l);
    if (r != -1) return r;
    switch (msg) {
    case WM_COPYDATA: if (g_engine && l) { Mpc2OnCopyData((const COPYDATASTRUCT *)l); return TRUE; } break;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        if (!g_pipPlaying) {
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(170, 170, 178));
            HGDIOBJ of = SelectObject(dc, g_font);
            RECT t = rc; InflateRect(&t, -S(10), 0);
            RECT c = t; DrawTextW(dc, g_pipMsg, -1, &c, DT_CENTER | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
            t.top = (rc.bottom - (c.bottom - c.top)) / 2; t.bottom = t.top + (c.bottom - c.top);
            DrawTextW(dc, g_pipMsg, -1, &t, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
            SelectObject(dc, of);
        }
        EndPaint(h, &ps);
        return 0; }
    }
    return DefWindowProcW(h, msg, w, l);
}

/* Enregistre les classes de fenêtres du PIP. */
static void PipRegister(HINSTANCE hi)
{
    WNDCLASSEXW wc; memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc; wc.hInstance = hi; wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_HAND);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = PipProc; wc.lpszClassName = L"HrpPip";
    RegisterClassExW(&wc);
    wc.lpfnWndProc = PipVidProc; wc.lpszClassName = L"HrpPipVideo";
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassExW(&wc);
    wc.lpfnWndProc = PipBarProc; wc.lpszClassName = L"HrpPipBar";
    wc.hbrBackground = NULL;
    RegisterClassExW(&wc);
}

/* Créé caché avant le démarrage de libVLC (le second lecteur dessine dans g_pipVid). */
static void PipCreate(HWND owner)
{
    g_pip = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"HrpPip", NULL, WS_POPUP | WS_CLIPCHILDREN,
                            0, 0, 10, 10, owner, NULL, g_hi, NULL);
    if (g_pip) g_pipVid = CreateWindowExW(0, L"HrpPipVideo", NULL, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                                          0, 0, 10, 10, g_pip, NULL, g_hi, NULL);
    g_pipBar = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"HrpPipBar", NULL, WS_POPUP,
                               0, 0, 10, 10, owner, NULL, g_hi, NULL);
    if (g_pipBar) SetLayeredWindowAttributes(g_pipBar, 0, 225, LWA_ALPHA);
}
