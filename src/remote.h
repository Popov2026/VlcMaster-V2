/* ------------------------------------------------------------------ */
/* Télécommande et manette                                             */
/* ------------------------------------------------------------------ */
/* Télécommandes USB (clavier + touches multimédias) : les flèches, OK, les chiffres et Page ↑/↓ arrivent
   comme des touches ordinaires ; lecture, pause, stop, CH±, enregistrer, retour… arrivent en WM_APPCOMMAND ;
   Guide, Info et les touches de couleur des télécommandes « Media Center » en entrée brute (WM_INPUT).
   Manettes : XInput (Xbox et compatibles), sinon winmm (PlayStation et autres), chargés à l'exécution. */

static int VisPos(int ch);

/* ---- Choix d'une chaîne dans la liste, aux flèches ------------------ */
/* OK ouvre le choix : ↑/↓ déplacent la sélection sans changer de chaîne, OK regarde, Retour annule.  En plein
   écran (ou liste masquée) la liste s'affiche le temps du choix. */
#define NAV_MS 12000

/* Remet en place fenêtres et bandeaux quand la liste apparaît ou disparaît. */
static void NavLayout(void)
{
    LayoutMain(); PipPlace();
    if (g_hud && IsWindowVisible(g_hud)) HudPlace();
}

static void NavClose(void)
{
    if (!g_nav) return;
    g_nav = 0;
    KillTimer(g_main, TMR_NAV);
    SendMessageW(g_list, LB_SETCURSEL, (WPARAM)VisPos(HudCh()), 0);
    NavLayout();
}

static void NavOpen(void)
{
    if (!g_nvis) return;
    g_nav = 1;
    SetTimer(g_main, TMR_NAV, NAV_MS, NULL);
    int p = VisPos(HudCh());
    NavLayout();
    SendMessageW(g_list, LB_SETCURSEL, (WPARAM)(p < 0 ? 0 : p), 0);
}

/* Touches pendant le choix d'une chaîne ; renvoie 1 si la touche est traitée. */
static int NavKey(WPARAM vk)
{
    int s = (int)SendMessageW(g_list, LB_GETCURSEL, 0, 0), step = 0;
    switch (vk) {
    case VK_UP: step = -1; break;
    case VK_DOWN: step = 1; break;
    case VK_PRIOR: case VK_LEFT: step = -8; break;
    case VK_NEXT: case VK_RIGHT: step = 8; break;
    case VK_RETURN: {
        int ch = s >= 0 && s < g_nvis ? g_vis[s] : -1;
        NavClose();
        if (ch >= 0 && (ch != HudCh() || !g_playing || (g_fileMode && !PipHasSound()))) PlayActive(ch);
        return 1; }
    case VK_ESCAPE: case VK_BACK: NavClose(); return 1;
    default: return 0;
    }
    if (!g_nvis) { NavClose(); return 1; }
    if (step == 1 && s == g_nvis - 1) s = 0;                     /* la liste boucle, une chaîne à la fois */
    else if (step == -1 && s <= 0) s = g_nvis - 1;
    else { s += step; if (s < 0) s = 0; if (s > g_nvis - 1) s = g_nvis - 1; }
    SendMessageW(g_list, LB_SETCURSEL, (WPARAM)s, 0);
    SetTimer(g_main, TMR_NAV, NAV_MS, NULL);
    return 1;
}

/* ---- Actions communes ------------------------------------------------ */
/* Fenêtre active de l'appli (0 si une autre appli est devant). */
static HWND RemoteRoot(void)
{
    HWND f = GetForegroundWindow(); DWORD pid = 0;
    if (f) GetWindowThreadProcessId(f, &pid);
    if (pid == GetCurrentProcessId()) return f;
    static int bg = -1;                                          /* HR_PAD_BG=1 : essais sans prendre le focus */
    if (bg < 0) { wchar_t v[4]; bg = GetEnvironmentVariableW(L"HR_PAD_BG", v, 4) > 0; }
    return bg ? (g_gw ? g_gw : g_rw ? g_rw : g_set ? g_set : g_main) : NULL;
}

