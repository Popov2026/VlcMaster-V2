/*
 * ac4.h — son des chaînes ATSC 3.0 (inclus dans vlcmaster.c)
 *
 * Les chaînes ATSC 3.0 (États-Unis) diffusent le son en Dolby AC-4, que VLC 3 ne sait pas décoder :
 * l'image passe, le son reste muet.  Option « Son ATSC 3.0 » (⚙ Paramètres › Moteur) :
 *  - ffmpeg.exe (compilé depuis librempeg, qui contient un décodeur AC-4 ; workflow
 *    .github/workflows/ffmpeg-ac4.yml) est fourni dans le zip de la version, dossier « ffmpeg-ac4-3\ » à côté
 *    de HomeRunPlayer.exe (package_win.py).  L'appli ne télécharge ni n'installe aucun programme : sans ce
 *    dossier, le bouton ouvre la page de ffmpeg dans le navigateur et indique où le mettre ;
 *  - une chaîne dont VLC ne trouve aucune piste son lisible (image présente) est notée dans l'INI
 *    ([AC4]) puis relue par un relais : ffmpeg lit le flux du tuner, garde l'image telle quelle et
 *    convertit le son en AC-3 ; un petit serveur HTTP local (127.0.0.1) passe le résultat à libVLC ;
 *  - option désactivée ou ffmpeg absent : message expliquant comment avoir le son.
 * Un relais par image (g_acR) ; celui du PIP ne démarre que si on lui donne le son.  La pause en différé n'est pas utilisée sur ces chaînes.
 * ffmpeg tourne dans un « job » Windows : il s'arrête avec l'appli, même en cas de plantage.
 * Journaux (⚙ Paramètres › Moteur › Journaux AC-4) :
 *  - %TEMP%\HomeRunPlayer-ac4.log : ce que fait l'appli (détection et pistes vues, adresse du relais,
 *    connexions de libVLC, lancement de ffmpeg et sa ligne de commande, octets relayés, fin et code de sortie,
 *    événements de libVLC pendant le relais) ;
 *  - %TEMP%\HomeRunPlayer-ffmpeg.log : la sortie de ffmpeg en mode détaillé (-loglevel level+verbose,
 *    statistiques toutes les 10 s), chaque lancement précédé d'un en-tête.
 * Si la lecture par le relais échoue, l'image affiche la dernière erreur utile de ffmpeg.
 */

#define AC4_DIR   L"ffmpeg-ac4-3"              /* -3 : conversion du son allégée */
#define AC4_PAGE  L"https://github.com/Popov2026/VlcMaster-V2/releases/tag/ffmpeg-ac4-3"

static wchar_t  g_acDir[MAX_PATH];           /* dossier de ffmpeg.exe */
static SOCKET   g_acLsn = INVALID_SOCKET;
static int      g_acPort;
static HANDLE   g_acJob;
typedef struct {                             /* relais d'une image */
    const char *path, *label;                /* « GET /<path>/<gen> » ; précision pour le journal */
    int     on;                              /* image lue par le relais */
    LONG    gen;
    char    src[1024];
    HANDLE  proc;                            /* ffmpeg en cours (g_acCs) */
    wchar_t err[400];                        /* dernière erreur utile de ffmpeg (fin de relais) */
    long long ffPos;                         /* journal de ffmpeg déjà examiné */
    ULONGLONG whyAt;                         /* dernière recherche de cause */
    int     track;                           /* piste son convertie, -1 = toutes */
} Ac4Relay;
static Ac4Relay g_acR[2] = { { .path = "ac4", .label = "" }, { .path = "ac4pip", .label = " du PIP" } };
#define g_acOn g_acR[0].on                   /* image principale lue par le relais */
static CRITICAL_SECTION g_acCs;
static CRITICAL_SECTION g_acLogCs;
static wchar_t  g_acLog[MAX_PATH], g_acFfLog[MAX_PATH];   /* journaux de l'appli et de ffmpeg */

/* Ajoute une ligne horodatée au journal de l'appli (UTF-8). */
static void Ac4Log(const char *fmt, ...)
{
    if (!g_acLog[0]) return;
    char line[2600]; SYSTEMTIME st; GetLocalTime(&st);
    int n = snprintf(line, sizeof line, "%04u-%02u-%02u %02u:%02u:%02u.%03u  ", st.wYear, st.wMonth, st.wDay,
                     st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt);
    int k = vsnprintf(line + n, sizeof line - (size_t)n - 3, fmt, ap);
    va_end(ap);
    if (k < 0) k = 0;
    n += k; if (n > (int)sizeof line - 3) n = (int)sizeof line - 3;
    line[n++] = '\r'; line[n++] = '\n';
    EnterCriticalSection(&g_acLogCs);
    HANDLE f = CreateFileW(g_acLog, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, line, (DWORD)n, &w, NULL); CloseHandle(f); }
    LeaveCriticalSection(&g_acLogCs);
}

/* Chaîne large → UTF-8 (pour le journal). */
static const char *Ac4U8(const wchar_t *w, char *b, int cap)
{
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, b, cap, NULL, NULL)) b[0] = 0;
    return b;
}

