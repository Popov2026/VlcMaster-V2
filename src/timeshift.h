/*
 * timeshift.h — pause en différé (option « Pause en différé », moteur VLC).
 *
 * Avec l'option, l'image principale ne lit plus le tuner directement mais
 * http://127.0.0.1:<port>/live/<clé>/<n>, servi par ce module.  Pour chaque
 * connexion de libVLC :
 *   - un thread (TsWriter) lit le flux du tuner sans jamais s'arrêter et l'écrit
 *     dans des segments temporaires de 32 Mo (%TEMP%\HomeRunPlayer-timeshift) ;
 *   - le thread de la connexion (TsConn) renvoie ces segments à libVLC à son
 *     rythme et efface chaque segment dès qu'il est lu.
 * En pause, libVLC ne lit plus : le tuner continue d'être mis en mémoire et, à la
 * reprise, l'émission repart exactement là où elle s'était arrêtée — en différé.
 *
 * Le retard sur le direct est la somme des durées de pause.  Il s'affiche dans
 * une pastille en haut à droite de l'image et dans la barre d'état ; il est
 * limité à 30 min (la lecture reprend alors toute seule).  Retour au direct :
 * touche D, clic sur la pastille, menu du clic droit, ou changement de chaîne.
 *
 * Disque : seulement ce qui n'a pas encore été regardé (≈ différé × débit, soit
 * 1 à 4 Go pour 30 min selon la chaîne).  Les segments sont effacés au fur et à
 * mesure, au retour au direct, au changement de chaîne et à la fermeture ; ceux
 * d'une session interrompue (plantage) sont effacés au démarrage suivant.
 *
 * Chaîne en cours d'enregistrement (record.h) : l'image ne prend pas un second tuner, elle lit le
 * fichier de l'enregistrement au fur et à mesure qu'il s'écrit (même sans l'option, la pause garde alors
 * le différé, puisque tout est dans le fichier).  Si l'enregistrement s'arrête pendant qu'on regarde, la
 * connexion passe toute seule au tuner (copie dans les segments, comme ci-dessus).  Moteurs VLC et MPC.
 *
 * Journal : %TEMP%\HomeRunPlayer-timeshift.log (connexions, pauses, fin du flux du tuner, nouvelle
 * lecture et sa cause) ; quand le différé est perdu, la ligne « DIFFÉRÉ PERDU » dit pourquoi.
 *
 * Inclus par vlcmaster.c après mpc.h.
 */
#include <winsock2.h>

#define TS_SEG       (32LL * 1024 * 1024)        /* taille d'un segment temporaire */
#ifndef TS_MAXDELAY                               /* (redéfinissable pour les tests) */
#define TS_MAXDELAY  (30ULL * 60 * 1000)          /* différé maximal (ms) */
#endif
#define TS_MAXBYTES  (8LL * 1024 * 1024 * 1024)   /* garde-fou disque (non lu) */
#define TS_BUF       (256 * 1024)

typedef struct {
    char url[1024];                 /* flux du tuner */
    wchar_t base[MAX_PATH];         /* préfixe des fichiers de segments */
    CRITICAL_SECTION cs;
    HANDLE ev;                      /* « nouvelles données » */
    volatile LONG stop;
    HINTERNET volatile hreq;        /* requête du tuner (fermée pour interrompre) */
    int wseg, wdone;                /* segment en cours d'écriture ; flux du tuner terminé */
    volatile LONGLONG written, sent;
    wchar_t recPath[MAX_PATH];      /* lecture depuis un enregistrement en cours (vide sinon) */
    int recIdx; long long recStart;
    volatile LONG recNoWait;        /* le writer n'attend plus la fin de l'enregistrement */
} TsSess;

static SOCKET   g_tsLs = INVALID_SOCKET;
static int      g_tsPort, g_tsReady, g_tsFailed;
static unsigned g_tsKey;
static CRITICAL_SECTION g_tsCs;
static char     g_tsUrl[1024];
static volatile LONG g_tsGen, g_tsSessN;
static wchar_t  g_tsDir[MAX_PATH];
static wchar_t  g_tsRecPath[MAX_PATH];      /* enregistrement de la chaîne demandée (vide sinon) */
static int      g_tsRecIdx; static long long g_tsRecStart;