/* Envoie une touche à la fenêtre qui a le focus (guide, enregistrements, dialogue, menu). */
static void RemoteKey(HWND root, WPARAM vk)
{
    HWND f = GetFocus();
    if (!f || GetAncestor(f, GA_ROOT) != root) f = root == g_gw && g_grid ? g_grid : root == g_rw && g_rlv ? g_rlv : f ? f : root;
    UINT sc = MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_VSC);
    LPARAM l = 1 | ((LPARAM)sc << 16);
    PostMessageW(f, WM_KEYDOWN, vk, l);
    PostMessageW(f, WM_KEYUP, vk, l | (LPARAM)0xC0000000u);
}

/* Retour : choix de chaîne, puis fenêtre ouverte, puis plein écran. */
static void RemoteBack(void)
{
    HWND r = RemoteRoot();
    if (SleepKey(VK_ESCAPE)) return;
    if (g_nav) NavClose();
    else if (r && r != g_main) RemoteKey(r, VK_ESCAPE);
    else if (g_full) SetFullscreen(0);
}

/* Guide : ouvre la fenêtre, ou la ferme si elle est devant. */
static void RemoteGuide(void)
{
    if (g_gw && RemoteRoot() == g_gw) DestroyWindow(g_gw);
    else { NavClose(); OpenGuide(); }
}

/* Une fenêtre modale (message, choix de fichier) est ouverte : on ne change rien derrière elle. */
static int RemoteModal(void) { return !IsWindowEnabled(g_main); }

/* Touche multimédia (WM_APPCOMMAND) ; renvoie 1 si elle est traitée. Le volume reste celui de Windows. */
static int RemoteAppCommand(LPARAM l)
{
    if (RemoteModal()) return 0;
    unsigned id = KMID(KM_APP, GET_APPCOMMAND_LPARAM(l));
    if (KmPage() && RemoteRoot() == g_set) { KmInput(id); return 1; }          /* essai, affectation */
    int ka = KmUser(id);
    if (ka >= 0) { KmRun(ka, 0); return 1; }
    switch (GET_APPCOMMAND_LPARAM(l)) {
    case APPCOMMAND_MEDIA_PLAY_PAUSE: TogglePause(); return 1;
    case APPCOMMAND_MEDIA_PLAY:  if (g_paused || !g_playing) TogglePause(); return 1;
    case APPCOMMAND_MEDIA_PAUSE: if (!g_paused && g_playing) TogglePause(); return 1;
    case APPCOMMAND_MEDIA_STOP:  StopPlayback(); return 1;
    case APPCOMMAND_MEDIA_NEXTTRACK: case APPCOMMAND_MEDIA_FAST_FORWARD:
        if (g_fileMode && !PipHasSound()) SeekRel(30000);
        else if (GET_APPCOMMAND_LPARAM(l) == APPCOMMAND_MEDIA_NEXTTRACK) Zap(1);
        return 1;
    case APPCOMMAND_MEDIA_PREVIOUSTRACK: case APPCOMMAND_MEDIA_REWIND:
        if (g_fileMode && !PipHasSound()) SeekRel(-10000);
        else if (GET_APPCOMMAND_LPARAM(l) == APPCOMMAND_MEDIA_PREVIOUSTRACK) Zap(-1);
        return 1;
    case APPCOMMAND_MEDIA_CHANNEL_UP:   Zap(1); return 1;
    case APPCOMMAND_MEDIA_CHANNEL_DOWN: Zap(-1); return 1;
    case APPCOMMAND_MEDIA_RECORD:       RecToggleCur(); return 1;
    case APPCOMMAND_BROWSER_BACKWARD:   RemoteBack(); return 1;
    }
    return 0;
}

/* Guide, Info, couleurs : pas de WM_APPCOMMAND pour celles-là, on les lit en entrée brute. */
static void RemoteRawInit(HWND h)
{
    RAWINPUTDEVICE d[2] = { { 0x0C, 0x01, 0, h }, { 0xFFBC, 0x88, 0, h } };   /* multimédia, Media Center */
    RegisterRawInputDevices(d, 2, sizeof d[0]);
}