/* Dernière ligne utile du journal de ffmpeg : non vide, sans les avertissements sans importance, sans le
   préfixe « [xxx @ 0x…] » ni le niveau « [error] ». */
static void Ac4LastFfError(wchar_t *o, int cap)
{
    o[0] = 0;
    HANDLE f = CreateFileW(g_acFfLog, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER sz; GetFileSizeEx(f, &sz);
    DWORD want = sz.QuadPart > 65536 ? 65536 : (DWORD)sz.QuadPart, rd = 0;
    LARGE_INTEGER pos; pos.QuadPart = sz.QuadPart - want; SetFilePointerEx(f, pos, NULL, FILE_BEGIN);
    char *b = (char *)malloc(want + 1);
    if (b && ReadFile(f, b, want, &rd, NULL)) {
        b[rd] = 0;
        for (DWORD i = 0; i < rd; i++) if (b[i] == '\r') b[i] = '\n';
        char *best = NULL, *firstErr = NULL;     /* dernier lancement : première erreur (la plus précise), sinon la dernière ligne */
        for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) {
            while (*l == ' ') l++;
            if (!strncmp(l, "===", 3)) { best = firstErr = NULL; continue; }
            if (!*l || strstr(l, "non-existing PPS") || strstr(l, "Last message repeated")
                || !strncmp(l, "frame=", 6) || !strncmp(l, "size=", 5) || strstr(l, "[info]") || strstr(l, "[verbose]")) continue;
            if (!firstErr && (strstr(l, "[error]") || strstr(l, "[fatal]"))) firstErr = l;
            best = l;
        }
        if (firstErr) best = firstErr;
        if (best) {
            for (int pass = 0; pass < 3 && *best == '['; pass++) {      /* [mpegts @ 0x…] [error] */
                char *e = strchr(best, ']'); if (!e) break;
                best = e + 1; while (*best == ' ') best++;
            }
            Utf8ToW(best, o, cap);
        }
    }
    free(b); CloseHandle(f);
}

/* Texte à afficher quand la lecture par le relais échoue ; 0 si rien de connu. */
static int Ac4FailText(const Ac4Relay *r, wchar_t *o, int cap)
{
    if (!r->err[0]) return 0;
    swprintf(o, (size_t)cap, L"%ls", r->err);
    return 1;
}

/* ffmpeg.exe est-il là ?  Cherché à côté de l'exe (zip de la version), puis à côté de HomeRunPlayer.ini
   (dossier de l'utilisateur, ou ffmpeg installé par une version précédente).  Thread principal. */
static int Ac4Installed(void)
{
    wchar_t ini[MAX_PATH]; wcscpy(ini, g_ini);
    wchar_t *s = wcsrchr(ini, L'\\'); if (s) *s = 0;
    const wchar_t *base[2] = { g_exedir, ini };
    for (int i = 0; i < 2; i++) {
        wchar_t d[MAX_PATH], p[MAX_PATH];
        swprintf(d, MAX_PATH, L"%ls\\" AC4_DIR, base[i]);
        swprintf(p, MAX_PATH, L"%ls\\ffmpeg.exe", d);
        int has = GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
        if ((has || i) && wcscmp(d, g_acDir)) wcscpy(g_acDir, d);     /* absent partout : dossier à remplir */
        if (has) return 1;
    }
    return 0;
}

/* Chaînes repérées comme AC-4 (clé de l'URL), gardées dans l'INI. */
static int Ac4Known(unsigned long long key)
{
    wchar_t k[24]; swprintf(k, 24, L"%016llx", key);
    return GetPrivateProfileIntW(L"AC4", k, 0, g_ini) != 0;
}
static void Ac4Remember(unsigned long long key)
{
    wchar_t k[24]; swprintf(k, 24, L"%016llx", key);
    WritePrivateProfileStringW(L"AC4", k, L"1", g_ini);
}

/* Libellé de la piste i, comme celui des pistes de VLC (« Anglais », « Anglais 2 »). */
static void Ac4LangLabel(const AcLangs *l, int i, wchar_t *o, int cap)
{
    const char *two = NULL, *en = AlName(l->code[i], &two);
    wchar_t w[8] = L"", n[80] = L"";
    if (two) { Utf8ToW(two, w, 8); GetLocaleInfoEx(w, LOCALE_SLOCALIZEDLANGUAGENAME, n, 80); }
    if (!n[0]) Utf8ToW(en ? en : l->code[i], n, 80);
    n[0] = towupper(n[0]);
    int r = AlRank(l, i);
    if (r > 1) swprintf(o, (size_t)cap, L"%ls %d", n, r); else swprintf(o, (size_t)cap, L"%ls", n);
}

/* Langues de la chaîne lue par ce relais ; 0 si ffmpeg les convertit toutes, ou s'il n'y en a qu'une. */
static int Ac4Langs(const Ac4Relay *r, AcLangs *l)
{
    l->n = 0;
    if (!r->on || r->track < 0) return 0;
    EnterCriticalSection(&g_acCs);
    const AcLangs *p = AlGet(r->src); if (p) *l = *p;
    LeaveCriticalSection(&g_acCs);
    return l->n > 1 ? l->n : 0;
}