/* record.h : enregistrement en cours de cette adresse (−1 sinon) ; toujours en cours ? */
static int RecTapFind(const char *url, wchar_t *path, long long *start);
static int RecTapAlive(int i, long long start);
static int RecConvTap(const char *url);              /* … avec le son AC-4 converti */

/* état côté interface (thread principal) */
static int       g_tsOn;                    /* l'image principale lit via le différé */
static ULONGLONG g_tsBase, g_tsPauseAt;     /* différé cumulé ; début de la pause en cours (0 = pas en pause) */
static HWND      g_tsBadge;
static HFONT     g_tsFont; static UINT g_tsFontDpi;
static wchar_t   g_tsBadgeTxt[96];

static void RequestPlayCur(void);

/* ------------------------------------------------------------------ */
/* Journal du différé                                                  */
/* ------------------------------------------------------------------ */
static SRWLOCK     g_tsLogLock = SRWLOCK_INIT;
static const char *g_tsWhy;                 /* cause de la prochaine nouvelle lecture (TsPlayUrl) */

static void TsLog(const char *fmt, ...)
{
    static wchar_t path[MAX_PATH];
    char line[1200]; SYSTEMTIME st; GetLocalTime(&st);
    int n = snprintf(line, sizeof line, "%04u-%02u-%02u %02u:%02u:%02u.%03u  ", st.wYear, st.wMonth, st.wDay,
                     st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt);
    int k = vsnprintf(line + n, sizeof line - (size_t)n - 3, fmt, ap);
    va_end(ap);
    if (k < 0) k = 0;
    n += k; if (n > (int)sizeof line - 3) n = (int)sizeof line - 3;
    line[n++] = '\r'; line[n++] = '\n';
    AcquireSRWLockExclusive(&g_tsLogLock);
    if (!path[0]) {                                     /* premier appel : l'ancien journal trop gros devient .old */
        wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
        swprintf(path, MAX_PATH, L"%lsHomeRunPlayer-timeshift.log", tmp);
        WIN32_FILE_ATTRIBUTE_DATA fa;
        if (GetFileAttributesExW(path, GetFileExInfoStandard, &fa) && (fa.nFileSizeHigh || fa.nFileSizeLow > 2u * 1024 * 1024)) {
            wchar_t old[MAX_PATH]; swprintf(old, MAX_PATH, L"%ls.old", path);
            MoveFileExW(path, old, MOVEFILE_REPLACE_EXISTING);
        }
    }
    HANDLE f = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, line, (DWORD)n, &w, NULL); CloseHandle(f); }
    ReleaseSRWLockExclusive(&g_tsLogLock);
}

static double TsMo(LONGLONG b) { return (double)b / (1024.0 * 1024.0); }

static void TsSegPath(const TsSess *s, int i, wchar_t *o) { swprintf(o, MAX_PATH, L"%ls-%d.ts", s->base, i); }

