/*
 * update.h — mises à jour de HomeRun Player.
 *
 * Au démarrage (puis toutes les 12 h) : lecture de la dernière release publiée
 * sur GitHub (api.github.com/repos/…/releases/latest) et comparaison avec la
 * version installée (APP_VER).  Si elle est plus récente, un bandeau apparaît
 * en haut de la fenêtre : « Télécharger » (zip de la release), « Nouveautés »
 * (page de la release), « ✕ » (ne plus signaler cette version).
 * Désactivable dans Paramètres › Interface ; « Vérifier maintenant » à la main.
 *
 * Inclus par vlcmaster.c après tuner.h.
 */
#define UPD_REPO L"Popov2026/VlcMaster-V2"
#define UPD_API  L"https://api.github.com/repos/" UPD_REPO L"/releases/latest"
#define UPD_PAGE L"https://github.com/" UPD_REPO L"/releases/latest"
/* Historique des versions, en français ou en anglais */
#define ABOUT_LOG(x) L"<a href=\"https://github.com/" UPD_REPO L"/blob/main/CHANGELOG" x L".md\">CHANGELOG" x L".md</a>"
#define ABOUT_ISSUES L"https://github.com/" UPD_REPO L"/issues"
#define ABOUT_SITE   L"https://popov2026.github.io/VlcMaster-V2/"

typedef struct { int ok, manual; wchar_t tag[32], page[512], zip[512], err[256]; } UpdInfo;
static UpdInfo g_upd;
enum { IDB_DL = 1, IDB_NOTES, IDB_CLOSE };
static HWND g_bdl, g_bnotes, g_bclose;

