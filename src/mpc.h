/*
 * mpc.h — moteurs de lecture MPC-HC et MPC-BE (au choix de libVLC).
 *
 * MPC est lancé en mode piloté (« /slave <hwnd> ») : il nous envoie ses
 * notifications par WM_COPYDATA (API MpcApi.h, commune aux deux lecteurs) et
 * reçoit nos commandes de la même façon.  Sa fenêtre est incrustée dans la
 * zone vidéo (SetParent) et désactivée, pour que souris et clavier restent à
 * l'appli ; elle est dimensionnée de sorte que ses barres (recherche, outils,
 * état) débordent hors de la zone visible : on ne voit que l'image, sans
 * toucher aux réglages de MPC.  Le volume passe par le mélangeur Windows
 * (session audio du processus MPC), MPC-BE n'ayant pas de commande « volume ».
 *
 * Inclus par vlcmaster.c après le moteur libVLC.
 */
enum { ENG_VLC = 0, ENG_MPCHC, ENG_MPCBE, ENG_COUNT };
static const wchar_t *ENG_NAMES[ENG_COUNT] = { L"VLC (libVLC intégré)", L"MPC-HC", L"MPC-BE" };

/* MpcApi.h */
enum {
    MLS_CLOSED, MLS_LOADING, MLS_LOADED, MLS_CLOSING, MLS_FAILING
};
enum { PS_PLAY = 0, PS_PAUSE = 1, PS_STOP = 2 };
#define CMD_CONNECT            0x50000000u
#define CMD_STATE              0x50000001u
#define CMD_PLAYMODE           0x50000002u
#define CMD_NOWPLAYING         0x50000003u
#define CMD_CURRENTPOSITION    0x50000007u
#define CMD_NOTIFYENDOFSTREAM  0x50000009u
#define CMD_VERSION            0x5000000Au
#define CMD_DISCONNECT         0x5000000Bu
#define CMD_OPENFILE           0xA0000000u
#define CMD_STOP               0xA0000001u
#define CMD_PLAY               0xA0000004u
#define CMD_PAUSE              0xA0000005u
#define CMD_SETPOSITION        0xA0002000u
#define CMD_SETAUDIODELAY      0xA0002001u
#define CMD_GETCURRENTPOSITION 0xA0003004u
#define CMD_GETVERSION         0xA0003006u
#define CMD_INCREASEVOLUME     0xA0004003u
#define CMD_CLOSEAPP           0xA0004006u
#define CMD_LISTSUBTITLETRACKS 0x50000004u
#define CMD_LISTAUDIOTRACKS    0x50000005u
#define CMD_SETAUDIOTRACK      0xA0002004u
#define CMD_SETSUBTITLETRACK   0xA0002005u
#define CMD_GETSUBTITLETRACKS  0xA0003000u
#define CMD_GETAUDIOTRACKS     0xA0003001u
static void TracksOnMpc(int spu, const wchar_t *s);     /* tracks.h */

static int       g_engine;                 /* moteur effectif (C.engine au démarrage) */
static HANDLE    g_mpcProc;
static DWORD     g_mpcPid;
static HWND      g_mpcWnd;
static double    g_mpcPos, g_mpcDur;
static int       g_mpcNewFile;             /* nouvelle chaîne ouverte (tracks.h) */
static DWORD     g_mpcStart, g_mpcAudioUntil;
static wchar_t   g_mpcExe[MAX_PATH];
static int       g_mpcDelay;               /* délai audio déjà transmis (MPC démarre à 0) */
/* Seconde instance, incrustée dans l'encart PIP (pilotée via g_pipVid). */
static HANDLE    g_mpc2Proc;
static DWORD     g_mpc2Pid, g_mpc2Start, g_mpc2AudioUntil;
static HWND      g_mpc2Wnd;
static int       g_mpc2MinW;               /* largeur minimale imposée par MPC à sa vue (px), 0 = inconnue */
static int       g_mpc2Delay = -1;
static wchar_t   g_mpc2Url[1024];          /* chaîne à ouvrir dès la connexion */
static void Mpc2Audio(void);
static void OnPipEvent(int type, int val);     /* pip.h */
static void PipPlace(void);
static void Mpc2Tick(void);