/* ------------------------------------------------------------------ */
/* Threads : tuner -> segments -> libVLC                               */
/* ------------------------------------------------------------------ */
static DWORD WINAPI TsWriter(LPVOID pv)
{
    TsSess *s = (TsSess *)pv;
    BYTE *buf = (BYTE *)malloc(TS_BUF);
    HINTERNET net = InternetOpenW(L"HomeRunPlayer/" APP_VER, INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    HANDLE f = INVALID_HANDLE_VALUE;
    LONGLONG segBytes = 0;
    /* Lecture depuis un enregistrement : le tuner n'est pris qu'à la fin de celui-ci (les segments
       recueillent alors la suite pendant que la lecture finit le fichier). */
    while (s->recPath[0] && !s->recNoWait && !s->stop && RecTapAlive(s->recIdx, s->recStart)) Sleep(200);
    if (s->recPath[0] && !s->stop) TsLog("tuner : copie dans les segments (fin de l'enregistrement)");
    if (buf && net && !s->stop) {
        DWORD to = 6000;  InternetSetOptionW(net, INTERNET_OPTION_CONNECT_TIMEOUT, &to, sizeof to);
        to = 15000;       InternetSetOptionW(net, INTERNET_OPTION_RECEIVE_TIMEOUT, &to, sizeof to);
        wchar_t wurl[1024]; Utf8ToW(s->url, wurl, 1024);
        HINTERNET q = InternetOpenUrlW(net, wurl, NULL, 0, INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_UI, 0);
        if (q) {
            DWORD code = 0, cl = sizeof code;
            HttpQueryInfoW(q, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code, &cl, NULL);
            if (code && code != 200) { TsLog("tuner : réponse HTTP %lu, pas de flux", code); InternetCloseHandle(q); q = NULL; }
        } else TsLog("tuner : connexion impossible (erreur %lu)", GetLastError());
        if (q) {
            InterlockedExchangePointer((PVOID volatile *)&s->hreq, q);
            DWORD n = 0; BOOL rok;
            const char *why = "arrêt demandé";
            while (!s->stop) {
                rok = InternetReadFile(q, buf, TS_BUF, &n);
                if (!rok || !n) { why = !rok ? "erreur de lecture du tuner" : "le tuner a fermé le flux"; if (!rok && !s->stop) TsLog("tuner : erreur %lu", GetLastError()); break; }
                if (s->written - s->sent > TS_MAXBYTES) {                   /* garde-fou : on jette */
                    static ULONGLONG warned; if (GetTickCount64() - warned > 60000) { warned = GetTickCount64(); TsLog("garde-fou disque : données du tuner jetées"); }
                    continue;
                }
                if (f == INVALID_HANDLE_VALUE) {
                    wchar_t p[MAX_PATH]; TsSegPath(s, s->wseg, p);
                    f = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_NOT_CONTENT_INDEXED, NULL);
                    if (f == INVALID_HANDLE_VALUE) { why = "segment impossible à créer"; TsLog("segment %d : création impossible (erreur %lu)", s->wseg, GetLastError()); break; }
                    segBytes = 0;
                }
                DWORD wr = 0;
                if (!WriteFile(f, buf, n, &wr, NULL) || wr != n) { why = "écriture impossible (disque plein ?)"; TsLog("segment %d : écriture impossible (erreur %lu)", s->wseg, GetLastError()); break; }
                segBytes += n;
                EnterCriticalSection(&s->cs);
                s->written += n;
                if (segBytes >= TS_SEG) { CloseHandle(f); f = INVALID_HANDLE_VALUE; s->wseg++; }
                LeaveCriticalSection(&s->cs);
                SetEvent(s->ev);
            }
            if (s->stop) why = "arrêt demandé";
            TsLog("copie du tuner terminée : %s (%.1f Mo reçus, %.1f Mo envoyés à libVLC)", why, TsMo(s->written), TsMo(s->sent));
            HINTERNET q2 = (HINTERNET)InterlockedExchangePointer((PVOID volatile *)&s->hreq, NULL);
            if (q2) InternetCloseHandle(q2);
        }
    }
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    EnterCriticalSection(&s->cs); s->wdone = 1; LeaveCriticalSection(&s->cs);
    SetEvent(s->ev);
    if (net) InternetCloseHandle(net);
    free(buf);
    return 0;
}

static int TsSendAll(SOCKET c, const char *p, int n)
{
    while (n > 0) { int k = send(c, p, n, 0); if (k <= 0) return 0; p += k; n -= k; }
    return 1;
}

static const char TS_HDR[] = "HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n";

/* Lecture depuis le fichier d'un enregistrement en cours, à partir de sa fin (le direct).
   Renvoie 1 quand l'enregistrement est fini et tout envoyé (la suite vient du tuner), 2 si le fichier
   n'a rien donné (en-tête pas encore envoyé : le tuner prend le relais), 0 pour fermer la connexion. */