static void RemoteRawInput(LPARAM l)
{
    union { RAWINPUT r; BYTE b[256]; } u; UINT n = sizeof u;
    if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &u, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1) return;
    if (u.r.header.dwType != RIM_TYPEHID || u.r.data.hid.dwSizeHid < 2 || RemoteModal()) return;
    RID_DEVICE_INFO di; UINT dn = sizeof di; di.cbSize = sizeof di;
    if (GetRawInputDeviceInfoW(u.r.header.hDevice, RIDI_DEVICEINFO, &di, &dn) == (UINT)-1) return;
    const BYTE *p = u.r.data.hid.bRawData;                       /* numéro de rapport, puis code de la touche */
    int code = p[1] | (u.r.data.hid.dwSizeHid > 2 ? p[2] << 8 : 0);
    unsigned id = di.hid.usUsagePage == 0x0C ? KMID(KM_HID, code) : KMID(KM_MCE, p[1]);
    if (!(id & 0xFFFF)) return;                                  /* touche relâchée */
    if (di.hid.usUsagePage == 0x0C) {                            /* celles que Windows transmet aussi en WM_APPCOMMAND */
        if ((code >= 0xB0 && code <= 0xB7) || code == 0xCD || code == 0xE2 || code == 0xE9 || code == 0xEA || code == 0x9C || code == 0x9D
            || (code >= 0x183 && code <= 0x1CB) || (code >= 0x221 && code <= 0x22A)) return;
    }
    if (KmPage() && RemoteRoot() == g_set) { KmInput(id); return; }
    int ka = KmUser(id);
    if (ka >= 0) { KmRun(ka, 0); return; }
    if (di.hid.usUsagePage == 0x0C) {
        if (code == 0x8D) RemoteGuide();
        else if (code == 0x209) ShowHud();
        return;
    }
    switch (p[1]) {                                              /* mêmes couleurs que la version Android TV */
    case 0x25: TsLive(); break;                                  /* TV en direct */
    case 0x48: OpenRecordings(); break;                          /* TV enregistrée */
    case 0x5B: RecToggleCur(); break;                            /* rouge */
    case 0x5C: PipToggle(); break;                               /* vert */
    case 0x5D: TrackCycle(0); break;                             /* jaune */
    case 0x5E: RemoteGuide(); break;                             /* bleu */
    }
}

/* ---- Manette ---------------------------------------------------------- */
enum { PAD_UP = 1, PAD_DOWN = 2, PAD_LEFT = 4, PAD_RIGHT = 8, PAD_START = 0x10, PAD_BACK = 0x20, PAD_L3 = 0x40, PAD_R3 = 0x80,
       PAD_LB = 0x100, PAD_RB = 0x200, PAD_LT = 0x400, PAD_RT = 0x800,   /* 0x400 / 0x800 : libres dans XInput */
       PAD_A = 0x1000, PAD_B = 0x2000, PAD_X = 0x4000, PAD_Y = 0x8000,
       PAD_REPEAT = PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_LB | PAD_RB };

typedef struct { DWORD pkt; WORD btn; BYTE lt, rt; SHORT lx, ly, rx, ry; } PadXState;       /* XINPUT_STATE */
typedef DWORD (WINAPI *PadXGet)(DWORD, PadXState *);
typedef MMRESULT (WINAPI *PadJGet)(UINT, JOYINFOEX *);
static PadXGet g_padX; static PadJGet g_padJ;
static int g_padKind, g_padId;            /* 0 : aucune, 1 : XInput, 2 : winmm */
static int g_padAxes;                     /* winmm : manche vu au repos au centre (sinon on l'ignore) */

#define PAD_POLL 33
#define PAD_SCAN 3000

static int PadStick(int x, int y)         /* x, y : -32768…32767, y vers le haut */
{
    int b = 0;
    if (abs(x) > abs(y)) { if (x < -20000) b = PAD_LEFT; else if (x > 20000) b = PAD_RIGHT; }
    else if (y > 20000) b = PAD_UP; else if (y < -20000) b = PAD_DOWN;
    return b;
}

