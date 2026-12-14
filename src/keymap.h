/* ------------------------------------------------------------------ */
/* Affectation des touches de télécommande et des boutons de manette   */
/* ------------------------------------------------------------------ */
/* Chaque touche ou bouton a un identifiant (famille << 16 | code).  Les affectations d'origine sont dans le code
   (HandleKey, RemoteAppCommand, RemoteRawInput, PadPress) ; KM_DEF les répète pour l'affichage.  Seules les
   différences choisies par l'utilisateur sont gardées (section [Touches] de l'INI) et passent avant le reste. */
enum { KM_PAD = 1, KM_KEY, KM_APP, KM_HID, KM_MCE };                 /* manette, clavier, multimédia, HID, Media Center */
#define KMID(f, c) (((unsigned)(f) << 16) | (unsigned)(c))

enum { KA_NONE, KA_OK, KA_CHUP, KA_CHDOWN, KA_LAST, KA_VOLUP, KA_VOLDOWN, KA_MUTE, KA_PAUSE, KA_STOP, KA_LIVE, KA_FWD, KA_REW,
       KA_GUIDE, KA_RECS, KA_RECORD, KA_INFO, KA_PIP, KA_SWAP, KA_AUDIO, KA_SUBS, KA_FULL, KA_BACK, KA_LIST, KA_SETTINGS,
       KA_SIZE, KA_SIDE, KA_COUNT };
static const struct { const wchar_t *id, *label; } KM_ACT[KA_COUNT] = {
    { L"none", L"non affecté" },                     { L"ok", L"OK : liste des chaînes, valider" },
    { L"chup", L"Chaîne suivante" },                 { L"chdown", L"Chaîne précédente" },
    { L"last", L"Dernière chaîne regardée" },
    { L"volup", L"Volume +" },                       { L"voldown", L"Volume −" },
    { L"mute", L"Couper le son" },                   { L"pause", L"Lecture / pause" },
    { L"stop", L"Arrêter la lecture" },              { L"live", L"Retour au direct" },
    { L"fwd", L"Avance rapide (enregistrement)" },   { L"rew", L"Retour rapide (enregistrement)" },
    { L"guide", L"Guide TV" },                       { L"recs", L"Enregistrements" },
    { L"record", L"Enregistrer / arrêter" },         { L"info", L"Infos sur l'émission" },
    { L"pip", L"Image dans l'image (PIP)" },         { L"swap", L"Échanger l'image et le PIP" },
    { L"audio", L"Langue audio" },                   { L"subs", L"Sous-titres" },
    { L"full", L"Plein écran" },                     { L"back", L"Retour" },
    { L"list", L"Afficher / masquer la liste" },     { L"settings", L"Paramètres" },
    { L"size", L"Taille d'image suivante" },          { L"side", L"Deux images côte à côte" },
};