/* ------------------------------------------------------------------ */
/* Recherche de l'exécutable                                           */
/* ------------------------------------------------------------------ */
static int FileExists(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }

/* Chemin d'exécutable lu dans le registre, s'il existe. */
static int RegExe(HKEY root, const wchar_t *key, const wchar_t *val, wchar_t *out)
{
    DWORD sz = MAX_PATH * sizeof(wchar_t);
    if (RegGetValueW(root, key, val, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, out, &sz) != ERROR_SUCCESS) return 0;
    return FileExists(out);
}

/* Cherche mpc-hc64.exe / mpc-be64.exe (réglage, registre, Program Files, K-Lite). */
static int MpcFind(int eng, wchar_t *out)
{
    if (C.mpcPath[0]) { wcsncpy(out, C.mpcPath, MAX_PATH - 1); out[MAX_PATH - 1] = 0; return FileExists(out); }
    wchar_t pf[MAX_PATH], pf86[MAX_PATH];
    if (!GetEnvironmentVariableW(L"ProgramW6432", pf, MAX_PATH) && !GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH)) wcscpy(pf, L"C:\\Program Files");
    if (!GetEnvironmentVariableW(L"ProgramFiles(x86)", pf86, MAX_PATH)) wcscpy(pf86, L"C:\\Program Files (x86)");
    if (eng == ENG_MPCHC) {
        if (RegExe(HKEY_CURRENT_USER, L"Software\\MPC-HC\\MPC-HC", L"ExePath", out)) return 1;
        if (RegExe(HKEY_LOCAL_MACHINE, L"Software\\MPC-HC\\MPC-HC", L"ExePath", out)) return 1;
        const wchar_t *rel[] = { L"%ls\\MPC-HC\\mpc-hc64.exe", L"%ls\\K-Lite Codec Pack\\MPC-HC64\\mpc-hc64.exe",
                                 L"%ls\\MPC-HC\\mpc-hc.exe", L"%ls\\K-Lite Codec Pack\\MPC-HC\\mpc-hc.exe" };
        for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) {
            swprintf(out, MAX_PATH, rel[i], k ? pf86 : pf);
            if (FileExists(out)) return 1;
        }
    } else {
        if (RegExe(HKEY_CURRENT_USER, L"Software\\MPC-BE", L"ExePath", out)) return 1;
        if (RegExe(HKEY_LOCAL_MACHINE, L"Software\\MPC-BE", L"ExePath", out)) return 1;
        const wchar_t *rel[] = { L"%ls\\MPC-BE\\mpc-be64.exe", L"%ls\\MPC-BE x64\\mpc-be64.exe",
                                 L"%ls\\MPC-BE\\mpc-be.exe" };
        for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) {
            swprintf(out, MAX_PATH, rel[i], k ? pf86 : pf);
            if (FileExists(out)) return 1;
        }
    }
    out[0] = 0;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Volume : session audio Windows du processus MPC                     */
/* ------------------------------------------------------------------ */
static const GUID MY_CLSID_MMDeviceEnumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const GUID MY_IID_IMMDeviceEnumerator  = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const GUID MY_IID_IAudioSessionManager2 = { 0x77AA99A0, 0x1BD6, 0x484F, { 0x8B, 0xC7, 0x2C, 0x65, 0x4C, 0x9A, 0x9B, 0x6F } };
static const GUID MY_IID_IAudioSessionControl2 = { 0xBFB7FF88, 0x7239, 0x4FC9, { 0x8F, 0xA2, 0x07, 0xC9, 0x50, 0xBE, 0x9C, 0x6D } };
static const GUID MY_IID_ISimpleAudioVolume    = { 0x87CE5498, 0x68D6, 0x44E5, { 0x92, 0x15, 0x6D, 0xA4, 0x7E, 0xF8, 0x83, 0xD8 } };