static int TsFromRec(TsSess *s, SOCKET c, BYTE *buf, const char **why)
{
    HANDLE f = INVALID_HANDLE_VALUE;
    LARGE_INTEGER sz = { 0 };
    for (int i = 0; i < 200; i++) {                       /* fichier créé et premières données : 20 s au plus */
        if (f == INVALID_HANDLE_VALUE)
            f = CreateFileW(s->recPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                            OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        if (f != INVALID_HANDLE_VALUE && GetFileSizeEx(f, &sz) && sz.QuadPart >= 188 * 64) break;
        if (!RecTapAlive(s->recIdx, s->recStart)) break;
        Sleep(100);
    }
    if (f == INVALID_HANDLE_VALUE || sz.QuadPart < 188 * 64) {
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        TsLog("enregistrement : pas de données, le tuner prend le relais");
        return 2;
    }
    /* Départ ≈ 0,5 s avant la fin, sur un début de paquet TS (0x47 tous les 188 octets). */
    LONGLONG start = sz.QuadPart - 188LL * 4096;
    if (start < 0) start = 0;
    start -= start % 188;
    LARGE_INTEGER at; at.QuadPart = start;
    SetFilePointerEx(f, at, NULL, FILE_BEGIN);
    DWORD n = 0;
    if (ReadFile(f, buf, 188 * 3, &n, NULL) && n >= 188 * 3) {
        int k = 0;
        while (k < 188 && !(buf[k] == 0x47 && buf[k + 188] == 0x47 && buf[k + 376] == 0x47)) k++;
        if (k < 188) start += k;
    }
    at.QuadPart = start;
    SetFilePointerEx(f, at, NULL, FILE_BEGIN);
    TsLog("lecture depuis l'enregistrement en cours (un seul tuner) : départ à %.1f Mo sur %.1f Mo", TsMo(start), TsMo(sz.QuadPart));
    if (!TsSendAll(c, TS_HDR, (int)sizeof TS_HDR - 1)) { CloseHandle(f); *why = "libVLC a fermé la connexion"; return 0; }
    int ret = 0;
    LONGLONG sent = 0;
    for (;;) {
        n = 0;
        if (!ReadFile(f, buf, TS_BUF, &n, NULL)) { *why = "lecture de l'enregistrement impossible"; break; }
        if (n) {
            if (!TsSendAll(c, (const char *)buf, (int)n)) { *why = "libVLC a fermé la connexion"; break; }
            sent += n;
            continue;
        }
        if (RecTapAlive(s->recIdx, s->recStart)) { Sleep(40); continue; }
        if (ReadFile(f, buf, TS_BUF, &n, NULL) && n) {     /* dernières données écrites avant la fin */
            if (!TsSendAll(c, (const char *)buf, (int)n)) { *why = "libVLC a fermé la connexion"; break; }
            sent += n;
            continue;
        }
        TsLog("enregistrement terminé pendant la lecture (%.1f Mo envoyés) : la suite vient du tuner", TsMo(sent));
        ret = 1;
        break;
    }
    CloseHandle(f);
    return ret;
}

/* Une connexion de libVLC : lance la copie du tuner, puis envoie les segments dans l'ordre
   (ou lit d'abord l'enregistrement en cours de la chaîne). */
static DWORD WINAPI TsConn(LPVOID pv)
{
    SOCKET c = (SOCKET)(UINT_PTR)pv;
    char req[2048]; int got = 0;
    while (got < (int)sizeof req - 1) {                       /* en-tête HTTP jusqu'à la ligne vide */
        int k = recv(c, req + got, (int)sizeof req - 1 - got, 0);
        if (k <= 0) break;
        got += k; req[got] = 0;
        if (strstr(req, "\r\n\r\n")) break;
    }
    req[got] = 0;
    unsigned key = 0; long gen = -1;
    TsSess *s = NULL;
    if (sscanf(req, "GET /live/%x/%ld", &key, &gen) == 2) {
        EnterCriticalSection(&g_tsCs);
        if (key == g_tsKey && gen == g_tsGen && g_tsUrl[0] && (s = (TsSess *)calloc(1, sizeof *s))) {
            memcpy(s->url, g_tsUrl, sizeof s->url);
            memcpy(s->recPath, g_tsRecPath, sizeof s->recPath);
            s->recIdx = g_tsRecIdx; s->recStart = g_tsRecStart;
        }
        LeaveCriticalSection(&g_tsCs);
    }
    if (!s) {
        TsLog("connexion refusée (404) : « %.60s » (génération actuelle %ld)", req, (long)g_tsGen);
        static const char nf[] = "HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        TsSendAll(c, nf, (int)sizeof nf - 1);
        closesocket(c);
        return 0;
    }
    InitializeCriticalSection(&s->cs);
    s->ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    swprintf(s->base, MAX_PATH, L"%ls\\%lu-%ld", g_tsDir, GetCurrentProcessId(), InterlockedIncrement(&g_tsSessN));
    BYTE *buf = (BYTE *)malloc(TS_BUF);
    const char *why = "fin";
    int hdrSent = 0, ok = 0, rseg = 0;
    HANDLE wt = NULL, rf = INVALID_HANDLE_VALUE;
    wchar_t p[MAX_PATH];
    if (!buf) s->recPath[0] = 0;
    wt = CreateThread(NULL, 0, TsWriter, s, 0, NULL);     /* (attend la fin de l'enregistrement, s'il y en a un) */
    if (s->recPath[0]) {                                  /* chaîne en cours d'enregistrement : son fichier d'abord */
        int k = TsFromRec(s, c, buf, &why);
        if (k == 0) goto end;
        hdrSent = k == 1;
        InterlockedExchange(&s->recNoWait, 1);
    }

    /* Attend les premières données du tuner : sans elles (aucun tuner libre…), erreur 503. */
    for (int i = 0; wt && i < 200; i++) {
        EnterCriticalSection(&s->cs); LONGLONG w = s->written; int d = s->wdone; LeaveCriticalSection(&s->cs);
        if (w > 0) { ok = 1; break; }
        if (d) break;
        WaitForSingleObject(s->ev, 100);
    }
    TsLog("connexion de libVLC n°%ld (génération %ld) : %s", (long)g_tsSessN, gen, ok ? "flux du tuner reçu" : "pas de flux du tuner (503)");
    if (ok) {
        if (!hdrSent) ok = TsSendAll(c, TS_HDR, (int)sizeof TS_HDR - 1);
    } else if (!hdrSent) {
        static const char un[] = "HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        TsSendAll(c, un, (int)sizeof un - 1);
    }

    while (ok && buf) {
        if (rf == INVALID_HANDLE_VALUE) {
            TsSegPath(s, rseg, p);
            rf = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                             FILE_ATTRIBUTE_TEMPORARY, NULL);
            if (rf == INVALID_HANDLE_VALUE) {                  /* pas encore créé par le writer */
                EnterCriticalSection(&s->cs); int d = s->wdone; LeaveCriticalSection(&s->cs);
                if (d) { why = "flux du tuner terminé"; break; }
                WaitForSingleObject(s->ev, 200);
                continue;
            }
        }
        DWORD n = 0;
        if (!ReadFile(rf, buf, TS_BUF, &n, NULL)) { why = "lecture d'un segment impossible"; TsLog("segment %d : lecture impossible (erreur %lu)", rseg, GetLastError()); break; }
        if (n) {
            if (!TsSendAll(c, (const char *)buf, (int)n)) { why = "libVLC a fermé la connexion"; break; }     /* zapping, arrêt */
            InterlockedExchangeAdd64(&s->sent, (LONGLONG)n);
            continue;
        }
        EnterCriticalSection(&s->cs); int complete = rseg < s->wseg, d = s->wdone; LeaveCriticalSection(&s->cs);
        if (complete || d) {
            /* Le writer a fini ce segment : une dernière lecture récupère ce qui a pu arriver entre-temps. */
            if (ReadFile(rf, buf, TS_BUF, &n, NULL) && n) {
                if (!TsSendAll(c, (const char *)buf, (int)n)) { why = "libVLC a fermé la connexion"; break; }
                InterlockedExchangeAdd64(&s->sent, (LONGLONG)n);
                continue;
            }
            if (!complete) { why = "flux du tuner terminé, tout a été envoyé"; break; }
            CloseHandle(rf); rf = INVALID_HANDLE_VALUE;
            DeleteFileW(p);
            rseg++;
            TsLog("segment %d lu ; en attente : %.1f Mo", rseg - 1, TsMo(s->written - s->sent));
            continue;
        }
        WaitForSingleObject(s->ev, 300);
    }

end:
    TsLog("connexion de libVLC terminée : %s ; %.1f Mo non lus effacés", why, TsMo(s->written - s->sent));
    /* Fin : arrête la copie du tuner (libère le tuner), efface les segments restants. */
    InterlockedExchange(&s->stop, 1);
    HINTERNET q = (HINTERNET)InterlockedExchangePointer((PVOID volatile *)&s->hreq, NULL);
    if (q) InternetCloseHandle(q);
    if (wt) { WaitForSingleObject(wt, 20000); CloseHandle(wt); }
    if (rf != INVALID_HANDLE_VALUE) CloseHandle(rf);
    for (int i = rseg; i <= s->wseg; i++) { TsSegPath(s, i, p); DeleteFileW(p); }
    shutdown(c, SD_BOTH);
    closesocket(c);
    free(buf);
    CloseHandle(s->ev);
    DeleteCriticalSection(&s->cs);
    free(s);
    return 0;
}

