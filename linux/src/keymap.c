/* keymap.c — rôle des touches de télécommande et des boutons de manette.   (↔ src/keymap.h de Windows)
   Les rôles d'origine sont dans main.c (on_key, app_pad) ; DEF les répète pour l'affichage.  Seules les différences
   choisies par l'utilisateur sont gardées (groupe [keys] de settings.ini) et passent avant le reste. */
#include <stdlib.h>
#include <string.h>
#include "app.h"

static const struct { const char *id; int label; } ACT[KA_COUNT] = {
    { "none", S_km_act_none }, { "ok", S_km_act_ok }, { "chup", S_km_act_chup }, { "chdown", S_km_act_chdown },
    { "last", S_km_act_last }, { "volup", S_km_act_volup }, { "voldown", S_km_act_voldown }, { "mute", S_km_act_mute },
    { "pause", S_km_act_pause }, { "stop", S_km_act_stop }, { "live", S_km_act_live }, { "guide", S_km_act_guide },
    { "recs", S_km_act_recs }, { "record", S_km_act_record }, { "info", S_km_act_info }, { "pip", S_km_act_pip },
    { "swap", S_km_act_swap }, { "audio", S_km_act_audio }, { "subs", S_km_act_subs }, { "full", S_km_act_full },
    { "back", S_km_act_back }, { "list", S_km_act_list }, { "settings", S_km_act_settings }, { "size", S_km_act_size },
    { "side", S_km_act_side },
};

typedef struct { guint id; int act; } Row;
static const Row DEF[] = {
    /* manette : numéro du bit de PAD_* */
    { KM_PAD | 0, KA_VOLUP }, { KM_PAD | 1, KA_VOLDOWN }, { KM_PAD | 2, KA_CHDOWN }, { KM_PAD | 3, KA_CHUP },
    { KM_PAD | 4, KA_OK }, { KM_PAD | 5, KA_INFO }, { KM_PAD | 6, KA_MUTE }, { KM_PAD | 7, KA_FULL },
    { KM_PAD | 8, KA_CHDOWN }, { KM_PAD | 9, KA_CHUP }, { KM_PAD | 10, KA_PIP }, { KM_PAD | 11, KA_AUDIO },
    { KM_PAD | 12, KA_PAUSE }, { KM_PAD | 13, KA_BACK }, { KM_PAD | 14, KA_RECORD }, { KM_PAD | 15, KA_GUIDE },
    /* clavier et télécommande */
    { GDK_KEY_Return, KA_OK }, { GDK_KEY_KP_Enter, KA_OK }, { 0x10081160, KA_OK },
    { GDK_KEY_Right, KA_CHUP }, { GDK_KEY_Page_Up, KA_CHUP }, { GDK_KEY_KP_Add, KA_CHUP }, { 0x10081192, KA_CHUP }, { GDK_KEY_AudioNext, KA_CHUP },
    { GDK_KEY_Left, KA_CHDOWN }, { GDK_KEY_Page_Down, KA_CHDOWN }, { GDK_KEY_KP_Subtract, KA_CHDOWN }, { 0x10081193, KA_CHDOWN }, { GDK_KEY_AudioPrev, KA_CHDOWN },
    { GDK_KEY_BackSpace, KA_LAST }, { GDK_KEY_Up, KA_VOLUP }, { GDK_KEY_Down, KA_VOLDOWN }, { GDK_KEY_m, KA_MUTE },
    { GDK_KEY_space, KA_PAUSE }, { GDK_KEY_AudioPlay, KA_PAUSE }, { GDK_KEY_AudioPause, KA_PAUSE },
    { GDK_KEY_s, KA_STOP }, { GDK_KEY_AudioStop, KA_STOP }, { GDK_KEY_d, KA_LIVE },
    { GDK_KEY_g, KA_GUIDE }, { 0x1008116a, KA_GUIDE }, { GDK_KEY_Blue, KA_GUIDE }, { GDK_KEY_e, KA_RECS },
    { GDK_KEY_r, KA_RECORD }, { GDK_KEY_AudioRecord, KA_RECORD }, { GDK_KEY_Red, KA_RECORD },
    { GDK_KEY_i, KA_INFO }, { 0x10081166, KA_INFO }, { GDK_KEY_x, KA_PIP }, { GDK_KEY_Green, KA_PIP }, { GDK_KEY_w, KA_SWAP }, { GDK_KEY_j, KA_SIDE },
    { GDK_KEY_v, KA_AUDIO }, { GDK_KEY_Yellow, KA_AUDIO }, { GDK_KEY_AudioCycleTrack, KA_AUDIO },
    { GDK_KEY_u, KA_SUBS }, { GDK_KEY_Subtitle, KA_SUBS }, { GDK_KEY_f, KA_FULL }, { GDK_KEY_F11, KA_FULL },
    { GDK_KEY_Escape, KA_BACK }, { GDK_KEY_Back, KA_BACK }, { GDK_KEY_l, KA_LIST },
    { GDK_KEY_p, KA_SETTINGS }, { GDK_KEY_F2, KA_SETTINGS }, { GDK_KEY_t, KA_SIZE },
};

static Row user[128];
static int nuser;

static int def_act(guint id)
{
    for (guint i = 0; i < G_N_ELEMENTS(DEF); i++) if (DEF[i].id == id) return DEF[i].act;
    return KA_NONE;
}