/* Renvoie 1 si une session du processus a été réglée. */
static int SessionVolume(DWORD pid, float vol, int mute)
{
    int done = 0;
    IMMDeviceEnumerator *en = NULL; IMMDevice *dev = NULL;
    IAudioSessionManager2 *mgr = NULL; IAudioSessionEnumerator *se = NULL;
    if (FAILED(CoCreateInstance(&MY_CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &MY_IID_IMMDeviceEnumerator, (void **)&en))) return 0;
    if (SUCCEEDED(en->lpVtbl->GetDefaultAudioEndpoint(en, eRender, eMultimedia, &dev))
        && SUCCEEDED(dev->lpVtbl->Activate(dev, &MY_IID_IAudioSessionManager2, CLSCTX_ALL, NULL, (void **)&mgr))
        && SUCCEEDED(mgr->lpVtbl->GetSessionEnumerator(mgr, &se))) {
        int n = 0;
        se->lpVtbl->GetCount(se, &n);
        for (int i = 0; i < n; i++) {
            IAudioSessionControl *c = NULL; IAudioSessionControl2 *c2 = NULL; ISimpleAudioVolume *sv = NULL;
            if (FAILED(se->lpVtbl->GetSession(se, i, &c))) continue;
            if (SUCCEEDED(c->lpVtbl->QueryInterface(c, &MY_IID_IAudioSessionControl2, (void **)&c2))) {
                DWORD p = 0;
                if (SUCCEEDED(c2->lpVtbl->GetProcessId(c2, &p)) && p == pid
                    && SUCCEEDED(c->lpVtbl->QueryInterface(c, &MY_IID_ISimpleAudioVolume, (void **)&sv))) {
                    sv->lpVtbl->SetMasterVolume(sv, vol, NULL);
                    sv->lpVtbl->SetMute(sv, mute, NULL);
                    sv->lpVtbl->Release(sv);
                    done = 1;
                }
                c2->lpVtbl->Release(c2);
            }
            c->lpVtbl->Release(c);
        }
    }
    if (se) se->lpVtbl->Release(se);
    if (mgr) mgr->lpVtbl->Release(mgr);
    if (dev) dev->lpVtbl->Release(dev);
    en->lpVtbl->Release(en);
    return done;
}

/* ------------------------------------------------------------------ */
/* Communication                                                       */
/* ------------------------------------------------------------------ */
/* Commande à une instance MPC (to) ; from = fenêtre donnée à MPC par /slave. */
static void MpcSendTo(HWND to, HWND from, DWORD cmd, const wchar_t *s)
{
    if (!to) return;
    if (!s) s = L"";
    COPYDATASTRUCT cd;
    cd.dwData = cmd; cd.cbData = (DWORD)((wcslen(s) + 1) * sizeof(wchar_t)); cd.lpData = (void *)s;
    SendMessageTimeoutW(to, WM_COPYDATA, (WPARAM)from, (LPARAM)&cd, SMTO_ABORTIFHUNG, 3000, NULL);
}
static void MpcSend(DWORD cmd, const wchar_t *s) { MpcSendTo(g_mpcWnd, g_main, cmd, s); }

/* Volume et muet de MPC via le mélangeur Windows ; délai audio via l'API (seulement s'il change). */
static void MpcAudio(void)
{
    Mpc2Audio();
    if (!g_mpcWnd) return;
    int v = C.volume > 100 ? 100 : C.volume;
    SessionVolume(g_mpcPid, v / 100.0f, C.muted || PipHasSound());   /* une seule image a le son */
    /* MPC affiche un message à chaque réglage du délai : seulement s'il change. */
    if (C.delay != g_mpcDelay) {
        wchar_t b[24]; swprintf(b, 24, L"%d", C.delay);
        MpcSend(CMD_SETAUDIODELAY, b);
        g_mpcDelay = C.delay;
    }
}

/* Ne laisse voir que la vue vidéo de MPC : ses barres débordent hors de la zone. */
typedef struct { HWND parent, best; long area; RECT r; } MpcView;
/* Recherche de la vue vidéo de MPC (plus grande fenêtre enfant). */
static BOOL CALLBACK MpcViewProc(HWND h, LPARAM l)
{
    MpcView *v = (MpcView *)l;
    if (GetParent(h) != v->parent || !IsWindowVisible(h)) return TRUE;
    RECT r; GetWindowRect(h, &r);
    MapWindowPoints(NULL, v->parent, (POINT *)&r, 2);
    long a = (long)(r.right - r.left) * (r.bottom - r.top);
    if (a > v->area) { v->area = a; v->best = h; v->r = r; }
    return TRUE;
}