static DWORD WINAPI TsAccept(LPVOID pv)
{
    (void)pv;
    for (;;) {
        SOCKET c = accept(g_tsLs, NULL, NULL);
        if (c == INVALID_SOCKET) { if (g_tsLs == INVALID_SOCKET || g_quitting) break; Sleep(50); continue; }
        HANDLE t = CreateThread(NULL, 0, TsConn, (LPVOID)(UINT_PTR)c, 0, NULL);
        if (t) CloseHandle(t); else closesocket(c);
    }
    return 0;
}

/* Efface les segments laissés par une session précédente (programme fermé brutalement). */
static void TsCleanOld(void)
{
    wchar_t pat[MAX_PATH]; swprintf(pat, MAX_PATH, L"%ls\\*.ts", g_tsDir);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        DWORD pid = (DWORD)wcstoul(fd.cFileName, NULL, 10);
        HANDLE ph = pid && pid != GetCurrentProcessId() ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
        DWORD code = 0;
        int alive = ph && GetExitCodeProcess(ph, &code) && code == STILL_ACTIVE;
        if (ph) CloseHandle(ph);
        if (!alive) { wchar_t f[MAX_PATH]; swprintf(f, MAX_PATH, L"%ls\\%ls", g_tsDir, fd.cFileName); DeleteFileW(f); }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

/* Démarre le petit serveur local (une fois).  Renvoie 0 si impossible. */
static int TsStart(void)
{
    if (g_tsReady) return 1;
    if (g_tsFailed) return 0;
    g_tsFailed = 1;
    WSADATA wd;
    if (WSAStartup(MAKEWORD(2, 2), &wd)) return 0;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return 0;
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = 0;
    int al = sizeof a;
    if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 8) || getsockname(s, (struct sockaddr *)&a, &al)) { closesocket(s); return 0; }
    g_tsPort = ntohs(a.sin_port);
    g_tsKey = (unsigned)(GetTickCount64() * 2654435761u) ^ GetCurrentProcessId();
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    swprintf(g_tsDir, MAX_PATH, L"%lsHomeRunPlayer-timeshift", tmp);
    CreateDirectoryW(g_tsDir, NULL);
    TsCleanOld();
    InitializeCriticalSection(&g_tsCs);
    g_tsLs = s;
    HANDLE t = CreateThread(NULL, 0, TsAccept, NULL, 0, NULL);
    if (!t) { closesocket(s); g_tsLs = INVALID_SOCKET; return 0; }
    CloseHandle(t);
    g_tsReady = 1; g_tsFailed = 0;
    return 1;
}