/* Lit la manette : 0 si elle ne répond plus. */
static int PadRead(int kind, int id, int *out)
{
    if (kind == 1) {
        PadXState s;
        if (!g_padX || g_padX((DWORD)id, &s) != ERROR_SUCCESS) return 0;
        int b = s.btn & ~(PAD_LT | PAD_RT);
        if (s.lt > 100) b |= PAD_LT;
        if (s.rt > 100) b |= PAD_RT;
        *out = b | PadStick(s.lx, s.ly);
        return 1;
    }
    JOYINFOEX j; memset(&j, 0, sizeof j); j.dwSize = sizeof j; j.dwFlags = JOY_RETURNALL;
    if (!g_padJ || g_padJ((UINT)id, &j) != JOYERR_NOERROR) return 0;
    /* ordre des boutons des manettes PlayStation (et de la plupart des manettes non Xbox) */
    static const int map[10] = { PAD_X, PAD_A, PAD_B, PAD_Y, PAD_LB, PAD_RB, PAD_LT, PAD_RT, PAD_BACK, PAD_START };
    int b = 0;
    for (int i = 0; i < 10; i++) if (j.dwButtons & (1u << i)) b |= map[i];
    if (j.dwPOV != JOY_POVCENTERED && j.dwPOV <= 36000) {
        int a = (int)(j.dwPOV / 100);
        b |= a >= 315 || a <= 45 ? PAD_UP : a < 135 ? PAD_RIGHT : a <= 225 ? PAD_DOWN : PAD_LEFT;
    }
    int x = (int)j.dwXpos - 32768, y = 32767 - (int)j.dwYpos;
    if (abs(x) < 6000 && abs(y) < 6000) g_padAxes = 1;
    if (g_padAxes) b |= PadStick(x, y);
    for (int i = 10; i < 24; i++) if (j.dwButtons & (1u << i)) b |= 1 << (i + 6);   /* boutons en plus : à affecter */
    *out = b;
    return 1;
}

static void PadInit(void)
{
    static const wchar_t *dll[] = { L"xinput1_4.dll", L"xinput9_1_0.dll" };
    for (int i = 0; i < COUNT(dll) && !g_padX; i++) {
        HMODULE m = LoadLibraryW(dll[i]);
        if (m) g_padX = (PadXGet)(void (*)(void))GetProcAddress(m, "XInputGetState");
    }
    HMODULE w = LoadLibraryW(L"winmm.dll");
    if (w) g_padJ = (PadJGet)(void (*)(void))GetProcAddress(w, "joyGetPosEx");
    if (g_padX || g_padJ) SetTimer(g_main, TMR_PAD, 1000, NULL);
}