/* Piste à convertir : la langue mémorisée, sinon la première ; -1 = toutes (langue voulue, mais pistes encore inconnues). */
static int Ac4PickTrack(const char *url)
{
    if (!C.prefAudio[0]) return 0;
    AcLangs l; l.n = 0;
    EnterCriticalSection(&g_acCs);
    const AcLangs *p = AlGet(url); if (p) l = *p;
    LeaveCriticalSection(&g_acCs);
    if (!l.n) return -1;
    for (int i = 0; i < l.n; i++) { wchar_t t[96]; Ac4LangLabel(&l, i, t, 96); if (!_wcsicmp(t, C.prefAudio)) return i; }
    return 0;
}

/* Arrête le ffmpeg en cours (zapping, arrêt, fermeture). */
static void Ac4Kill(Ac4Relay *r)
{
    EnterCriticalSection(&g_acCs);
    if (r->proc) { TerminateProcess(r->proc, 0); CloseHandle(r->proc); r->proc = NULL; }
    LeaveCriticalSection(&g_acCs);
}

static void Ac4StopR(Ac4Relay *r)
{
    if (!r->on) return;
    Ac4Log("relais%s arrêté (zapping vers une chaîne normale, arrêt ou fichier)", r->label);
    r->on = 0;
    InterlockedIncrement(&r->gen);
    Ac4Kill(r);
}
static void Ac4Stop(void) { Ac4StopR(&g_acR[0]); }

/* Lance ffmpeg sur src ; renvoie l'extrémité de lecture de sa sortie (MPEG-TS), ou NULL.
   r : ffmpeg de ce relais (r->proc, un seul à la fois) ; NULL : le processus est rendu dans proc à
   l'appelant (enregistrement converti, record.h), qui l'arrête et le ferme lui-même.
   gen : génération servie ; si la chaîne change pendant le lancement, ce ffmpeg est arrêté (NULL). */