/* Fermeture du programme : plus de connexions ; les segments encore ouverts sont effacés. */
static void TsShutdown(void)
{
    if (!g_tsReady) return;
    SOCKET s = g_tsLs; g_tsLs = INVALID_SOCKET;
    closesocket(s);
    wchar_t pat[MAX_PATH]; swprintf(pat, MAX_PATH, L"%ls\\%lu-*.ts", g_tsDir, GetCurrentProcessId());
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { wchar_t f[MAX_PATH]; swprintf(f, MAX_PATH, L"%ls\\%ls", g_tsDir, fd.cFileName); DeleteFileW(f); }
        while (FindNextFileW(h, &fd));
        FindClose(h);
    }
}

/* ------------------------------------------------------------------ */
/* Interface : différé, pastille, retour au direct                    */
/* ------------------------------------------------------------------ */
static ULONGLONG TsDelayMs(void)
{
    if (!g_tsOn) return 0;
    return g_tsBase + (g_tsPauseAt ? GetTickCount64() - g_tsPauseAt : 0);
}

/* « 12:34 » (ou « 1:02:03 ») */
static void TsFmt(ULONGLONG ms, wchar_t *o, int cap)
{
    unsigned s = (unsigned)(ms / 1000);
    if (s >= 3600) swprintf(o, (size_t)cap, L"%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
    else swprintf(o, (size_t)cap, L"%02u:%02u", s / 60, s % 60);
}

/* Texte du différé pour la barre d'état (vide s'il n'y en a pas). */
static int TsStatusText(wchar_t *o, int cap)
{
    ULONGLONG d = TsDelayMs();
    if (!g_tsOn || (!g_tsPauseAt && d < 1000)) { o[0] = 0; return 0; }
    wchar_t t[24]; TsFmt(d, t, 24);
    swprintf(o, (size_t)cap, TR(L"Différé −%ls"), t);
    return 1;
}

static void TsBadgeUpdate(void)
{
    if (!g_tsBadge) return;
    ULONGLONG d = TsDelayMs();
    int show = g_tsOn && (g_tsPauseAt || d >= 1000) && !g_fileMode;
    if (show && (!IsWindowVisible(g_main) || IsIconic(g_main) || !IsWindowVisible(g_host))) show = 0;
    if (!show) { if (IsWindowVisible(g_tsBadge)) ShowWindow(g_tsBadge, SW_HIDE); return; }
    wchar_t t[24]; TsFmt(d, t, 24);
    if (g_tsPauseAt) swprintf(g_tsBadgeTxt, 96, TR(L"En pause  ·  différé −%ls"), t);
    else swprintf(g_tsBadgeTxt, 96, TR(L"Différé −%ls   ·   Direct ▶"), t);
    if (!g_tsFont || g_tsFontDpi != g_dpi) {
        if (g_tsFont) DeleteObject(g_tsFont);
        g_tsFont = MakeFont(g_dpi, 10, FW_SEMIBOLD); g_tsFontDpi = g_dpi;
    }
    HDC dc = GetDC(g_tsBadge); HGDIOBJ of = SelectObject(dc, g_tsFont);
    SIZE sz; GetTextExtentPoint32W(dc, g_tsBadgeTxt, (int)wcslen(g_tsBadgeTxt), &sz);
    SelectObject(dc, of); ReleaseDC(g_tsBadge, dc);
    int w = sz.cx + S(36), h = sz.cy + S(14);
    RECT r; GetWindowRect(g_host, &r);
    int x = r.right - S(14) - w, y = r.top + S(14);
    if (x < r.left) x = r.left;
    RECT cur; GetWindowRect(g_tsBadge, &cur);
    if (cur.left != x || cur.top != y || cur.right - cur.left != w || cur.bottom - cur.top != h || !IsWindowVisible(g_tsBadge)) {
        SetWindowRgn(g_tsBadge, CreateRoundRectRgn(0, 0, w + 1, h + 1, h, h), FALSE);
        SetWindowPos(g_tsBadge, HWND_TOP, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    InvalidateRect(g_tsBadge, NULL, FALSE);
}

/* Retour au direct : nouvelle connexion, donc nouveau flux et segments effacés. */
static void TsLive(void)
{
    if (!g_tsOn || (!g_tsPauseAt && TsDelayMs() < 1000)) return;
    g_tsWhy = "retour au direct demandé (pastille, touche D ou menu)";
    RequestPlayCur();
    Flash(TR(L"Retour au direct"));
}

static LRESULT CALLBACK TsBadgeProc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SETCURSOR: SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE;
    case WM_LBUTTONUP: TsLive(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        HBRUSH bg = CreateSolidBrush(g_tsPauseAt ? RGB(16, 17, 22) : RGB(150, 70, 0));
        FillRect(dc, &rc, bg); DeleteObject(bg);
        HBRUSH dot = CreateSolidBrush(g_tsPauseAt ? RGB(255, 150, 30) : RGB(255, 220, 160));
        HGDIOBJ ob = SelectObject(dc, dot), op = SelectObject(dc, GetStockObject(NULL_PEN));
        int r = S(5), cy = rc.bottom / 2;
        Ellipse(dc, S(12), cy - r, S(12) + 2 * r, cy + r);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(dot);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(250, 250, 252));
        HGDIOBJ of = SelectObject(dc, g_tsFont);
        RECT tr = { S(26), 0, rc.right - S(10), rc.bottom };
        DrawTextW(dc, g_tsBadgeTxt, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, of);
        EndPaint(h, &ps);
        return 0; }
    }
    return DefWindowProcW(h, msg, w, l);
}