typedef struct { unsigned id; int act; } KmRow;
static const KmRow KM_DEF[] = {
    /* manette : numéro du bit de PAD_* (remote.h) */
    { KMID(KM_PAD, 0), KA_VOLUP }, { KMID(KM_PAD, 1), KA_VOLDOWN }, { KMID(KM_PAD, 2), KA_CHDOWN }, { KMID(KM_PAD, 3), KA_CHUP },
    { KMID(KM_PAD, 4), KA_OK }, { KMID(KM_PAD, 5), KA_INFO }, { KMID(KM_PAD, 6), KA_MUTE }, { KMID(KM_PAD, 7), KA_FULL },
    { KMID(KM_PAD, 8), KA_CHDOWN }, { KMID(KM_PAD, 9), KA_CHUP }, { KMID(KM_PAD, 10), KA_PIP }, { KMID(KM_PAD, 11), KA_AUDIO },
    { KMID(KM_PAD, 12), KA_PAUSE }, { KMID(KM_PAD, 13), KA_BACK }, { KMID(KM_PAD, 14), KA_RECORD }, { KMID(KM_PAD, 15), KA_GUIDE },
    /* clavier (HandleKey) */
    { KMID(KM_KEY, VK_RETURN), KA_OK }, { KMID(KM_KEY, VK_RIGHT), KA_CHUP }, { KMID(KM_KEY, VK_NEXT), KA_CHUP },
    { KMID(KM_KEY, VK_LEFT), KA_CHDOWN }, { KMID(KM_KEY, VK_PRIOR), KA_CHDOWN }, { KMID(KM_KEY, VK_UP), KA_VOLUP },
    { KMID(KM_KEY, VK_DOWN), KA_VOLDOWN }, { KMID(KM_KEY, 'M'), KA_MUTE }, { KMID(KM_KEY, VK_SPACE), KA_PAUSE },
    { KMID(KM_KEY, 'S'), KA_STOP }, { KMID(KM_KEY, 'D'), KA_LIVE }, { KMID(KM_KEY, 'G'), KA_GUIDE }, { KMID(KM_KEY, 'E'), KA_RECS },
    { KMID(KM_KEY, 'R'), KA_RECORD }, { KMID(KM_KEY, 'I'), KA_INFO }, { KMID(KM_KEY, 'X'), KA_PIP }, { KMID(KM_KEY, 'W'), KA_SWAP }, { KMID(KM_KEY, 'J'), KA_SIDE },
    { KMID(KM_KEY, 'V'), KA_AUDIO }, { KMID(KM_KEY, 'U'), KA_SUBS }, { KMID(KM_KEY, 'F'), KA_FULL }, { KMID(KM_KEY, VK_F11), KA_FULL },
    { KMID(KM_KEY, VK_ESCAPE), KA_BACK }, { KMID(KM_KEY, VK_BACK), KA_LAST }, { KMID(KM_KEY, 'L'), KA_LIST },
    { KMID(KM_KEY, 'P'), KA_SETTINGS }, { KMID(KM_KEY, VK_F2), KA_SETTINGS }, { KMID(KM_KEY, 'T'), KA_SIZE },
    /* multimédia (RemoteAppCommand) */
    { KMID(KM_APP, APPCOMMAND_MEDIA_PLAY_PAUSE), KA_PAUSE }, { KMID(KM_APP, APPCOMMAND_MEDIA_PLAY), KA_PAUSE },
    { KMID(KM_APP, APPCOMMAND_MEDIA_PAUSE), KA_PAUSE }, { KMID(KM_APP, APPCOMMAND_MEDIA_STOP), KA_STOP },
    { KMID(KM_APP, APPCOMMAND_MEDIA_NEXTTRACK), KA_CHUP }, { KMID(KM_APP, APPCOMMAND_MEDIA_PREVIOUSTRACK), KA_CHDOWN },
    { KMID(KM_APP, APPCOMMAND_MEDIA_FAST_FORWARD), KA_FWD }, { KMID(KM_APP, APPCOMMAND_MEDIA_REWIND), KA_REW },
    { KMID(KM_APP, APPCOMMAND_MEDIA_CHANNEL_UP), KA_CHUP }, { KMID(KM_APP, APPCOMMAND_MEDIA_CHANNEL_DOWN), KA_CHDOWN },
    { KMID(KM_APP, APPCOMMAND_MEDIA_RECORD), KA_RECORD }, { KMID(KM_APP, APPCOMMAND_BROWSER_BACKWARD), KA_BACK },
    /* entrée brute (RemoteRawInput) */
    { KMID(KM_HID, 0x8D), KA_GUIDE }, { KMID(KM_HID, 0x209), KA_INFO },
    { KMID(KM_MCE, 0x25), KA_LIVE }, { KMID(KM_MCE, 0x48), KA_RECS }, { KMID(KM_MCE, 0x5B), KA_RECORD },
    { KMID(KM_MCE, 0x5C), KA_PIP }, { KMID(KM_MCE, 0x5D), KA_AUDIO }, { KMID(KM_MCE, 0x5E), KA_GUIDE },
};

static KmRow g_km[128];                       /* choix de l'utilisateur */
static int   g_nkm;
static int   g_kmCap = -1;                    /* action en attente d'une touche (onglet des Paramètres), -1 = aucune */

static int KmDefault(unsigned id)
{
    for (int i = 0; i < COUNT(KM_DEF); i++) if (KM_DEF[i].id == id) return KM_DEF[i].act;
    return KA_NONE;
}

/* Action choisie par l'utilisateur pour cette touche, -1 si elle garde son rôle d'origine. */
static int KmUser(unsigned id)
{
    for (int i = 0; i < g_nkm; i++) if (g_km[i].id == id) return g_km[i].act;
    return -1;
}

static int KmAct(unsigned id) { int a = KmUser(id); return a >= 0 ? a : KmDefault(id); }