static HANDLE Ac4SpawnEx(const char *src, Ac4Relay *r, long gen, HANDLE *proc)
{
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE rd = NULL, wr = NULL;
    if (!CreatePipe(&rd, &wr, &sa, 1 << 20)) return NULL;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    HANDLE lg = CreateFileW(g_acFfLog, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS, 0, NULL);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    wchar_t wsrc[1024]; Utf8ToW(src, wsrc, 1024);
    wchar_t cmd[2048], map[16] = L"0:a?";                  /* enregistrement (r NULL) : toutes les langues */
    if (r && r->track >= 0) swprintf(map, 16, L"0:a:%d?", r->track);
    swprintf(cmd, 2048, L"\"%ls\\ffmpeg.exe\" -hide_banner -nostdin -loglevel level+verbose -stats -stats_period 10 -fflags +genpts+discardcorrupt "
             L"-probesize 5000000 -analyzeduration 3000000 -i \"%ls\" -map 0:v:0? -map %ls "
             L"-c:v copy -c:a ac3 -b:a 384k -f mpegts pipe:1", g_acDir, wsrc, map);
    if (lg != INVALID_HANDLE_VALUE) {                  /* en-tête de ce lancement dans le journal de ffmpeg */
        char h[2600], c8[2400]; SYSTEMTIME st; GetLocalTime(&st);
        int n = snprintf(h, sizeof h, "\r\n=== %04u-%02u-%02u %02u:%02u:%02u  HomeRun Player " "%ls" " — %s\r\n",
                         st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, APP_VER, Ac4U8(cmd, c8, sizeof c8));
        DWORD w; if (n > 0) WriteFile(lg, h, (DWORD)(n < (int)sizeof h ? n : (int)sizeof h - 1), &w, NULL);
    }
    STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = nul; si.hStdOutput = wr; si.hStdError = lg != INVALID_HANDLE_VALUE ? lg : nul;
    PROCESS_INFORMATION pi;
    BOOL ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, g_acDir, &si, &pi);
    CloseHandle(wr);
    if (lg != INVALID_HANDLE_VALUE) CloseHandle(lg);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (!ok) {
        DWORD e = GetLastError(); char c8[2400];
        Ac4Log("ÉCHEC du lancement de ffmpeg (CreateProcess, erreur %lu) : %s", e, Ac4U8(cmd, c8, sizeof c8));
        if (r) { wchar_t t[64]; swprintf(t, 64, L"CreateProcess %lu", e);
          swprintf(r->err, 400, TR(L"Son AC-4 : ffmpeg n'a pas pu démarrer (%ls)"), t); }
        CloseHandle(rd); return NULL;
    }
    { char c8[2400]; Ac4Log("ffmpeg lancé, pid %lu : %s", pi.dwProcessId, Ac4U8(cmd, c8, sizeof c8)); }
    if (g_acJob) AssignProcessToJobObject(g_acJob, pi.hProcess);
    if (r) { WIN32_FILE_ATTRIBUTE_DATA fa; if (GetFileAttributesExW(g_acFfLog, GetFileExInfoStandard, &fa)) r->ffPos = ((long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow; }
    CloseHandle(pi.hThread);
    if (!r) { *proc = pi.hProcess; return rd; }
    EnterCriticalSection(&g_acCs);
    if (gen != r->gen) {                               /* ne pas toucher à celui de la nouvelle chaîne */
        LeaveCriticalSection(&g_acCs);
        Ac4Log("  ffmpeg lancé trop tard (chaîne changée) : arrêté");
        TerminateProcess(pi.hProcess, 0); CloseHandle(pi.hProcess); CloseHandle(rd);
        return NULL;
    }
    if (r->proc) { TerminateProcess(r->proc, 0); CloseHandle(r->proc); }
    r->proc = pi.hProcess;
    LeaveCriticalSection(&g_acCs);
    return rd;
}

/* « ; N erreur(s) de ffmpeg, la dernière : … » depuis le dernier appel, sinon "". */
static const char *Ac4FfNews(Ac4Relay *r, char *o, size_t cap)
{
    o[0] = 0;
    HANDLE f = CreateFileW(g_acFfLog, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return o;
    LARGE_INTEGER sz, at; GetFileSizeEx(f, &sz);
    EnterCriticalSection(&g_acCs);
    at.QuadPart = r->ffPos > sz.QuadPart - 65536 ? r->ffPos : sz.QuadPart - 65536;
    r->ffPos = sz.QuadPart;
    LeaveCriticalSection(&g_acCs);
    if (at.QuadPart > sz.QuadPart) at.QuadPart = sz.QuadPart;
    DWORD rd = 0; char *b = (char *)malloc(65537);
    SetFilePointerEx(f, at, NULL, FILE_BEGIN);
    if (b && ReadFile(f, b, (DWORD)(sz.QuadPart - at.QuadPart), &rd, NULL)) {
        b[rd] = 0;
        int n = 0; const char *last = NULL;
        for (char *l = b; *l; ) {
            size_t k = strcspn(l, "\r\n"); char c = l[k]; l[k] = 0;
            if (strncmp(l, "===", 3) && (strstr(l, "[error]") || strstr(l, "[fatal]") || strstr(l, "corrupt"))) { n++; last = l; }
            l += k + (c != 0);
        }
        if (n) snprintf(o, cap, " ; %d erreur(s) de ffmpeg, la dernière : %.200s", n, last);
    }
    free(b); CloseHandle(f);
    return o;
}

/* Premiers octets reçus : langues de la chaîne, lues dans le journal de ffmpeg.  0 : la piste demandée n'existe plus. */
static int Ac4Learn(Ac4Relay *r, const char *src)
{
    HANDLE f = CreateFileW(g_acFfLog, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 1;
    LARGE_INTEGER sz, at; GetFileSizeEx(f, &sz);
    at.QuadPart = sz.QuadPart > 65536 ? sz.QuadPart - 65536 : 0;
    SetFilePointerEx(f, at, NULL, FILE_BEGIN);
    char *b = (char *)malloc(65537); DWORD rd = 0; AcLangs l; l.n = 0;
    if (b && ReadFile(f, b, 65536, &rd, NULL)) { b[rd] = 0; AlParse(b, src, &l); }
    free(b); CloseHandle(f);
    if (!l.n) return 1;
    EnterCriticalSection(&g_acCs); AlPut(src, &l); LeaveCriticalSection(&g_acCs);
    char s[64] = ""; size_t k = 0;
    for (int i = 0; i < l.n; i++) k += (size_t)snprintf(s + k, sizeof s - k, "%s%s", i ? ", " : "", l.code[i]);
    int tr = r->track;
    Ac4Log("  langues : %s ; convertie : %s", s, tr < 0 ? "toutes" : tr < l.n ? l.code[tr] : "piste absente, relance");
    return tr < l.n;
}

/* Réception du tuner HDHomeRun qui lit cette chaîne (http://<tuner>:5004/auto/v<n°> → status.json), sinon "". */
static const char *Ac4Tuner(const char *src, char *o, size_t cap)
{
    char host[200], num[32]; wchar_t url[260], err[256] = L"";
    o[0] = 0;
    if (sscanf(src, "http://%199[^/:]", host) != 1) return o;
    const char *v = strstr(src, "/v");
    if (!v || sscanf(v, "/v%31[0-9.]", num) != 1 || (!strstr(src, "/auto/v") && !strstr(src, "/tuner"))) return o;
    swprintf(url, 260, L"http://%hs/status.json", host);
    size_t len = 0; char *b = ReadHttp(url, &len, err);
    if (!b) { snprintf(o, cap, "tuner muet"); return o; }
    JV j; const char *ok = JVal(b, &j, 0);
    size_t n = 0;
    for (int pass = 0; ok && j.t == J_ARR && pass < 2 && !n; pass++)         /* le tuner de cette chaîne, sinon tous ceux qui servent */
        for (int i = 0; i < j.cnt && n < cap; i++) {
            const char *vn = JGetS(&j.v[i], "VctNumber"), *rs = JGetS(&j.v[i], "Resource");
            if (!vn || (!pass && strcmp(vn, num))) continue;
            int k = snprintf(o + n, cap - n, "%s%s (%s) : signal %.0f %%, qualité %.0f %%, symboles %.0f %%", n ? " ; " : "", rs ? rs : "tuner", vn,
                JGetN(&j.v[i], "SignalStrengthPercent"), JGetN(&j.v[i], "SignalQualityPercent"), JGetN(&j.v[i], "SymbolQualityPercent"));
            if (k > 0) n += (size_t)k;
        }
    JFree(&j); free(b);
    return o;
}

static DWORD WINAPI Ac4Why(LPVOID pv)
{
    Ac4Relay *r = (Ac4Relay *)pv;
    char src[1024], a[700], b[400];
    EnterCriticalSection(&g_acCs); memcpy(src, r->src, sizeof src); LeaveCriticalSection(&g_acCs);
    Ac4Tuner(src, a, sizeof a); Ac4FfNews(r, b, sizeof b);
    if (a[0] || b[0]) Ac4Log("    à ce moment-là : %s%s", a, a[0] ? b : b + 3);
    return 0;
}

static void Ac4Say(const char *s) { Ac4Log("  ! %s", s); }

/* Temps de processeur pris par un programme (ms). */
static ULONGLONG Ac4Cpu(HANDLE p)
{
    FILETIME c, e, k, u;
    if (!p || !GetProcessTimes(p, &c, &e, &k, &u)) return 0;
    return ((((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime)) / 10000;
}

/* Sons que libVLC a reçus trop tard et jetés : l'autre cause possible d'une coupure (TMR_ACLOST). */
static int g_acLost;
static void Ac4Lost(void)
{
    if (!g_acOn || g_engine || g_vlcState != 1 || !g_mp) return;
    libvlc_media_t *m = p_libvlc_media_player_get_media(g_mp);
    if (!m) return;
    libvlc_media_stats_t s; memset(&s, 0, sizeof s);
    if (p_libvlc_media_get_stats(m, &s)) {
        if (s.lost_abuffers > g_acLost) Ac4Log("  ! libVLC a jeté %d morceau(x) de son arrivé(s) trop tard", s.lost_abuffers - g_acLost);
        g_acLost = s.lost_abuffers;
    }
    p_libvlc_media_release(m);
}

/* Une connexion de libVLC : « GET /ac4/<gen> » (ac4pip : PIP), puis le flux converti jusqu'à la fin ou au zapping. */
static DWORD WINAPI Ac4Client(LPVOID pv)
{
    SOCKET s = (SOCKET)(UINT_PTR)pv;
    char req[1024]; int n = 0, k0;
    while (n < (int)sizeof req - 1 && (k0 = recv(s, req + n, (int)sizeof req - 1 - n, 0)) > 0) {
        n += k0; req[n] = 0;
        if (strstr(req, "\r\n\r\n")) break;
    }
    req[n] = 0;
    long gen = -1;
    Ac4Relay *r = &g_acR[!strncmp(req, "GET /ac4pip/", 12)];
    { char l1[200]; int i = 0; while (req[i] && req[i] != '\r' && req[i] != '\n' && i < 199) { l1[i] = req[i]; i++; } l1[i] = 0;
      Ac4Log("connexion de libVLC : « %s » (génération attendue %ld)", l1, r->gen); }
    if (sscanf(req, "GET /%*[a-z0-9]/%ld", &gen) != 1 || gen != r->gen) {
        Ac4Log("  → 404 (ancienne génération ou requête inconnue)");
        static const char nf[] = "HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n";
        send(s, nf, (int)sizeof nf - 1, 0); closesocket(s); return 0;
    }
    char src[1024];
    EnterCriticalSection(&g_acCs); memcpy(src, r->src, sizeof src); LeaveCriticalSection(&g_acCs);
    Ac4Log("  source : %s", src);
    HANDLE out = Ac4SpawnEx(src, r, gen, NULL);
    if (!out) {
        Ac4Log("  → 503 (ffmpeg non lancé)");
        static const char er[] = "HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n";
        send(s, er, (int)sizeof er - 1, 0); closesocket(s); return 0;
    }
    static const char ok[] = "HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\nCache-Control: no-cache\r\n\r\n";
    ULONGLONG t0 = GetTickCount64(), total = 0, lastLog = t0;
    const char *why = "réponse 200 non envoyée à libVLC";
    HANDLE proc = NULL;
    EnterCriticalSection(&g_acCs);
    if (r->proc) DuplicateHandle(GetCurrentProcess(), r->proc, GetCurrentProcess(), &proc, 0, FALSE, DUPLICATE_SAME_ACCESS);
    LeaveCriticalSection(&g_acCs);
    if (send(s, ok, (int)sizeof ok - 1, 0) > 0) {
        char *buf = (char *)malloc(188 * 1024);
        DWORD rd;
        TsWatch *w = (TsWatch *)malloc(sizeof *w);
        ULONGLONG cpu = Ac4Cpu(proc);
        if (w) TwInit(w, 0, 1, Ac4Say);
        why = "fin de la sortie de ffmpeg (ffmpeg arrêté)";
        for (;;) {
            if (!buf) { why = "mémoire insuffisante"; break; }
            if (gen != r->gen) { why = "zapping (nouvelle génération)"; break; }
            ULONGLONG r0 = GetTickCount64(), r1;
            if (!ReadFile(out, buf, 188 * 1024, &rd, NULL) || !rd) break;
            r1 = GetTickCount64();
            if (w && TwFeed(w, buf, rd, (long long)r1, total ? (long long)(r1 - r0) : 0) && (!r->whyAt || r1 - r->whyAt >= 10000)) {
                r->whyAt = r1;                           /* cause : 10 s au moins entre deux recherches */
                HANDLE t = CreateThread(NULL, 0, Ac4Why, r, 0, NULL); if (t) CloseHandle(t);
            }
            if (!total) {
                Ac4Log("  premiers octets de ffmpeg après %llu ms", GetTickCount64() - t0);
                if (!Ac4Learn(r, src)) { why = "piste son absente"; break; }      /* la chaîne a changé de pistes */
            }
            total += rd;
            DWORD k = 0;
            while (k < rd) { int sn = send(s, buf + k, (int)(rd - k), 0); if (sn <= 0) break; k += (DWORD)sn; }
            if (k < rd) { why = "libVLC a fermé la connexion"; break; }
            if (GetTickCount64() - lastLog >= 30000) {
                ULONGLONG now = GetTickCount64(), c = Ac4Cpu(proc); char sm[300], fn[400];
                Ac4Log("  …%s %llu Ko relayés en %llu s ; %s ; processeur pour la conversion : %llu %% d'un cœur%s", r->label, total / 1024, (now - t0) / 1000,
                       w ? TwSummary(w, (long long)now, sm, sizeof sm) : "", c >= cpu ? (c - cpu) * 100 / (now - lastLog) : 0, Ac4FfNews(r, fn, sizeof fn));
                lastLog = now; cpu = c;
            }
        }
        free(buf); free(w);
    }
    CloseHandle(out);
    int mine = gen == r->gen;
    if (!mine && !strncmp(why, "fin de la sortie", 16)) why = "zapping (ffmpeg arrêté par l'appli)";
    if (mine) Ac4Kill(r);
    DWORD code = (DWORD)-1;
    if (proc) { WaitForSingleObject(proc, 2000); GetExitCodeProcess(proc, &code); CloseHandle(proc); }
    Ac4Log("  relais terminé : %s ; %llu Ko en %llu s ; code de sortie de ffmpeg %ld", why, total / 1024,
           (GetTickCount64() - t0) / 1000, (long)code);
    if (mine && !strncmp(why, "fin de la sortie", 16)) {          /* ffmpeg s'est arrêté tout seul : cause pour l'écran */
        wchar_t e[300]; Ac4LastFfError(e, 300);
        if (!e[0]) swprintf(e, 300, L"code %ld", (long)code);
        else if (code != (DWORD)-1 && code != 0) { size_t l = wcslen(e); swprintf(e + l, 300 - l, L" (code %ld)", (long)code); }
        swprintf(r->err, 400, TR(L"Son AC-4 : ffmpeg s'est arrêté — %ls"), e);
        char e8[900]; Ac4Log("  erreur affichée : %s", Ac4U8(r->err, e8, sizeof e8));
    }
    closesocket(s);
    return 0;
}

static DWORD WINAPI Ac4Server(LPVOID pv)
{
    (void)pv;
    for (;;) {
        SOCKET c = accept(g_acLsn, NULL, NULL);
        if (c == INVALID_SOCKET) break;
        HANDLE t = CreateThread(NULL, 0, Ac4Client, (LPVOID)(UINT_PTR)c, 0, NULL);
        if (t) CloseHandle(t); else closesocket(c);
    }
    return 0;
}

/* Démarre le serveur local au premier besoin ; 0 si impossible. */
static int Ac4ServerUp(void)
{
    if (g_acLsn != INVALID_SOCKET) return 1;
    WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd);
    SOCKET l = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (l == INVALID_SOCKET) return 0;
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = 0;
    int al = sizeof a;
    if (bind(l, (struct sockaddr *)&a, sizeof a) || listen(l, 4) || getsockname(l, (struct sockaddr *)&a, &al)) {
        closesocket(l); return 0;
    }
    g_acPort = ntohs(a.sin_port);
    g_acLsn = l;
    HANDLE t = CreateThread(NULL, 0, Ac4Server, NULL, 0, NULL);
    if (t) CloseHandle(t);
    return 1;
}

/* Cette chaîne passe-t-elle par le relais ?  Si oui, out reçoit l'adresse locale à donner à libVLC. */
static int Ac4PlayUrl(Ac4Relay *r, const Channel *c, char *out, size_t cap)
{
    if (!C.ac4 || g_engine || !Ac4Installed() || !Ac4Known(c->key) || !Ac4ServerUp()) { Ac4StopR(r); return 0; }
    EnterCriticalSection(&g_acCs); snprintf(r->src, sizeof r->src, "%s", c->url); LeaveCriticalSection(&g_acCs);
    r->track = Ac4PickTrack(c->url);
    long gen = InterlockedIncrement(&r->gen);
    Ac4Kill(r);
    r->on = 1;
    r->err[0] = 0;
    snprintf(out, cap, "http://127.0.0.1:%d/%s/%ld", g_acPort, r->path, gen);
    { char n8[300]; Ac4Log("relais%s pour « %s » (%s) : génération %ld, %s", r->label, Ac4U8(c->name, n8, sizeof n8), c->url, gen, out); }
    return 1;
}

/* ------------------------------------------------------------------ */
/* Détection : image sans aucune piste son que VLC sait décoder        */
/* ------------------------------------------------------------------ */
static int Ac4AudioCodecOk(uint32_t f)
{
    static const char *ok[] = { "mp4a", "a52 ", "eac3", "mpga", "mp3 ", "mp2 ", "lpcm", "araw", "dts ", "opus",
                                "vorb", "flac", "alac", "mlp ", "trhd", "s16l", "s16b", "f32l", "ADTS", "LATM", "LOAS" };
    char s[5]; memcpy(s, &f, 4); s[4] = 0;
    for (int i = 0; i < (int)(sizeof ok / sizeof ok[0]); i++) if (!memcmp(s, ok[i], 4)) return 1;
    return 0;
}

/* Le lecteur mp a une image et aucune piste son lisible : la chaîne c est notée AC-4 (1). */
static int Ac4Detect(libvlc_media_player_t *mp, const Channel *c)
{
    libvlc_media_t *m = p_libvlc_media_player_get_media(mp);
    if (!m) return 0;
    libvlc_media_track_t **tr = NULL;
    unsigned n = p_libvlc_media_tracks_get(m, &tr);
    int video = 0, audioOk = 0;
    char seen[600] = ""; size_t sl = 0;
    for (unsigned i = 0; i < n; i++) {
        if (tr[i]->i_type == 1) video++;
        else if (tr[i]->i_type == 0 && Ac4AudioCodecOk(tr[i]->i_codec)) audioOk++;
        char fc[5]; memcpy(fc, &tr[i]->i_codec, 4); fc[4] = 0;
        for (int k = 0; k < 4; k++) if ((unsigned char)fc[k] < 32 || (unsigned char)fc[k] > 126) fc[k] = '?';
        if (sl < sizeof seen - 40) sl += (size_t)snprintf(seen + sl, sizeof seen - sl, "%s%s:%s%s%s", i ? ", " : "",
                                   tr[i]->i_type == 0 ? "audio" : tr[i]->i_type == 1 ? "vidéo" : tr[i]->i_type == 2 ? "texte" : "?", fc,
                                   tr[i]->psz_language ? "/" : "", tr[i]->psz_language ? tr[i]->psz_language : "");
    }
    { char n8[300]; Ac4Log("pistes de « %s » : %s → %s", Ac4U8(c->name, n8, sizeof n8), n ? seen : "(aucune)",
                          !video ? "pas d'image, rien à faire" : audioOk ? "son lisible par VLC" : "AUCUN son lisible : chaîne notée AC-4"); }
    if (tr) p_libvlc_media_tracks_release(tr, n);
    p_libvlc_media_release(m);
    if (!video || audioOk) return 0;
    Ac4Remember(c->key);
    return 1;
}

/* Option désactivée ou ffmpeg absent : comment avoir le son. */
static void Ac4Unplayable(void)
{
        wcsncpy(g_flash, TR(L"Son AC-4 (ATSC 3.0) illisible par VLC : voir ⚙ Paramètres › Moteur"), 95);
        g_flash[95] = 0;
        g_flashUntil = GetTickCount() + 8000;
        SetTimer(g_main, TMR_FLASH, 8100, NULL);
        UpdateStatus(); ShowHud();
}

/* Appelée quelques secondes après le début de la lecture d'une chaîne (TMR_AC4). */
static void Ac4Check(void)
{
    KillTimer(g_main, TMR_AC4);
    if (g_acOn || g_fileMode || g_engine || g_vlcState != 1 || !g_playing || g_cur < 0 || g_cur >= g_nch) return;
    if (!Ac4Detect(g_mp, &g_ch[g_cur])) return;
    if (C.ac4 && Ac4Installed()) { Flash(TR(L"Son AC-4 : conversion par ffmpeg…")); g_tsWhy = "son AC-4 détecté : relais ffmpeg"; RequestPlayCur(); }
    else Ac4Unplayable();
}

static void PipRequest(int stop);            /* pip.h */
/* PIP : quelques secondes après son image (TMR_PIPAC4) et quand on lui donne le son.  Son AC-4 : relu par le relais. */
static void PipAc4(void)
{
    KillTimer(g_main, TMR_PIPAC4);
    if (g_acR[1].on || g_engine || !g_mp2 || !g_pipOn || !g_pipPlaying || g_pipCh < 0 || g_pipCh >= g_nch) return;
    const Channel *c = &g_ch[g_pipCh];
    if (!Ac4Known(c->key) && !Ac4Detect(g_mp2, c)) return;
    if (!PipHasSound()) return;              /* pas écouté : rien à convertir */
    if (C.ac4 && Ac4Installed()) { Flash(TR(L"Son AC-4 : conversion par ffmpeg…")); PipRequest(0); }
    else Ac4Unplayable();
}

static void Ac4SettingsInfo(void);

/* ffmpeg absent, ou bouton des paramètres : où le prendre et où le mettre.  La page s'ouvre dans le
   navigateur ; l'appli n'installe rien elle-même. */
static void Ac4GetFfmpeg(void)
{
    wchar_t m[1200];
    Ac4Installed();                          /* g_acDir à jour */
    swprintf(m, 1200, TR(L"ffmpeg est fourni dans le zip de HomeRun Player, dans le dossier ffmpeg-ac4-3, à garder à côté de HomeRunPlayer.exe.\n\nPour le prendre à part :\n1. téléchargez ffmpeg-ac4-win64.zip sur la page qui va s'ouvrir ;\n2. extrayez son contenu dans ce dossier :\n%ls\n3. revenez ici et cochez la case.\n\nOuvrir la page ?"), g_acDir);
    if (MessageBoxW(g_set ? g_set : g_main, m, APP_NAME, MB_OKCANCEL | MB_ICONINFORMATION) == IDOK)
        ShellExecuteW(g_set ? g_set : g_main, L"open", AC4_PAGE, NULL, NULL, SW_SHOWNORMAL);
}

/* Prépare le dossier et le « job » (ffmpeg arrêté avec l'appli). */
static void Ac4Init(void)
{
    InitializeCriticalSection(&g_acCs);
    InitializeCriticalSection(&g_acLogCs);
    { wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t);
      swprintf(g_acLog, MAX_PATH, L"%lsHomeRunPlayer-ac4.log", t);
      swprintf(g_acFfLog, MAX_PATH, L"%lsHomeRunPlayer-ffmpeg.log", t);
      /* journaux bornés : au-delà de 4 Mo, on repart de zéro (l'ancien est gardé en .old) */
      for (int i = 0; i < 2; i++) {
          const wchar_t *p = i ? g_acFfLog : g_acLog;
          WIN32_FILE_ATTRIBUTE_DATA fa;
          if (GetFileAttributesExW(p, GetFileExInfoStandard, &fa) && (fa.nFileSizeHigh || fa.nFileSizeLow > (4u << 20))) {
              wchar_t o[MAX_PATH + 8]; swprintf(o, MAX_PATH + 8, L"%ls.old", p); MoveFileExW(p, o, MOVEFILE_REPLACE_EXISTING);
          }
      } }
    Ac4Installed();                          /* g_acDir */
    { char d8[600]; wchar_t fe[MAX_PATH]; swprintf(fe, MAX_PATH, L"%ls\\ffmpeg.exe", g_acDir);
      WIN32_FILE_ATTRIBUTE_DATA fa; int has = GetFileAttributesExW(fe, GetFileExInfoStandard, &fa);
      Ac4Log("=== HomeRun Player %ls — option son AC-4 %s ; ffmpeg %s (%s, %lu octets)", APP_VER, C.ac4 ? "ACTIVÉE" : "désactivée",
             has ? "présent" : "ABSENT", Ac4U8(fe, d8, sizeof d8), has ? fa.nFileSizeLow : 0ul); }
    g_acJob = CreateJobObjectW(NULL, NULL);
    if (g_acJob) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li; memset(&li, 0, sizeof li);
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(g_acJob, JobObjectExtendedLimitInformation, &li, sizeof li);
    }
}

static void Ac4Shutdown(void)
{
    for (int i = 0; i < 2; i++) { InterlockedIncrement(&g_acR[i].gen); Ac4Kill(&g_acR[i]); }
    if (g_acLsn != INVALID_SOCKET) { closesocket(g_acLsn); g_acLsn = INVALID_SOCKET; }
}

/* État de l'option dans ⚙ Paramètres › Moteur. */
static void Ac4SettingsInfo(void)
{
    if (!g_set || !U.ac4Chk) return;
    int inst = Ac4Installed();
    Button_SetCheck(U.ac4Chk, C.ac4 && inst ? BST_CHECKED : BST_UNCHECKED);
    SetWindowTextW(U.ac4Info, inst
        ? TR(L"ffmpeg AC-4 installé. Une chaîne dont VLC ne lit pas le son passe par ffmpeg, qui convertit le son en AC-3.")
        : TR(L"VLC ne décode pas le son AC-4 des chaînes ATSC 3.0 (muettes). ffmpeg (librempeg, licence AGPL) convertit ce son en AC-3. Il est fourni dans le zip de HomeRun Player, mais absent ici."));
}