/* « v3.10.2 » → 3, 10, 2 ; renvoie <0, 0, >0 comme strcmp. */
static int VerCmp(const wchar_t *a, const wchar_t *b)
{
    for (int i = 0; i < 4; i++) {
        while (*a && !iswdigit(*a)) a++;
        while (*b && !iswdigit(*b)) b++;
        long x = *a ? wcstol(a, (wchar_t **)&a, 10) : 0, y = *b ? wcstol(b, (wchar_t **)&b, 10) : 0;
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}

/* Thread : lit la dernière release sur GitHub (numéro, page, zip). */
static DWORD WINAPI UpdThread(LPVOID pv)
{
    UpdInfo *u = (UpdInfo *)pv;
    size_t len = 0;
    char *buf = ReadHttp(UPD_API, &len, u->err);
    if (buf) {
        JV j; const char *ok = JVal(buf, &j, 0);
        if (ok && j.t == J_OBJ && JGetS(&j, "tag_name")) {
            u->ok = 1;
            JStrW(&j, "tag_name", u->tag, 32);
            JStrW(&j, "html_url", u->page, 512);
            const JV *as = JGet(&j, "assets");
            if (as && as->t == J_ARR)
                for (int i = 0; i < as->cnt; i++) {
                    const char *nm = JGetS(&as->v[i], "name"), *url = JGetS(&as->v[i], "browser_download_url");
                    if (nm && url && strstr(nm, ".zip")) { Utf8ToW(url, u->zip, 512); break; }
                }
        } else if (!u->err[0]) swprintf(u->err, 256, TR(L"réponse inattendue du serveur"));
        JFree(&j); free(buf);
    }
    PostMessageW(g_main, WM_APP_UPD, 0, (LPARAM)u);
    return 0;
}

/* Lance la vérification des mises à jour (manual = demandée par l'utilisateur). */
static void UpdCheck(int manual)
{
    UpdInfo *u = (UpdInfo *)calloc(1, sizeof *u);
    if (!u) return;
    u->manual = manual;
    if (g_set && manual) SetWindowTextW(U.updInfo, TR(L"Vérification…"));
    HANDLE h = CreateThread(NULL, 0, UpdThread, u, 0, NULL);
    if (h) CloseHandle(h); else free(u);
}

static int UpdNewer(void) { return g_upd.ok && VerCmp(g_upd.tag, APP_VER) > 0; }

/* Ligne « Version installée… » de Paramètres › Interface. */
static void UpdSettingsInfo(void)
{
    if (!g_set) return;
    wchar_t t[200];
    if (!g_upd.ok) {
        if (g_upd.err[0]) swprintf(t, 200, TR(L"Version %ls · vérification impossible : %ls"), APP_VER, g_upd.err);
        else swprintf(t, 200, TR(L"Version installée : %ls"), APP_VER);
    } else if (UpdNewer()) swprintf(t, 200, TR(L"Version installée : %ls · nouvelle version %ls disponible"), APP_VER, g_upd.tag);
    else swprintf(t, 200, TR(L"Version installée : %ls · à jour"), APP_VER);
    SetWindowTextW(U.updInfo, t);
}

/* Montre / cache le bandeau de nouvelle version (et refait la mise en page). */
static void BannerShow(int on)
{
    if (!g_banner) return;
    on = on && UpdNewer();
    if (on == g_bannerOn) { if (on) InvalidateRect(g_banner, NULL, TRUE); return; }
    g_bannerOn = on;
    LayoutMain();
    FitApply();
    if (on) InvalidateRect(g_banner, NULL, TRUE);
}

/* Résultat de la vérification : bandeau si une version plus récente existe. */
static void OnUpd(UpdInfo *u)
{
    int manual = u->manual;
    g_upd = *u; free(u);
    UpdSettingsInfo();
    if (!g_upd.ok) { if (manual) Flash(TR(L"Vérification des mises à jour impossible")); return; }
    if (UpdNewer()) {
        if (manual) C.updSkip[0] = 0;               /* vérification manuelle : on montre toujours */
        BannerShow(_wcsicmp(C.updSkip, g_upd.tag) != 0);
    } else {
        BannerShow(0);
        if (manual) { wchar_t t[120]; swprintf(t, 120, TR(L"HomeRun Player est à jour (%ls)"), APP_VER); Flash(t); }
    }
}

/* ------------------------------------------------------------------ */
/* Bandeau                                                             */
/* ------------------------------------------------------------------ */
static void BannerLayout(HWND h)
{
    RECT rc; GetClientRect(h, &rc);
    int bh = rc.bottom - S(8), y = S(4), x = rc.right - S(8);
    x -= S(30);  MoveWindow(g_bclose, x, y, S(30), bh, TRUE);
    x -= S(118); MoveWindow(g_bnotes, x, y, S(112), bh, TRUE);
    x -= S(130); MoveWindow(g_bdl, x, y, S(124), bh, TRUE);
}

/* Bandeau de nouvelle version : texte, Télécharger, Nouveautés, ✕. */
static LRESULT CALLBACK BannerProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_CREATE:
        g_bdl    = Mk(h, WC_BUTTONW, TR(L"⬇  Télécharger"), BS_DEFPUSHBUTTON, 0, IDB_DL);
        g_bnotes = Mk(h, WC_BUTTONW, TR(L"Nouveautés"), BS_PUSHBUTTON, 0, IDB_NOTES);
        g_bclose = Mk(h, WC_BUTTONW, L"✕", BS_PUSHBUTTON, 0, IDB_CLOSE);
        return 0;
    case WM_SIZE: BannerLayout(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        HBRUSH bg = CreateSolidBrush(RGB(255, 241, 204)); FillRect(dc, &rc, bg); DeleteObject(bg);
        HBRUSH ln = CreateSolidBrush(RGB(230, 170, 60)); RECT b = { 0, rc.bottom - 1, rc.right, rc.bottom }; FillRect(dc, &b, ln); DeleteObject(ln);
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(60, 40, 0));
        HGDIOBJ of = SelectObject(dc, g_font);
        wchar_t t[300];
        swprintf(t, 300, TR(L"⬆  Nouvelle version de %ls disponible : %ls  (vous avez la %ls)"), APP_NAME, g_upd.tag, APP_VER);
        RECT tr = { S(12), 0, rc.right - S(300), rc.bottom };
        DrawTextW(dc, t, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(dc, of);
        EndPaint(h, &ps);
        return 0; }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDB_DL:    ShellExecuteW(g_main, L"open", g_upd.zip[0] ? g_upd.zip : (g_upd.page[0] ? g_upd.page : UPD_PAGE), NULL, NULL, SW_SHOWNORMAL); break;
        case IDB_NOTES: ShellExecuteW(g_main, L"open", g_upd.page[0] ? g_upd.page : UPD_PAGE, NULL, NULL, SW_SHOWNORMAL); break;
        case IDB_CLOSE: wcsncpy(C.updSkip, g_upd.tag, 31); BannerShow(0); SaveConfig(); break;
        }
        SetFocus(g_main);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