static void KmLoad(void)
{
    wchar_t buf[8192];
    g_nkm = 0;
    GetPrivateProfileSectionW(L"Touches", buf, COUNT(buf), g_ini);
    for (wchar_t *p = buf; *p && g_nkm < COUNT(g_km); p += wcslen(p) + 1) {
        wchar_t *v = NULL;
        unsigned id = (unsigned)wcstoul(p, &v, 16);
        if (!v || *v != L'=' || id < KMID(KM_PAD, 0) || id > KMID(KM_MCE, 0xFFFF) || KmUser(id) >= 0) continue;
        for (int a = 0; a < KA_COUNT; a++) if (!wcscmp(v + 1, KM_ACT[a].id)) { g_km[g_nkm].id = id; g_km[g_nkm++].act = a; break; }
    }
}

static void KmSave(void)
{
    wchar_t buf[128 * 24 + 2], *p = buf;
    for (int i = 0; i < g_nkm; i++) p += swprintf(p, 24, L"%X=%ls", g_km[i].id, KM_ACT[g_km[i].act].id) + 1;
    if (p == buf) *p++ = 0;
    *p = 0;
    WritePrivateProfileSectionW(L"Touches", g_nkm ? buf : NULL, g_ini);
}

/* Affecte une touche (act = KA_NONE : elle ne fait plus rien) ; 0 si la table est pleine. */
static int KmSet(unsigned id, int act)
{
    for (int i = 0; i < g_nkm; i++) if (g_km[i].id == id) { g_km[i] = g_km[--g_nkm]; break; }
    if (act == KmDefault(id)) return 1;
    if (g_nkm >= COUNT(g_km)) return 0;
    g_km[g_nkm].id = id; g_km[g_nkm++].act = act;
    return 1;
}

/* Retire toutes les touches d'une action. */
static void KmClear(int act)
{
    for (int i = g_nkm - 1; i >= 0; i--) if (g_km[i].act == act) KmSet(g_km[i].id, KA_NONE);
    for (int i = 0; i < COUNT(KM_DEF); i++) if (KM_DEF[i].act == act && KmUser(KM_DEF[i].id) < 0) KmSet(KM_DEF[i].id, KA_NONE);
}

/* Nom d'une touche ou d'un bouton, tel qu'on le montre dans l'onglet. */
static void KmName(unsigned id, wchar_t *o, int n)
{
    static const wchar_t *pad[16] = { L"↑", L"↓", L"←", L"→", L"Start / Options", L"Back / Share", L"L3", L"R3", L"LB / L1", L"RB / R1",
                                      L"LT / L2", L"RT / R2", L"A / ✕", L"B / ○", L"X / □", L"Y / △" };
    static const struct { unsigned id; const wchar_t *s; } nm[] = {
        { KMID(KM_KEY, VK_UP), L"↑" }, { KMID(KM_KEY, VK_DOWN), L"↓" }, { KMID(KM_KEY, VK_LEFT), L"←" }, { KMID(KM_KEY, VK_RIGHT), L"→" },
        { KMID(KM_KEY, VK_RETURN), L"OK / Enter" }, { KMID(KM_KEY, VK_PRIOR), L"Page ↑" }, { KMID(KM_KEY, VK_NEXT), L"Page ↓" },
        { KMID(KM_APP, APPCOMMAND_MEDIA_PLAY_PAUSE), L"Play/Pause" }, { KMID(KM_APP, APPCOMMAND_MEDIA_PLAY), L"Play" },
        { KMID(KM_APP, APPCOMMAND_MEDIA_PAUSE), L"Pause" }, { KMID(KM_APP, APPCOMMAND_MEDIA_STOP), L"Stop" },
        { KMID(KM_APP, APPCOMMAND_MEDIA_NEXTTRACK), L"Next" }, { KMID(KM_APP, APPCOMMAND_MEDIA_PREVIOUSTRACK), L"Previous" },
        { KMID(KM_APP, APPCOMMAND_MEDIA_FAST_FORWARD), L"Forward" }, { KMID(KM_APP, APPCOMMAND_MEDIA_REWIND), L"Rewind" },
        { KMID(KM_APP, APPCOMMAND_MEDIA_CHANNEL_UP), L"CH+" }, { KMID(KM_APP, APPCOMMAND_MEDIA_CHANNEL_DOWN), L"CH−" },
        { KMID(KM_APP, APPCOMMAND_MEDIA_RECORD), L"Rec" }, { KMID(KM_APP, APPCOMMAND_BROWSER_BACKWARD), L"Back" },
        { KMID(KM_APP, APPCOMMAND_BROWSER_HOME), L"Home" }, { KMID(KM_APP, APPCOMMAND_VOLUME_UP), L"VOL+" },
        { KMID(KM_APP, APPCOMMAND_VOLUME_DOWN), L"VOL−" }, { KMID(KM_APP, APPCOMMAND_VOLUME_MUTE), L"Mute" },
        { KMID(KM_HID, 0x8D), L"Guide" }, { KMID(KM_HID, 0x209), L"Info" }, { KMID(KM_HID, 0x40), L"Menu" },
        { KMID(KM_MCE, 0x25), L"Live TV" }, { KMID(KM_MCE, 0x48), L"Recorded TV" }, { KMID(KM_MCE, 0x5B), L"Rouge" },
        { KMID(KM_MCE, 0x5C), L"Vert" }, { KMID(KM_MCE, 0x5D), L"Jaune" }, { KMID(KM_MCE, 0x5E), L"Bleu" },
    };
    unsigned f = id >> 16, c = id & 0xFFFF;
    o[0] = 0;
    if (f == KM_PAD) {
        if (c < 16) wcsncpy(o, pad[c], (size_t)n - 1); else swprintf(o, (size_t)n, TR(L"Bouton %d"), (int)c - 5);
        o[n - 1] = 0; return;
    }
    for (int i = 0; i < COUNT(nm); i++) if (nm[i].id == id) { wcsncpy(o, TR(nm[i].s), (size_t)n - 1); o[n - 1] = 0; return; }
    if (f == KM_KEY && c >= '0' && c <= '9') { o[0] = (wchar_t)c; o[1] = 0; return; }
    if (f == KM_KEY) {
        UINT sc = MapVirtualKeyW(c, MAPVK_VK_TO_VSC_EX);
        LONG l = (LONG)((sc & 0xFF) << 16) | ((sc >> 8) == 0xE0 || (c >= VK_PRIOR && c <= VK_DELETE) ? 1 << 24 : 0);
        if (GetKeyNameTextW(l, o, n) > 0) return;
    }
    swprintf(o, (size_t)n, L"%ls %X:%X", TR(L"Touche"), f, c);
}