/* Action choisie par l'utilisateur, -1 si la touche garde son rôle d'origine. */
int km_user(guint id)
{
    for (int i = 0; i < nuser; i++) if (user[i].id == id) return user[i].act;
    return -1;
}

int km_act(guint id) { int a = km_user(id); return a >= 0 ? a : def_act(id); }
gboolean km_changed(void) { return nuser > 0; }
const char *km_label(int act) { return T(ACT[act].label); }
gboolean km_repeats(int act) { return act == KA_VOLUP || act == KA_VOLDOWN; }

/* Touche sans nom dans la disposition du clavier (certaines télécommandes) : reconnue par son code. */
guint km_key_id(guint kv, guint code)
{
    return kv && kv != GDK_KEY_VoidSymbol ? gdk_keyval_to_lower(kv) : KM_CODE | code;
}

void km_set(guint id, int act)
{
    for (int i = 0; i < nuser; i++) if (user[i].id == id) { user[i] = user[--nuser]; break; }
    if (act == def_act(id) || nuser >= (int)G_N_ELEMENTS(user)) return;
    user[nuser++] = (Row){ id, act };
}

void km_clear(int act)
{
    for (int i = nuser - 1; i >= 0; i--) if (user[i].act == act) km_set(user[i].id, KA_NONE);
    for (guint i = 0; i < G_N_ELEMENTS(DEF); i++) if (DEF[i].act == act && km_user(DEF[i].id) < 0) km_set(DEF[i].id, KA_NONE);
}

void km_reset(void) { nuser = 0; }

void km_load(GKeyFile *k)
{
    nuser = 0;
    char **keys = g_key_file_get_keys(k, "keys", NULL, NULL);
    for (int i = 0; keys && keys[i] && nuser < (int)G_N_ELEMENTS(user); i++) {
        guint id = (guint)strtoul(keys[i], NULL, 16);
        char *v = g_key_file_get_string(k, "keys", keys[i], NULL);
        for (int a = 0; id && v && a < KA_COUNT; a++) if (!strcmp(v, ACT[a].id) && km_user(id) < 0) { user[nuser++] = (Row){ id, a }; break; }
        g_free(v);
    }
    g_strfreev(keys);
}

void km_save(GKeyFile *k)
{
    for (int i = 0; i < nuser; i++) {
        char key[16];
        g_snprintf(key, sizeof key, "%x", user[i].id);
        g_key_file_set_string(k, "keys", key, ACT[user[i].act].id);
    }
}

/* Nom d'une touche ou d'un bouton, à libérer. */
char *km_name(guint id)
{
    static const char *pad[16] = { "↑", "↓", "←", "→", "Start / Options", "Back / Share", "L3", "R3", "LB / L1", "RB / R1",
                                   "LT / L2", "RT / R2", "A / ✕", "B / ○", "X / □", "Y / △" };
    static const struct { guint id; const char *s; } nm[] = {
        { GDK_KEY_Up, "↑" }, { GDK_KEY_Down, "↓" }, { GDK_KEY_Left, "←" }, { GDK_KEY_Right, "→" }, { GDK_KEY_Return, "Enter" },
        { 0x10081160, "OK" }, { GDK_KEY_Page_Up, "Page ↑" }, { GDK_KEY_Page_Down, "Page ↓" }, { 0x10081192, "CH+" }, { 0x10081193, "CH−" },
        { GDK_KEY_AudioPlay, "Play" }, { GDK_KEY_AudioPause, "Pause" }, { GDK_KEY_AudioStop, "Stop" }, { GDK_KEY_AudioNext, "Next" },
        { GDK_KEY_AudioPrev, "Previous" }, { GDK_KEY_AudioRecord, "Rec" }, { 0x1008116a, "Guide" }, { 0x10081166, "Info" },
        { GDK_KEY_Escape, "Esc" }, { GDK_KEY_Back, "Back" },
    };
    if (id & KM_PAD) { guint n = id & 0xff; return n < 16 ? g_strdup(pad[n]) : TF(S_km_btn, (int)n - 5); }
    if (id & KM_CODE) return g_strdup_printf("%s %u", T(S_km_key), id & 0xffff);
    if (id == GDK_KEY_Red) return g_strdup(T(S_km_red));
    if (id == GDK_KEY_Green) return g_strdup(T(S_km_green));
    if (id == GDK_KEY_Yellow) return g_strdup(T(S_km_yellow));
    if (id == GDK_KEY_Blue) return g_strdup(T(S_km_blue));
    for (guint i = 0; i < G_N_ELEMENTS(nm); i++) if (nm[i].id == id) return g_strdup(nm[i].s);
    char *s = gtk_accelerator_get_label(gdk_keyval_to_upper(id), 0);
    if (s && *s) return s;
    g_free(s);
    return g_strdup_printf("%s %x", T(S_km_key), id);
}

/* Touches d'une action, séparées par des virgules, à libérer. */
char *km_list(int act, gboolean pad)
{
    GString *s = g_string_new(NULL);
    for (guint i = 0; i < G_N_ELEMENTS(DEF) + (guint)nuser; i++) {
        gboolean u = i >= G_N_ELEMENTS(DEF);
        const Row *r = u ? &user[i - G_N_ELEMENTS(DEF)] : &DEF[i];
        if (r->act != act || !!(r->id & KM_PAD) != pad || (!u && km_user(r->id) >= 0)) continue;
        char *n = km_name(r->id);
        g_string_append_printf(s, "%s%s", s->len ? ",  " : "", n);
        g_free(n);
    }
    return g_string_free(s, FALSE);
}