/* Enregistre la classe du bandeau. */
static void BannerRegister(HINSTANCE hi)
{
    WNDCLASSEXW wc; memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc; wc.hInstance = hi; wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.lpfnWndProc = BannerProc; wc.lpszClassName = L"HrpBanner";
    RegisterClassExW(&wc);
}

/* Crée le bandeau (caché) dans la fenêtre principale. */
static void BannerCreate(HWND main)
{
    g_banner = CreateWindowExW(0, L"HrpBanner", NULL, WS_CHILD | WS_CLIPCHILDREN, 0, 0, 10, 10, main, NULL, g_hi, NULL);
    if (g_banner) EnumChildWindows(g_banner, SetFontProc, (LPARAM)g_font);
}

/* ------------------------------------------------------------------ */
/* À propos et contact                                                  */
/* ------------------------------------------------------------------ */
static HRESULT CALLBACK AboutProc(HWND h, UINT msg, WPARAM w, LPARAM l, LONG_PTR ref)
{
    (void)w; (void)ref;
    if (msg == TDN_HYPERLINK_CLICKED) ShellExecuteW(h, L"open", (const wchar_t *)l, NULL, NULL, SW_SHOWNORMAL);
    return S_OK;
}

/* Version, à quoi sert l'appli, où poser une question ou signaler un bug. */
static void ShowAbout(HWND owner)
{
    wchar_t t[1100], head[80];
    swprintf(head, 80, L"%ls %ls", APP_NAME, APP_VER);
    swprintf(t, 1100, TR(L"Lecteur TV gratuit et indépendant pour les tuners HDHomeRun.\n\nQuestions, bugs et demandes :\n%ls\n\nPage du projet :\n%ls"),
             L"<a href=\"" ABOUT_ISSUES L"\">" ABOUT_ISSUES L"</a>", L"<a href=\"" ABOUT_SITE L"\">" ABOUT_SITE L"</a>");
    size_t n = wcslen(t);
    swprintf(t + n, 1100 - n, L"\n\n%ls : %ls", TR(L"Nouveautés"), g_lang ? ABOUT_LOG(L"") : ABOUT_LOG(L".fr"));
    TASKDIALOGCONFIG c; memset(&c, 0, sizeof c);
    c.cbSize = sizeof c; c.hwndParent = owner; c.hInstance = g_hi;
    c.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW | TDF_SIZE_TO_CONTENT;
    c.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    c.pszWindowTitle = TR(L"À propos et contact"); c.pszMainIcon = MAKEINTRESOURCEW(1);
    c.pszMainInstruction = head; c.pszContent = t; c.pfCallback = AboutProc;
    /* comctl32 version 6 (manifeste activé au démarrage) : l'import direct viserait la version 5 et empêcherait le lancement */
    typedef HRESULT (WINAPI *TdFn)(const TASKDIALOGCONFIG *, int *, int *, BOOL *);
    TdFn td = (TdFn)(void *)GetProcAddress(LoadLibraryW(L"comctl32.dll"), "TaskDialogIndirect");
    if (!td || FAILED(td(&c, NULL, NULL, NULL))) ShellExecuteW(owner, L"open", ABOUT_SITE, NULL, NULL, SW_SHOWNORMAL);
}

/* ------------------------------------------------------------------ */
/* Envoyer les journaux AC-4 au développeur                            */
/* ------------------------------------------------------------------ */
#define LOG_MAIL "contact.popovradio@gmail.com"

/* Ajoute à « out » la fin (2 Mo) d'un journal, à partir d'un début de ligne ; 1 s'il a du contenu. */
static int LogAppend(HANDLE out, const wchar_t *path)
{
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER len, pos; DWORD n = 0, w;
    const DWORD cap = 2u << 20;
    char *b = NULL, t[400], p8[300];
    if (!GetFileSizeEx(f, &len) || len.QuadPart <= 0 || !(b = malloc(cap))) { CloseHandle(f); return 0; }
    int cut = len.QuadPart > (LONGLONG)cap;
    pos.QuadPart = cut ? len.QuadPart - cap : 0;
    SetFilePointerEx(f, pos, NULL, FILE_BEGIN);
    int ok = ReadFile(f, b, cap, &n, NULL) && n;
    CloseHandle(f);
    if (ok) {
        const char *s = b, *nl = cut ? memchr(b, '\n', n) : NULL;
        if (nl) { n -= (DWORD)(nl + 1 - b); s = nl + 1; }
        const wchar_t *name = wcsrchr(path, L'\\');
        int k = snprintf(t, sizeof t, "\r\n##### %s (%lu Ko)%s\r\n", Ac4U8(name ? name + 1 : path, p8, sizeof p8),
                         (unsigned long)(len.QuadPart / 1024), cut ? " — fin" : "");
        WriteFile(out, t, (DWORD)k, &w, NULL);
        ok = WriteFile(out, s, n, &w, NULL) && w == n;
    }
    free(b);
    return ok;
}