static int KmRepeats(int act)
{
    return act == KA_VOLUP || act == KA_VOLDOWN || act == KA_FWD || act == KA_REW;
}

static int  HandleKey(WPARAM vk);
static void RemoteBack(void);
static void RemoteGuide(void);
static int  RemoteModal(void);

/* Exécute une action affectée par l'utilisateur. */
static void KmRun(int act, int rep)
{
    if (rep && !KmRepeats(act)) return;
    if (g_nav) switch (act) {                  /* choix d'une chaîne dans la liste */
        case KA_OK: NavKey(VK_RETURN); return;
        case KA_CHUP: case KA_VOLUP: NavKey(VK_UP); return;
        case KA_CHDOWN: case KA_VOLDOWN: NavKey(VK_DOWN); return;
        case KA_BACK: NavClose(); return;
    }
    switch (act) {
    case KA_OK: HandleKey(VK_RETURN); break;
    case KA_CHUP: Zap(1); break;
    case KA_CHDOWN: Zap(-1); break;
    case KA_LAST: PlayLast(); break;
    case KA_VOLUP: SetVolume(C.volume + 5); break;
    case KA_VOLDOWN: SetVolume(C.volume - 5); break;
    case KA_MUTE: ToggleMute(); break;
    case KA_PAUSE: TogglePause(); break;
    case KA_STOP: StopPlayback(); break;
    case KA_LIVE: TsLive(); break;
    case KA_FWD: if (g_fileMode && !PipHasSound()) SeekRel(30000); break;
    case KA_REW: if (g_fileMode && !PipHasSound()) SeekRel(-10000); break;
    case KA_GUIDE: RemoteGuide(); break;
    case KA_RECS: OpenRecordings(); break;
    case KA_RECORD: RecToggleCur(); break;
    case KA_INFO: ShowHud(); break;
    case KA_PIP: PipToggle(); break;
    case KA_SWAP: PipSwap(); break;
    case KA_AUDIO: TrackCycle(0); break;
    case KA_SUBS: TrackCycle(1); break;
    case KA_FULL: SetFullscreen(!g_full); break;
    case KA_BACK: RemoteBack(); break;
    case KA_LIST: HandleKey('L'); break;
    case KA_SETTINGS: OpenSettings(-1); break;
    case KA_SIZE: HandleKey('T'); break;
    case KA_SIDE: SideToggle(); break;
    }
}

