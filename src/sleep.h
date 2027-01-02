/*
 * sleep.h — arrêt auto : à l'heure choisie, éteint l'ordinateur, le met en veille ou ferme l'appli.
 *
 * Réglé pour la séance (clic droit sur l'image, bouton ☾) : 15 à 90 minutes, ou la fin de l'émission.  Seule
 * l'action est mémorisée (INI, Interface/ArretAuto) ; la minuterie est toujours désactivée au lancement.
 * Une minute avant, un message au-dessus de l'image propose d'annuler (Échap) ou d'ajouter 15 minutes (Entrée).
 * Enregistrements en cours ou programmés : l'image et le son s'arrêtent, et l'action attend qu'ils soient finis.
 * L'arrêt demandé à Windows est normal, jamais forcé : un document non enregistré ailleurs le bloque.
 *
 * Inclus par vlcmaster.c après pip.h.
 */
enum { SLA_OFF, SLA_SUSPEND, SLA_CLOSE };                 /* C.sleepAct */
static const int SL_MIN[5] = { 15, 30, 45, 60, 90 };
#define SL_PROG 6                                         /* rang « fin de l'émission » dans le menu */
#define SL_WARN 60                                        /* message affiché tant de secondes avant */

static long long g_slEnd, g_slLast;                       /* heure de l'arrêt (0 : désactivé), dernier passage */
static int  g_slSel;                                      /* rang choisi dans le menu (-1 : prolongé) */
static int  g_slWait, g_slIdle;                           /* image arrêtée, attend la fin des enregistrements */
static int  g_slPower;                                    /* extinction à demander une fois l'appli fermée */
static HWND g_slw;                                        /* message « arrêt dans 42 s » */

static int SleepBusy(void) { return RecCount() > 0 || g_nsch > 0; }
static int SleepWarn(void) { return g_slw && IsWindowVisible(g_slw); }

/* Secondes avant l'arrêt. */
static long long SleepLeft(void) { return g_slEnd ? g_slEnd - NowEpoch() : 0; }

static void SleepOff(void)
{
    g_slEnd = 0; g_slSel = 0; g_slWait = 0;
    KillTimer(g_main, TMR_SLEEP);
    if (g_slw) ShowWindow(g_slw, SW_HIDE);
    BarTexts();
}

/* Programme l'arrêt à l'heure t ; sel : rang dans le menu. */
static void SleepAt(long long t, int sel)
{
    wchar_t hm[16], s[96];
    g_slEnd = t; g_slSel = sel; g_slWait = 0; g_slLast = NowEpoch();
    if (g_slw) ShowWindow(g_slw, SW_HIDE);
    SetTimer(g_main, TMR_SLEEP, 1000, NULL);
    FmtHM(t, hm);
    swprintf(s, 96, SleepBusy() ? TR(L"Arrêt auto à %ls, une fois les enregistrements finis") : TR(L"Arrêt auto à %ls"), hm);
    Flash(s);
    BarTexts();
}

static void SleepCancel(void)
{
    if (!g_slEnd) return;
    SleepOff();
    Flash(TR(L"Arrêt auto désactivé"));
}

static void SleepMore(void)
{
    long long n = NowEpoch();
    SleepAt((g_slEnd > n ? g_slEnd : n) + 15 * 60, -1);
}

/* Entrée, Échap (clavier, télécommande, manette) pendant le message ; 1 si la touche est prise. */
static int SleepKey(WPARAM vk)
{
    if (!SleepWarn() || (vk != VK_RETURN && vk != VK_ESCAPE)) return 0;
    if (vk == VK_RETURN) SleepMore(); else SleepCancel();
    return 1;
}

/* Émission en cours de l'image principale, dont la fin peut servir d'heure d'arrêt ; NULL s'il n'y en a pas. */
static const Prog *SleepProg(void)
{
    return g_fileMode || g_cur < 0 ? NULL : ProgAt(GuideForCh(g_cur), NowEpoch(), NULL);
}

static void SleepMenuFill(HMENU m)
{
    wchar_t t[96], hm[16];
    AppendMenuW(m, MF_STRING | (!g_slEnd ? MF_CHECKED : 0), IDM_SLEEP0, TR(L"Désactivé"));
    for (int i = 0; i < 5; i++) {
        swprintf(t, 96, TR(L"Dans %d minutes"), SL_MIN[i]);
        AppendMenuW(m, MF_STRING | (g_slEnd && g_slSel == i + 1 ? MF_CHECKED : 0), IDM_SLEEP0 + i + 1, t);
    }
    const Prog *p = SleepProg();
    if (p) { FmtHM(p->en, hm); swprintf(t, 96, L"%ls\t%ls", TR(L"À la fin de l'émission"), hm); }
    else wcscpy(t, TR(L"À la fin de l'émission"));
    AppendMenuW(m, MF_STRING | (p ? 0 : MF_GRAYED) | (g_slEnd && g_slSel == SL_PROG ? MF_CHECKED : 0), IDM_SLEEP0 + SL_PROG, t);
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    static const wchar_t *act[3] = { L"Éteindre l'ordinateur", L"Mettre l'ordinateur en veille", L"Fermer HomeRun Player" };
    for (int i = 0; i < 3; i++) AppendMenuW(m, MF_STRING, IDM_SLEEPACT0 + i, TR(act[i]));
    CheckMenuRadioItem(m, IDM_SLEEPACT0, IDM_SLEEPACT0 + 2, (UINT)(IDM_SLEEPACT0 + C.sleepAct), MF_BYCOMMAND);
}