/* Réunit les journaux dans %TEMP%\HomeRunPlayer-log.txt ; 0 s'il n'y en a aucun. */
static int LogBuild(wchar_t *path, int cap)
{
    wchar_t dir[MAX_PATH]; GetTempPathW(MAX_PATH, dir);
    swprintf(path, cap, L"%lsHomeRunPlayer-log.txt", dir);
    HANDLE o = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (o == INVALID_HANDLE_VALUE) return 0;
    char t[400], v8[40]; DWORD w;
    OSVERSIONINFOW os; memset(&os, 0, sizeof os); os.dwOSVersionInfoSize = sizeof os;
    typedef LONG (WINAPI *RgvFn)(OSVERSIONINFOW *);
    RgvFn rgv = (RgvFn)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    if (rgv) rgv(&os);
    int k = snprintf(t, sizeof t, "\xEF\xBB\xBFHomeRun Player %s — Windows %lu.%lu.%lu\r\n" LOG_MAIL "\r\n", Ac4U8(APP_VER, v8, sizeof v8),
                     os.dwMajorVersion, os.dwMinorVersion, os.dwBuildNumber);
    WriteFile(o, t, (DWORD)k, &w, NULL);
    int any = LogAppend(o, g_acLog);
    any |= LogAppend(o, g_acFfLog);
    CloseHandle(o);
    if (!any) DeleteFileW(path);
    return any;
}

/* Ajoute « s » à une adresse mailto (UTF-8, tout ce qui n'est pas simple en %XX). */
static void MailEnc(wchar_t *o, int cap, const wchar_t *s)
{
    char u[1200]; Ac4U8(s, u, sizeof u);
    int n = (int)wcslen(o);
    for (const unsigned char *p = (const unsigned char *)u; *p && n < cap - 4; p++) {
        if ((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || strchr("-._~", *p)) o[n++] = *p;
        else { static const wchar_t hx[] = L"0123456789ABCDEF"; o[n++] = L'%'; o[n++] = hx[*p >> 4]; o[n++] = hx[*p & 15]; }
    }
    o[n] = 0;
}

/* Bouton « Envoyer au développeur… » : e-mail tout prêt, et le fichier à joindre montré dans son dossier. */
static void SendLogs(HWND owner)
{
    wchar_t path[MAX_PATH], t[1600], u[2000], s[400];
    if (!LogBuild(path, MAX_PATH)) { MessageBoxW(owner, TR(L"Aucun journal AC-4 pour l'instant."), APP_NAME, MB_ICONINFORMATION); return; }
    swprintf(t, 1600, TR(L"Un message à %ls va s'ouvrir dans votre messagerie.\n\nJoignez-y ce fichier s'il n'y est pas déjà :\n%ls\n\nIl contient des noms de chaînes, des adresses de votre réseau local et des noms de dossiers. Rien ne part tant que vous n'envoyez pas le message."),
             L"" LOG_MAIL, path);
    if (MessageBoxW(owner, t, APP_NAME, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK) return;
    wcscpy(u, L"mailto:" LOG_MAIL L"?subject=");
    swprintf(s, 400, L"HomeRun Player %ls — AC-4 log — Windows", APP_VER);
    MailEnc(u, 2000, s);
    wcscat(u, L"&body=");
    MailEnc(u, 2000, TR(L"Décrivez le problème : heure, chaînes, ce que vous avez vu ou entendu."));
    swprintf(s, 400, L"/select,\"%ls\"", path);
    ShellExecuteW(owner, NULL, L"explorer.exe", s, NULL, SW_SHOWNORMAL);
    ShellExecuteW(owner, L"open", u, NULL, NULL, SW_SHOWNORMAL);
}