static void TsCreate(HWND owner)
{
    WNDCLASSW wc; memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = TsBadgeProc; wc.hInstance = g_hi; wc.lpszClassName = L"HrpTsBadge";
    wc.hCursor = LoadCursorW(NULL, IDC_HAND);
    RegisterClassW(&wc);
    g_tsBadge = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"HrpTsBadge", NULL, WS_POPUP,
                                0, 0, 10, 10, owner, NULL, g_hi, NULL);
    if (g_tsBadge) SetLayeredWindowAttributes(g_tsBadge, 0, 235, LWA_ALPHA);
}

/* URL à donner au lecteur pour la chaîne : le tuner directement, ou le différé si l'option est active.
   Remet le différé à zéro (nouvelle connexion = direct). */
static void TsPlayUrl(const char *chUrl, char *out, size_t cap)
{
    const char *why = g_tsWhy ? g_tsWhy : "nouvelle lecture"; g_tsWhy = NULL;
    ULONGLONG lost = TsDelayMs();
    if (lost >= 1000) { wchar_t t[24]; char t8[24]; TsFmt(lost, t, 24); WideCharToMultiByte(CP_UTF8, 0, t, -1, t8, 24, NULL, NULL);
                        TsLog("DIFFÉRÉ PERDU (−%s) : %s", t8, why); }
    g_tsBase = 0; g_tsPauseAt = 0;
    wchar_t rp[MAX_PATH] = L""; long long rst = 0;
    int ri = g_fileMode ? -1 : RecTapFind(chUrl, rp, &rst);      /* chaîne en cours d'enregistrement */
    g_tsOn = !g_fileMode && (ri >= 0 || (C.timeshift && !g_engine)) && TsStart();
    if (!g_tsOn) snprintf(out, cap, "%s", chUrl);
    else {
        EnterCriticalSection(&g_tsCs);
        snprintf(g_tsUrl, sizeof g_tsUrl, "%s", chUrl);
        if (ri >= 0) { wcscpy(g_tsRecPath, rp); g_tsRecIdx = ri; g_tsRecStart = rst; } else g_tsRecPath[0] = 0;
        long gen = InterlockedIncrement(&g_tsGen);
        LeaveCriticalSection(&g_tsCs);
        snprintf(out, cap, "http://127.0.0.1:%d/live/%x/%ld", g_tsPort, g_tsKey, gen);
        TsLog("lecture via le différé, génération %ld%s : %s", gen, ri >= 0 ? " (depuis l'enregistrement en cours)" : "", why);
    }
    KillTimer(g_main, TMR_TS);
    TsBadgeUpdate();
}