/* Touche enfoncée (ou répétée) de la manette. */
static void PadPress(int b, int rep)
{
    HWND r = RemoteRoot();
    GUITHREADINFO gi = { sizeof gi };
    int menu = GetGUIThreadInfo(GetCurrentThreadId(), &gi) && (gi.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE));
    int closed = 0;
    if (!r) return;
    if (!rep && (b == PAD_A || b == PAD_B) && SleepKey(b == PAD_A ? VK_RETURN : VK_ESCAPE)) return;   /* arrêt auto */
    unsigned id = 0; while (!((unsigned)b >> id & 1)) id++;
    id = KMID(KM_PAD, id);
    int ka = KmUser(id);
    if (r == g_set && KmPage() && !menu && !RemoteModal()) { if (!rep) KmInput(id); return; }   /* essai, affectation */
    if (r != g_main || menu || RemoteModal()) {                  /* guide, enregistrements, dialogue, menu */
        WPARAM vk = 0;
        switch (b) {
        case PAD_UP: vk = VK_UP; break;
        case PAD_DOWN: vk = VK_DOWN; break;
        case PAD_LEFT: vk = VK_LEFT; break;
        case PAD_RIGHT: vk = VK_RIGHT; break;
        case PAD_A: vk = VK_RETURN; break;
        case PAD_B: vk = VK_ESCAPE; break;
        case PAD_LB: vk = VK_PRIOR; break;
        case PAD_RB: vk = VK_NEXT; break;
        case PAD_X: if (r == g_gw) vk = 'R'; else if (r == g_rw) vk = VK_SPACE; break;
        case PAD_Y: if (r == g_gw && ka < 0) { DestroyWindow(g_gw); closed = 1; } break;
        }
        if (!vk && !closed) {
            if (ka == KA_OK) vk = VK_RETURN;
            else if (ka == KA_BACK || (ka == KA_GUIDE && r == g_gw)) vk = VK_ESCAPE;
        }
        if (vk && !closed) RemoteKey(menu && gi.hwndMenuOwner ? GetAncestor(gi.hwndMenuOwner, GA_ROOT) : r, vk);
        return;
    }
    if (g_nav) {
        WPARAM vk = b == PAD_UP ? VK_UP : b == PAD_DOWN ? VK_DOWN : b == PAD_LEFT || b == PAD_LB ? VK_PRIOR
                  : b == PAD_RIGHT || b == PAD_RB ? VK_NEXT : b == PAD_A ? VK_RETURN : b == PAD_B || b == PAD_START ? VK_ESCAPE : 0;
        if (vk) { NavKey(vk); return; }
    }
    if (ka >= 0) { KmRun(ka, rep); return; }                     /* rôle choisi dans les Paramètres */
    int file = g_fileMode && !PipHasSound();
    if (rep && !(b & (PAD_UP | PAD_DOWN)) && !file) return;      /* bouton maintenu : volume et avance, pas le zapping */
    switch (b) {
    case PAD_UP: HandleKey(VK_UP); break;
    case PAD_DOWN: HandleKey(VK_DOWN); break;
    case PAD_LEFT: HandleKey(VK_LEFT); break;
    case PAD_RIGHT: HandleKey(VK_RIGHT); break;
    case PAD_LB: if (file) SeekRel(-60000); else Zap(-1); break;
    case PAD_RB: if (file) SeekRel(60000); else Zap(1); break;
    case PAD_A: TogglePause(); break;
    case PAD_B: RemoteBack(); break;
    case PAD_X: RecToggleCur(); break;
    case PAD_Y: RemoteGuide(); break;
    case PAD_LT: PipToggle(); break;
    case PAD_RT: TrackCycle(0); break;
    case PAD_START: NavOpen(); break;
    case PAD_BACK: ShowHud(); break;
    case PAD_L3: ToggleMute(); break;
    case PAD_R3: SetFullscreen(!g_full); break;
    }
}

/* Minuteur : recherche d'une manette toutes les 3 s, puis lecture 30 fois par seconde. */
static void PadTick(void)
{
    static int prev, armed, held; static DWORD heldAt, rate;
    int now = 0;
    if (!g_padKind) {
        for (int i = 0; i < 4 && !g_padKind; i++) if (PadRead(1, i, &now)) { g_padKind = 1; g_padId = i; }
        for (int i = 0; i < 4 && !g_padKind; i++) if (PadRead(2, i, &now)) { g_padKind = 2; g_padId = i; }
        prev = now; held = 0; armed = 0; g_padAxes = 0;
        SetTimer(g_main, TMR_PAD, g_padKind ? PAD_POLL : PAD_SCAN, NULL);
        if (g_padKind) KmUI();
        return;
    }
    if (!RemoteRoot()) { armed = 0; return; }                    /* une autre appli (un jeu…) est devant */
    if (!PadRead(g_padKind, g_padId, &now)) { g_padKind = 0; SetTimer(g_main, TMR_PAD, PAD_SCAN, NULL); KmUI(); return; }
    if (!armed) { prev = now; held = 0; armed = 1; return; }     /* boutons déjà enfoncés au retour : ignorés */
    int down = now & ~prev;
    prev = now;
    if (!(now & held)) held = 0;
    DWORD t = GetTickCount();
    for (int n = 0; n < 30; n++) if (down >> n & 1) {
        int b = 1 << n;
        if ((b & PAD_REPEAT) || KmRepeats(KmAct(KMID(KM_PAD, n)))) { held = b; heldAt = t; rate = 450; }
        PadPress(b, 0);                                          /* peut ouvrir une fenêtre modale : rien après */
        return;
    }
    if (held && t - heldAt >= rate) { heldAt = t; rate = 110; PadPress(held, 1); }
}