/* Sous-menu du clic droit : l'heure prévue à droite du titre. */
static void SleepMenuAdd(HMENU m)
{
    HMENU s = CreatePopupMenu();
    wchar_t t[96], hm[16];
    SleepMenuFill(s);
    wcscpy(t, TR(L"Arrêt auto"));
    if (g_slEnd) { FmtHM(g_slEnd, hm); swprintf(t, 96, L"%ls\t%ls", TR(L"Arrêt auto"), hm); }
    AppendMenuW(m, MF_POPUP | (g_slEnd ? MF_CHECKED : 0), (UINT_PTR)s, t);
}

/* Menu du bouton ☾ de la barre. */
static void ShowSleepMenu(void)
{
    RECT r; GetWindowRect(GetDlgItem(g_main, IDC_SLEEPBTN), &r);
    HMENU m = CreatePopupMenu();
    SleepMenuFill(m);
    TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_RIGHTALIGN | TPM_BOTTOMALIGN, r.right, r.top, 0, g_main, NULL);
    DestroyMenu(m);
}

static int SleepCommand(int id)
{
    if (id == IDC_SLEEPBTN) { ShowSleepMenu(); return 1; }
    if (id >= IDM_SLEEPACT0 && id < IDM_SLEEPACT0 + 3) {
        C.sleepAct = id - IDM_SLEEPACT0; SaveConfig();
        if (g_slw) InvalidateRect(g_slw, NULL, FALSE);
        return 1;
    }
    if (id < IDM_SLEEP0 || id > IDM_SLEEP0 + SL_PROG) return 0;
    int i = id - IDM_SLEEP0;
    const Prog *p = SleepProg();
    if (!i) SleepCancel();
    else if (i < SL_PROG) SleepAt(NowEpoch() + SL_MIN[i - 1] * 60, i);
    else if (p) SleepAt(p->en, i);
    return 1;
}

/* Texte du bouton de la barre : ☾, et les minutes restantes. */
static void SleepBtnText(wchar_t *t, int cap, int compact)
{
    long long l = (SleepLeft() + 59) / 60;
    if (!g_slEnd) swprintf(t, (size_t)cap, compact ? L"\u263E" : L"\u263E  %ls", TR(L"Arrêt auto"));
    else if (g_slWait) wcscpy(t, compact ? L"\u263E \u25CF" : L"\u263E  \u25CF REC");
    else swprintf(t, (size_t)cap, compact ? L"\u263E %lld" : L"\u263E  %lld min", l < 0 ? 0 : l);
}

/* ---- l'arrêt ---- */
static int SleepPrivilege(void)
{
    HANDLE tk; TOKEN_PRIVILEGES p; int ok = 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tk)) return 0;
    p.PrivilegeCount = 1; p.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (LookupPrivilegeValueW(NULL, L"SeShutdownPrivilege", &p.Privileges[0].Luid))
        ok = AdjustTokenPrivileges(tk, FALSE, &p, 0, NULL, NULL) && GetLastError() == ERROR_SUCCESS;
    CloseHandle(tk);
    return ok;
}

#ifdef SLEEP_DRYRUN                                       /* essais : note la demande au lieu d'éteindre le PC */
static BOOL SleepDry(const char *what)
{
    wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); wcscat(p, L"hr_sleep_dry.txt");
    FILE *f = _wfopen(p, L"a");
    if (f) { fprintf(f, "%s\n", what); fclose(f); }
    return TRUE;
}
#define SL_EXIT(f, r)  SleepDry("extinction")
#define SL_SUSPEND(fn) SleepDry("veille")
#else
#define SL_EXIT(f, r)  ExitWindowsEx(f, r)
#define SL_SUSPEND(fn) fn(FALSE, FALSE, FALSE)
#endif

/* Extinction : appelée quand l'appli a fini de se fermer.  Comme « Arrêter » du menu Démarrer (démarrage rapide gardé). */
static void SleepPowerOff(void)
{
    if (!g_slPower) return;
    if (!SleepPrivilege() || !SL_EXIT(EWX_POWEROFF | 0x00400000 /* EWX_HYBRID_SHUTDOWN */,
                                      SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED))
        MessageBoxW(NULL, TR(L"Windows a refusé d'éteindre l'ordinateur."), APP_NAME, MB_ICONWARNING);
}