/* Appelé juste avant de mettre en pause / reprendre l'image principale. */
static void TsOnPause(int pausing)
{
    if (!g_tsOn) return;
    ULONGLONG now = GetTickCount64();
    if (pausing) { if (!g_tsPauseAt) g_tsPauseAt = now; }
    else if (g_tsPauseAt) { g_tsBase += now - g_tsPauseAt; g_tsPauseAt = 0; }
    if (g_tsBase > TS_MAXDELAY) g_tsBase = TS_MAXDELAY;
    { wchar_t t[24]; char t8[24]; TsFmt(TsDelayMs(), t, 24); WideCharToMultiByte(CP_UTF8, 0, t, -1, t8, 24, NULL, NULL);
      TsLog(pausing ? "pause (différé −%s)" : "reprise, différé −%s", t8); }
    SetTimer(g_main, TMR_TS, 500, NULL);
    TsBadgeUpdate();
    UpdateStatus();
}

/* Toutes les 500 ms pendant une pause ou un différé : compteur, limite de 30 min. */
static void TsTick(void)
{
    if (!g_tsOn) { KillTimer(g_main, TMR_TS); TsBadgeUpdate(); return; }
    if (g_tsPauseAt && TsDelayMs() >= TS_MAXDELAY) {
        g_tsBase = TS_MAXDELAY; g_tsPauseAt = 0;
        TsLog("différé maximal (30 min) atteint : reprise automatique");
        EngSetPause(0);
        Flash(TR(L"Différé maximal (30 min) atteint : la lecture reprend"));
    }
    static unsigned lastSec = ~0u;
    unsigned sec = (unsigned)(TsDelayMs() / 1000);
    if (sec != lastSec) { lastSec = sec; UpdateStatus(); }
    TsBadgeUpdate();
    if (!g_tsPauseAt && TsDelayMs() < 1000) KillTimer(g_main, TMR_TS);
}

/* Lecture arrêtée ou passage à un enregistrement : plus de différé affiché. */
static void TsReset(void)
{
    if (g_tsOn && TsDelayMs() >= 1000) TsLog("différé abandonné : arrêt, enregistrement ou relais AC-4");
    g_tsOn = 0; g_tsBase = 0; g_tsPauseAt = 0;
    KillTimer(g_main, TMR_TS);
    TsBadgeUpdate();
}