/* Touche du clavier dans la fenêtre principale ; renvoie 1 si l'utilisateur lui a donné un autre rôle. */
static int KmKey(WPARAM vk, int rep)
{
    if (!g_nkm) return 0;
    int a = KmUser(KMID(KM_KEY, vk & 0xFFFF));
    if (a < 0 || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0) return 0;
    if (SendMessageW(g_plCombo, CB_GETDROPPEDSTATE, 0, 0) || SendMessageW(g_grpCombo, CB_GETDROPPEDSTATE, 0, 0)) return 0;
    if (g_digits[0] && vk == VK_RETURN) return 0;                /* valide le numéro saisi */
    if (g_nav && NavKey(vk)) return 1;                           /* les flèches et OK gardent leur rôle dans la liste */
    KmRun(a, rep);
    return 1;
}

/* ---- Onglet « Manette / télécommande » des Paramètres ----------------- */
static int KmPage(void) { return g_set && g_setPage == PAGE_KM && IsWindowVisible(g_set); }
static void KmUI(void);
static void KmMsg(const wchar_t *t);

static void KmCapture(int act)                 /* -1 : fin */
{
    static const wchar_t *lab[2] = { L"Affecter…", L"Annuler" };
    g_kmCap = act;
    KillTimer(g_set, TMR_KM);
    if (act >= 0) SetTimer(g_set, TMR_KM, 8000, NULL);
    SetWindowTextW(U.kmSet, TR(lab[act >= 0]));
    if (act >= 0) {
        wchar_t t[300]; swprintf(t, 300, TR(L"Appuyez sur le bouton ou la touche pour « %ls »…"), TR(KM_ACT[act].label));
        KmMsg(t);
    }
}

/* Touche ou bouton reçu pendant que l'onglet est affiché : essai ou affectation. */
static void KmInput(unsigned id)
{
    wchar_t k[64], t[400];
    KmName(id, k, 64);
    if (g_kmCap >= 0) {
        int act = g_kmCap, old = KmAct(id), vk = id >> 16 == KM_KEY ? (int)(id & 0xFFFF) : 0;
        KmCapture(-1);
        if ((vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)) {
            KmMsg(TR(L"Les chiffres restent réservés aux numéros de chaîne.")); return;
        }
        KmSet(id, act); KmSave(); KmUI();
        if (old != KA_NONE && old != act) swprintf(t, 400, TR(L"%ls : « %ls » (avant : « %ls »)"), k, TR(KM_ACT[act].label), TR(KM_ACT[old].label));
        else swprintf(t, 400, L"%ls : « %ls »", k, TR(KM_ACT[act].label));
        KmMsg(t);
        return;
    }
    int digit = id >> 16 == KM_KEY && (((id & 0xFFFF) >= '0' && (id & 0xFFFF) <= '9') || ((id & 0xFFFF) >= VK_NUMPAD0 && (id & 0xFFFF) <= VK_NUMPAD9));
    swprintf(t, 400, TR(L"Reçu : %ls → %ls"), k, digit ? TR(L"numéro de chaîne") : TR(KM_ACT[KmAct(id)].label));
    KmMsg(t);
}

/* Message clavier destiné à la fenêtre Paramètres ; renvoie 1 s'il ne doit pas aller plus loin. */
static int KmSettingsKey(const MSG *m)
{
    if (!KmPage()) return 0;
    WPARAM v = m->wParam;
    int cap = g_kmCap >= 0;
    if (v == VK_SHIFT || v == VK_CONTROL || v == VK_MENU || v == VK_LWIN || v == VK_RWIN || v == VK_PROCESSKEY) return 0;
    if (v >= VK_BROWSER_BACK && v <= VK_LAUNCH_APP2) return 0;   /* arrive ensuite en WM_APPCOMMAND */
    if (GetKeyState(VK_CONTROL) < 0) return 0;
    if (!cap && v == VK_TAB) return 0;
    if (!(m->lParam & (1 << 30))) KmInput(KMID(KM_KEY, v & 0xFFFF));
    /* pendant un essai, seules les touches qui fermeraient la fenêtre ou cliqueraient sont retenues */
    return cap || v == VK_ESCAPE || v == VK_RETURN || v == VK_SPACE || v == VK_BACK;
}