static void SleepSuspend(void)
{
    typedef BOOLEAN (WINAPI *Fn)(BOOLEAN, BOOLEAN, BOOLEAN);
    HMODULE h = LoadLibraryExW(L"powrprof.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    Fn f = h ? (Fn)(void (*)(void))GetProcAddress(h, "SetSuspendState") : NULL;
    if (!f || !SleepPrivilege() || !SL_SUSPEND(f)) Flash(TR(L"Windows a refusé la mise en veille."));
    if (h) FreeLibrary(h);
}

static void SleepDo(void)
{
    SleepOff();
    if (C.sleepAct == SLA_SUSPEND) { SleepSuspend(); return; }
    g_slPower = C.sleepAct == SLA_OFF;
    PostMessageW(g_main, WM_CLOSE, 0, 0);
}

/* ---- message « arrêt dans 42 s » : au-dessus de tout, sans prendre le focus ---- */
static void SleepBtns(RECT rc, RECT *more, RECT *cancel)
{
    int m = S(18), g = S(10), w = (rc.right - 2 * m - g) / 2, y = rc.bottom - m - S(34);
    RECT a = { m, y, m + w, y + S(34) }, b = { m + w + g, y, rc.right - m, y + S(34) };
    *more = a; *cancel = b;
}

static void SleepShow(void)
{
    if (!g_slw) return;
    RECT r;
    if (IsIconic(g_main) || !IsWindowVisible(g_host)) SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    else GetWindowRect(g_host, &r);
    int w = S(420), h = S(112);
    HudFonts();
    SetWindowRgn(g_slw, CreateRoundRectRgn(0, 0, w + 1, h + 1, S(18), S(18)), FALSE);
    SetWindowPos(g_slw, HWND_TOPMOST, (r.left + r.right - w) / 2, r.bottom - h - S(70), w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_slw, NULL, FALSE);
}

static void SleepPaint(HDC dc, RECT rc)
{
    static const wchar_t *msg[3] = { L"Arrêt de l'ordinateur dans %d s", L"Mise en veille dans %d s", L"Fermeture de HomeRun Player dans %d s" };
    wchar_t t[96]; long long l = SleepLeft();
    RECT b[2], tr = { S(12), S(12), rc.right - S(12), S(48) };
    HBRUSH bg = CreateSolidBrush(RGB(16, 17, 22)), bt = CreateSolidBrush(RGB(52, 54, 64));
    FillRect(dc, &rc, bg); DeleteObject(bg);
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, g_hudSmall);
    SetTextColor(dc, RGB(245, 245, 250));
    swprintf(t, 96, TR(msg[C.sleepAct]), (int)(l < 0 ? 0 : l));
    DrawTextW(dc, t, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SleepBtns(rc, &b[0], &b[1]);
    for (int i = 0; i < 2; i++) {
        FillRect(dc, &b[i], bt);
        DrawTextW(dc, TR(i ? L"Annuler  (Échap)" : L"+ 15 minutes  (Entrée)"), -1, &b[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    DeleteObject(bt);
}

static LRESULT CALLBACK SleepProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_LBUTTONUP: {
        RECT rc, a, b; GetClientRect(h, &rc); SleepBtns(rc, &a, &b);
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        if (PtInRect(&a, p)) SleepMore(); else if (PtInRect(&b, p)) SleepCancel();
        return 0; }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        HDC md = CreateCompatibleDC(dc);
        HBITMAP bm = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ ob = SelectObject(md, bm), of = SelectObject(md, GetStockObject(DEFAULT_GUI_FONT));
        SleepPaint(md, rc);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, md, 0, 0, SRCCOPY);
        SelectObject(md, of); SelectObject(md, ob);
        DeleteObject(bm); DeleteDC(md);
        EndPaint(h, &ps);
        return 0; }
    }
    return DefWindowProcW(h, msg, w, l);
}

static void SleepCreate(HINSTANCE hi)
{
    WNDCLASSEXW wc; memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc; wc.hInstance = hi; wc.lpfnWndProc = SleepProc; wc.lpszClassName = L"VlcMasterSleep";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassExW(&wc);
    g_slw = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"VlcMasterSleep", NULL, WS_POPUP, 0, 0, 10, 10, NULL, NULL, hi, NULL);
}

/* Toutes les secondes tant que l'arrêt est programmé. */
static void SleepTick(void)
{
    long long now = NowEpoch(), gap = now - g_slLast;
    g_slLast = now;
    if (!g_slEnd || g_quitting) return;
    if (g_slWait) {
        if (!g_userStopped) { SleepCancel(); return; }    /* lecture relancée : quelqu'un est là */
        if (SleepBusy()) g_slIdle = 0;
        else if (++g_slIdle >= 3) SleepDo();
        return;
    }
    if (now >= g_slEnd && gap > 90) { SleepCancel(); return; }   /* l'ordinateur dormait à l'heure dite : rien au réveil */
    BarTexts();
    if (now >= g_slEnd) {
        if (g_slw) ShowWindow(g_slw, SW_HIDE);
        if (!SleepBusy() && C.sleepAct != SLA_SUSPEND) { SleepDo(); return; }
        if (SleepBusy()) Flash(TR(L"Arrêt auto : attend la fin des enregistrements"));
        StopPlayback();
        if (g_pipOn) PipOff();
        g_slWait = 1; g_slIdle = 0;
        BarTexts();
    } else if (g_slEnd - now <= SL_WARN) {
        if (!SleepWarn()) SleepShow(); else InvalidateRect(g_slw, NULL, FALSE);
    }
}