/* Dimensionne la fenêtre MPC incrustée pour que seule sa vue vidéo soit visible. */
static void MpcFitIn(HWND mw, HWND host)
{
    if (!mw || !host) return;
    RECT hc, mc, wr;
    GetClientRect(host, &hc);
    GetClientRect(mw, &mc);
    GetWindowRect(mw, &wr);
    MpcView v = { mw, NULL, 0, { 0, 0, mc.right, mc.bottom } };
    EnumChildWindows(mw, MpcViewProc, (LPARAM)&v);
    if (!v.best) SetRect(&v.r, 0, 0, mc.right, mc.bottom);
    /* bord non client éventuel */
    POINT o = { 0, 0 }; ClientToScreen(mw, &o);
    int ncl = o.x - wr.left, nct = o.y - wr.top;
    int ncw = (wr.right - wr.left) - mc.right, nch = (wr.bottom - wr.top) - mc.bottom;
    int W = hc.right + (mc.right - (v.r.right - v.r.left)) + ncw;
    int H = hc.bottom + (mc.bottom - (v.r.bottom - v.r.top)) + nch;
    int x = -v.r.left - ncl, y = -v.r.top - nct;
    POINT cur = { wr.left, wr.top }; ScreenToClient(host, &cur);
    if (cur.x != x || cur.y != y || wr.right - wr.left != W || wr.bottom - wr.top != H)
        SetWindowPos(mw, HWND_BOTTOM, x, y, W, H, SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}
static void MpcFit(void) { MpcFitIn(g_mpcWnd, g_host); }

/* Incruste une fenêtre de MPC dans host (enfant, sans cadre, désactivée). */
static void MpcEmbedIn(HWND w, HWND host)
{
    LONG_PTR st = GetWindowLongPtrW(w, GWL_STYLE);
    st &= ~(LONG_PTR)(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX
                      | WS_BORDER | WS_DLGFRAME | WS_MAXIMIZE | WS_MINIMIZE);
    SetWindowLongPtrW(w, GWL_STYLE, st | WS_CHILD | WS_CLIPCHILDREN);
    LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
    ex &= ~(LONG_PTR)(WS_EX_APPWINDOW | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_DLGMODALFRAME | WS_EX_TOPMOST | WS_EX_STATICEDGE);
    SetWindowLongPtrW(w, GWL_EXSTYLE, ex | WS_EX_TOOLWINDOW);
    SetParent(w, host);
    SetWindowPos(w, HWND_BOTTOM, 0, 0, 10, 10, SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_HIDEWINDOW);
    EnableWindow(w, FALSE);           /* clics et molette => notre zone vidéo */
    MpcFitIn(w, host);
    if (GetForegroundWindow() != g_main && !g_quitting) SetForegroundWindow(g_main);
}
static void MpcEmbed(void) { MpcEmbedIn(g_mpcWnd, g_host); }

/* Montre / cache la fenêtre MPC incrustée. */
static void MpcShow(int on)
{
    if (!g_mpcWnd) return;
    if (on) { MpcFit(); ShowWindow(g_mpcWnd, SW_SHOWNA); EnumChildWindows(g_host, DisableProc, 0); }
    else ShowWindow(g_mpcWnd, SW_HIDE);
}

/* ------------------------------------------------------------------ */
/* Démarrage / arrêt                                                   */
/* ------------------------------------------------------------------ */
static void MpcStart(void)
{
    const wchar_t *nm = TR(ENG_NAMES[g_engine]);
    if (!MpcFind(g_engine, g_mpcExe)) {
        swprintf(g_vlcInfo, 512, TR(L"%ls introuvable.\nInstallez-le ou indiquez son exécutable dans \u2699 Paramètres \u203A Moteur de lecture."), nm);
        PostMessageW(g_main, WM_APP_VLCREADY, 0, 0);
        return;
    }
    wchar_t cmd[MAX_PATH + 96];
    swprintf(cmd, MAX_PATH + 96, L"\"%ls\" /new /slave %llu%ls", g_mpcExe,
             (unsigned long long)(ULONG_PTR)g_main, g_engine == ENG_MPCHC ? L" /nofocus" : L"");
    STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_SHOWMINNOACTIVE;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(g_mpcExe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        swprintf(g_vlcInfo, 512, TR(L"Impossible de lancer %ls (erreur %lu).\n%ls"), nm, GetLastError(), g_mpcExe);
        PostMessageW(g_main, WM_APP_VLCREADY, 0, 0);
        return;
    }
    CloseHandle(pi.hThread);
    g_mpcProc = pi.hProcess; g_mpcPid = pi.dwProcessId;
    g_mpcStart = GetTickCount();
    g_workerAlive = 0;
    swprintf(g_vlcInfo, 512, TR(L"Démarrage de %ls…\n%ls"), nm, g_mpcExe);
    SetTimer(g_main, TMR_MPC, 500, NULL);
}

/* Ferme MPC proprement (détaché puis CMD_CLOSEAPP), sinon de force. */
static void MpcQuit(void)
{
    if (!g_mpcProc) return;
    if (g_mpcWnd) {
        HWND w = g_mpcWnd;
        ShowWindow(w, SW_HIDE);
        EnableWindow(w, TRUE);
        SetParent(w, NULL);               /* détaché : la fermeture ne dépend plus de notre fenêtre */
        MpcSend(CMD_CLOSEAPP, NULL);
        g_mpcWnd = NULL;
    }
    if (WaitForSingleObject(g_mpcProc, 4000) != WAIT_OBJECT_0) TerminateProcess(g_mpcProc, 0);
    CloseHandle(g_mpcProc); g_mpcProc = NULL;
}

/* Perte de MPC (fermé, planté). */
static void MpcLost(const wchar_t *why)
{
    g_mpcWnd = NULL;
    if (g_mpcProc) { CloseHandle(g_mpcProc); g_mpcProc = NULL; }
    KillTimer(g_main, TMR_MPC);
    if (g_quitting) return;
    g_vlcState = -1; g_playing = 0; g_paused = 0;
    swprintf(g_vlcInfo, 512, TR(L"%ls %ls.\nRedémarrez l'application pour le relancer."), TR(ENG_NAMES[g_engine]), why);
    SetHostMsg(g_vlcInfo);
    SetState(TR(L"Lecteur arrêté"));
    SettingsSync();
}

/* Toutes les 500 ms : attente de connexion, position, recadrage, volume. */
static void MpcTick(void)
{
    Mpc2Tick();
    if (g_mpcProc && WaitForSingleObject(g_mpcProc, 0) == WAIT_OBJECT_0) { MpcLost(TR(L"s'est fermé")); return; }
    if (!g_mpcWnd) {
        if (g_vlcState == 0 && GetTickCount() - g_mpcStart > 20000) {
            if (g_mpcProc) TerminateProcess(g_mpcProc, 0);
            MpcLost(TR(L"ne répond pas (pas de connexion /slave)"));
        }
        return;
    }
    MpcFit();
    if (g_playing && g_fileMode) MpcSend(CMD_GETCURRENTPOSITION, NULL);
    if (g_mpcAudioUntil && (LONG)(g_mpcAudioUntil - GetTickCount()) > 0) MpcAudio();
    else g_mpcAudioUntil = 0;
}

/* Ouvre une URL ou un fichier dans MPC. */
static void MpcOpen(const wchar_t *url)
{
    g_mpcPos = 0; g_mpcDur = 0; g_mpcNewFile = 1;
    MpcSend(CMD_OPENFILE, url);
}

/* Notifications de MPC (WM_COPYDATA). */
static void MpcOnCopyData(const COPYDATASTRUCT *cd)
{
    wchar_t s[1024] = L"";
    if (cd->lpData && cd->cbData) {
        size_t n = cd->cbData / sizeof(wchar_t); if (n > 1023) n = 1023;
        memcpy(s, cd->lpData, n * sizeof(wchar_t)); s[n] = 0;
    }
    switch ((DWORD)cd->dwData) {
    case CMD_CONNECT:
        if (g_mpcWnd) break;
        g_mpcWnd = (HWND)(ULONG_PTR)_wcstoui64(s, NULL, 10);
        if (!IsWindow(g_mpcWnd)) { g_mpcWnd = NULL; break; }
        MpcEmbed();
        /* Volume interne de MPC au maximum (il peut avoir été laissé à 0) :
           c'est le mélangeur Windows qui règle ensuite le niveau.  Pas de
           commande « volume = x » dans l'API de MPC-BE : 25 crans de +5 %. */
        for (int i = 0; i < 25; i++) MpcSend(CMD_INCREASEVOLUME, NULL);
        swprintf(g_vlcInfo, 512, L"%ls\n%ls", TR(ENG_NAMES[g_engine]), g_mpcExe);
        MpcSend(CMD_GETVERSION, NULL);
        PostMessageW(g_main, WM_APP_VLCREADY, 1, 0);
        break;
    case CMD_VERSION:
        swprintf(g_vlcInfo, 512, L"%ls %ls\n%ls", TR(ENG_NAMES[g_engine]), s, g_mpcExe);
        SettingsSync();
        break;
    case CMD_STATE: {
        int st = _wtoi(s);
        if (st == MLS_LOADING) OnVlcEvent(EV_Opening, 0);
        else if (st == MLS_FAILING) { MpcShow(0); OnVlcEvent(EV_Error, 0); }
        break; }
    case CMD_PLAYMODE: {
        int pm = _wtoi(s);
        if (pm == PS_PLAY) {
            MpcShow(1);
            if (!g_playing) g_mpcAudioUntil = GetTickCount() + 6000;
            OnVlcEvent(EV_Playing, 0);
        } else if (pm == PS_PAUSE) OnVlcEvent(EV_Paused, 0);
        else if (pm == PS_STOP) { if (g_userStopped) MpcShow(0); OnVlcEvent(EV_Stopped, 0); }
        break; }
    case CMD_NOWPLAYING: {
        wchar_t *last = wcsrchr(s, L'|');
        g_mpcDur = last ? _wtof(last + 1) : 0;
        break; }
    case CMD_CURRENTPOSITION: g_mpcPos = _wtof(s); break;
    case CMD_NOTIFYENDOFSTREAM: OnVlcEvent(EV_EndReached, 0); break;
    case CMD_LISTAUDIOTRACKS: TracksOnMpc(0, s); break;
    case CMD_LISTSUBTITLETRACKS: TracksOnMpc(1, s); break;
    case CMD_DISCONNECT: MpcLost(TR(L"s'est fermé")); break;
    }
}

/* ------------------------------------------------------------------ */
/* PIP avec MPC : seconde instance incrustée dans l'encart             */
/* ------------------------------------------------------------------ */
static void Mpc2Send(DWORD cmd, const wchar_t *s) { MpcSendTo(g_mpc2Wnd, g_pipVid, cmd, s); }

/* Son du PIP : mélangeur Windows du second processus (muet si l'image principale a le son). */
static void Mpc2Audio(void)
{
    if (!g_mpc2Wnd) return;
    int v = C.volume > 100 ? 100 : C.volume;
    SessionVolume(g_mpc2Pid, v / 100.0f, C.muted || !PipHasSound());
    if (C.delay != g_mpc2Delay) {
        wchar_t b[24]; swprintf(b, 24, L"%d", C.delay);
        Mpc2Send(CMD_SETAUDIODELAY, b);
        g_mpc2Delay = C.delay;
    }
}

/* MPC impose une largeur minimale à sa fenêtre (≈ 440 px, à cause de ses barres) : en dessous,
   il la remet à cette largeur, décalée hors de l'encart (image noire).  On relève cette largeur
   et l'encart s'élargit en conséquence (PipPlace). */
static void Mpc2Fit(void)
{
    if (!g_mpc2Wnd || !g_pipVid) return;
    /* Largeur laissée par MPC depuis le dernier recadrage (il corrige après coup, de façon asynchrone). */
    RECT hc, mc; GetClientRect(g_pipVid, &hc); GetClientRect(g_mpc2Wnd, &mc);
    MpcView v = { g_mpc2Wnd, NULL, 0, mc };
    if (IsWindowVisible(g_mpc2Wnd)) EnumChildWindows(g_mpc2Wnd, MpcViewProc, (LPARAM)&v);
    int vw = v.best ? v.r.right - v.r.left : 0;
    /* Retenue seulement si MPC revient deux fois de suite à la même largeur (pas un agrandissement
       ponctuel à la taille de la vidéo à l'ouverture d'une chaîne). */
    static int cand;
    if (vw > hc.right + 2 && vw > g_mpc2MinW) {
        if (vw == cand) { g_mpc2MinW = vw; cand = 0; SideGrow(); PipPlace(); return; }   /* PipPlace recadre */
        cand = vw;
    } else cand = 0;
    MpcFitIn(g_mpc2Wnd, g_pipVid);
}

static void Mpc2Show(int on)
{
    if (!g_mpc2Wnd) return;
    if (on) { ShowWindow(g_mpc2Wnd, SW_SHOWNA); Mpc2Fit(); EnumChildWindows(g_pipVid, DisableProc, 0); }
    else ShowWindow(g_mpc2Wnd, SW_HIDE);
}

/* Perte de la seconde instance : le PIP retentera (nouveau lancement). */
static void Mpc2Lost(void)
{
    g_mpc2Wnd = NULL; g_mpc2Delay = -1;
    if (g_mpc2Proc) { CloseHandle(g_mpc2Proc); g_mpc2Proc = NULL; }
    if (!g_quitting) OnPipEvent(EV_Error, 0);
}

/* Lance la seconde instance (/slave sur la zone vidéo de l'encart). */
static int Mpc2Start(void)
{
    if (g_mpc2Proc) return 1;
    if (!g_pipVid || !g_mpcExe[0]) return 0;
    wchar_t cmd[MAX_PATH + 96];
    swprintf(cmd, MAX_PATH + 96, L"\"%ls\" /new /slave %llu%ls", g_mpcExe,
             (unsigned long long)(ULONG_PTR)g_pipVid, g_engine == ENG_MPCHC ? L" /nofocus" : L"");
    STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_SHOWMINNOACTIVE;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(g_mpcExe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
    CloseHandle(pi.hThread);
    g_mpc2Proc = pi.hProcess; g_mpc2Pid = pi.dwProcessId; g_mpc2Start = GetTickCount();
    return 1;
}

/* Ouvre (url) ou arrête (url NULL) la chaîne du PIP. */
static void Mpc2Request(const wchar_t *url)
{
    if (!url) { g_mpc2Url[0] = 0; Mpc2Send(CMD_STOP, NULL); Mpc2Show(0); return; }
    wcsncpy(g_mpc2Url, url, 1023); g_mpc2Url[1023] = 0;
    if (g_mpc2Wnd) { Mpc2Send(CMD_OPENFILE, g_mpc2Url); return; }
    if (!Mpc2Start()) OnPipEvent(EV_Error, 0);           /* sinon : ouverture à la connexion */
}

/* Toutes les 500 ms (avec MpcTick) : connexion, recadrage, son. */
static void Mpc2Tick(void)
{
    if (!g_mpc2Proc) return;
    if (WaitForSingleObject(g_mpc2Proc, 0) == WAIT_OBJECT_0) { Mpc2Lost(); return; }
    if (!g_mpc2Wnd) {
        if (GetTickCount() - g_mpc2Start > 20000) { TerminateProcess(g_mpc2Proc, 0); Mpc2Lost(); }
        return;
    }
    Mpc2Fit();
    if (g_mpc2AudioUntil && (LONG)(g_mpc2AudioUntil - GetTickCount()) > 0) Mpc2Audio();
    else g_mpc2AudioUntil = 0;
}

/* Fermeture en deux temps, pour que les deux instances se ferment pendant l'attente de la
   principale : wait = 0 demande la fermeture, wait = 1 attend (1 s) puis arrête de force. */
static void Mpc2Quit(int wait)
{
    if (!g_mpc2Proc) return;
    if (wait) {
        if (WaitForSingleObject(g_mpc2Proc, 1000) != WAIT_OBJECT_0) TerminateProcess(g_mpc2Proc, 0);
        CloseHandle(g_mpc2Proc); g_mpc2Proc = NULL;
        return;
    }
    if (g_mpc2Wnd) {
        HWND w = g_mpc2Wnd;
        ShowWindow(w, SW_HIDE); EnableWindow(w, TRUE); SetParent(w, NULL);
        Mpc2Send(CMD_CLOSEAPP, NULL);
        g_mpc2Wnd = NULL;
    }
}

/* Notifications de la seconde instance (WM_COPYDATA reçu par g_pipVid). */
static void Mpc2OnCopyData(const COPYDATASTRUCT *cd)
{
    wchar_t s[1024] = L"";
    if (cd->lpData && cd->cbData) {
        size_t n = cd->cbData / sizeof(wchar_t); if (n > 1023) n = 1023;
        memcpy(s, cd->lpData, n * sizeof(wchar_t)); s[n] = 0;
    }
    switch ((DWORD)cd->dwData) {
    case CMD_CONNECT:
        if (g_mpc2Wnd) break;
        g_mpc2Wnd = (HWND)(ULONG_PTR)_wcstoui64(s, NULL, 10);
        if (!IsWindow(g_mpc2Wnd)) { g_mpc2Wnd = NULL; break; }
        MpcEmbedIn(g_mpc2Wnd, g_pipVid);
        for (int i = 0; i < 25; i++) Mpc2Send(CMD_INCREASEVOLUME, NULL);
        if (g_pipOn && g_mpc2Url[0]) Mpc2Send(CMD_OPENFILE, g_mpc2Url);
        break;
    case CMD_STATE: {
        int st = _wtoi(s);
        if (st == MLS_LOADING) OnPipEvent(EV_Opening, 0);
        else if (st == MLS_FAILING) { Mpc2Show(0); OnPipEvent(EV_Error, 0); }
        break; }
    case CMD_PLAYMODE: {
        int pm = _wtoi(s);
        if (pm == PS_PLAY) {
            if (!g_pipOn) break;
            Mpc2Show(1);
            g_mpc2AudioUntil = GetTickCount() + 6000;      /* la session audio n'existe qu'après le début du son */
            Mpc2Audio();
            OnPipEvent(EV_Playing, 0);
        } else if (pm == PS_PAUSE) OnPipEvent(EV_Paused, 0);
        else if (pm == PS_STOP) { Mpc2Show(0); OnPipEvent(EV_Stopped, 0); }
        break; }
    case CMD_NOTIFYENDOFSTREAM: OnPipEvent(EV_EndReached, 0); break;
    case CMD_DISCONNECT: Mpc2Lost(); break;
    }
}

/* ------------------------------------------------------------------ */
/* Interface commune aux moteurs                                       */
/* ------------------------------------------------------------------ */
static void EngStart(void)
{
    if (g_engine == ENG_VLC) { StartVlc(); return; }
    if (g_mpcProc || g_vlcState == 1) return;
    g_vlcState = 0;
    MpcStart();
}

/* Position de lecture (ms) quel que soit le moteur. */
static long long EngTime(void)
{
    if (g_vlcState != 1) return 0;
    return g_engine ? (long long)(g_mpcPos * 1000) : p_libvlc_media_player_get_time(g_mp);
}

/* Durée (ms) quel que soit le moteur. */
static long long EngLength(void)
{
    if (g_vlcState != 1) return 0;
    return g_engine ? (long long)(g_mpcDur * 1000) : p_libvlc_media_player_get_length(g_mp);
}

/* Déplacement dans la lecture (ms). */
static void EngSetTime(long long ms)
{
    if (g_vlcState != 1) return;
    if (ms < 0) ms = 0;
    if (g_engine) {
        wchar_t b[32]; swprintf(b, 32, L"%lld", ms / 1000);
        MpcSend(CMD_SETPOSITION, b);
        g_mpcPos = ms / 1000.0;
    } else p_libvlc_media_player_set_time(g_mp, ms);
}

/* Pause / reprise quel que soit le moteur. */
static void EngSetPause(int on)
{
    if (g_vlcState != 1) return;
    if (g_engine) MpcSend(on ? CMD_PAUSE : CMD_PLAY, NULL);
    else p_libvlc_media_player_set_pause(g_mp, on);
}

/* Résolution de la vidéo (libVLC seulement). */
static int EngVideoSize(unsigned *w, unsigned *h)
{
    if (g_vlcState != 1 || g_engine) return -1;
    return p_libvlc_video_get_size(g_mp, 0, w, h);
}
