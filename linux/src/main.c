/*
 * main.c — fenêtre principale : lecture de la chaîne, liste des chaînes, zapping
 * (boutons, clavier, chiffres), HUD, volume, plein écran, image dans l'image,
 * nouvelle tentative si le flux coupe, reprise de la dernière chaîne.
 *                                          (↔ src/vlcmaster.c, src/pip.h, MainActivity.kt)
 */
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "app.h"

App app = { .cur = -1, .last = -1, .pip_idx = -1 };
gboolean hr_debug;

static struct {
    GtkWidget *paned, *side, *list, *count_lbl, *overlay, *frame, *pic, *status, *flash;
    GtkWidget *hud, *hud_title, *hud_prog, *hud_bar, *hud_next, *rec_ind;
    GtkWidget *pip_box, *pip_frame, *pip_pic, *pip_lbl;
    GtkWidget *pip_bar, *pip_name;        /* « ◀ chaîne ▾ ▶ » au survol de l'encart */
    guint pip_bar_id;
    GtkWidget *bar, *chan_lbl, *vol, *btn_mute, *btn_rec, *btn_pip, *btn_lang, *banner;
    GPtrArray *row_thumb;     /* miniature de l'émission en cours, même ordre */
    GtkWidget *list_sw;
    GPtrArray *row_prog;      /* GtkLabel « programme en cours » de chaque ligne */
    GtkWidget *bdg[2];        /* repères « TV » et « PIP » posés sur leurs lignes (♪ = a le son) */
    GtkWidget *cbtn[16];      /* boutons de la barre, à leur numéro : libellé court si la fenêtre est étroite */
    gboolean compact;
    int bar_full;             /* largeur qu'il faut à la barre avec ses libellés complets */
    GtkEventController *bar_mo;
    VideoOut *vo, *pvo;
    guint flash_id, hud_id, retry_id, reset_id, tracks_id, digits_id, peek_id, aspect_id;
    int retries, pip_retries;
    gboolean playing, muted, ui_hidden, peek, selecting;
    char digits[8];
    gint64 guide_try_at;
    gboolean guide_busy, playlist_busy;
    /* filtre par groupe (playlists IPTV) : vis = index des chaînes affichées dans la liste */
    int *vis, nvis;
    const char **grp;         /* group-title (ou GRP_NONE) dans l'ordre d'apparition */
    int *grp_cnt, ngrp;       /* ngrp = 0 : pas de filtre */
    GtkWidget *grp_dd, *pl_dd;
    gboolean grp_lock, pl_lock;
    gboolean nav;             /* choix d'une chaîne aux flèches (OK de la télécommande) */
    guint nav_id;
    int pl_map[NPL];          /* ligne du menu des playlists → playlist */
    char *guide_key;          /* source du guide affiché : « X:adresse XMLTV », « H:tuner » ou "" */
    /* chaîne IPTV muette : média ouvert (Opening) et chaîne jamais lue depuis qu'on l'a choisie */
    gboolean media_up, ever_played;
    gboolean paused;          /* image principale en pause (Espace) */
    GtkWidget *ts_badge;      /* compteur du différé (cliquable : retour au direct) */
    guint ts_id;
} ui;

gint64 now_s(void) { return g_get_real_time() / G_USEC_PER_SEC; }

/* ---- format de l'heure (⚙ Paramètres › Interface) ---------------------------
   Automatique : réglage 12/24 h de GNOME (org.gnome.desktop.interface clock-format) s'il existe,
   sinon format d'heure de la locale (nl_langinfo(T_FMT) : %I, %l ou %r = 12 h). */
gboolean time_12h(void)
{
    if (cfg.time_fmt == 1) return FALSE;
    if (cfg.time_fmt == 2) return TRUE;
    static gboolean checked;
    static GSettings *gnome;
    if (!checked) {
        checked = TRUE;
        GSettingsSchemaSource *src = g_settings_schema_source_get_default();
        GSettingsSchema *sc = src ? g_settings_schema_source_lookup(src, "org.gnome.desktop.interface", TRUE) : NULL;
        if (sc) {
            if (g_settings_schema_has_key(sc, "clock-format")) gnome = g_settings_new("org.gnome.desktop.interface");
            g_settings_schema_unref(sc);
        }
    }
    if (gnome) {
        char *v = g_settings_get_string(gnome, "clock-format");
        gboolean r = !g_strcmp0(v, "12h");
        g_free(v);
        return r;
    }
    return timefmt_is_12h(nl_langinfo(T_FMT));
}

static gboolean month_first(void) { return datefmt_month_first(nl_langinfo(D_FMT)); }

char *hm(gint64 t)
{
    GDateTime *d = g_date_time_new_from_unix_local(t);
    if (!d) return g_strdup("--:--");
    char o[16];
    fmt_hm(g_date_time_get_hour(d), g_date_time_get_minute(d), time_12h(), o, sizeof o);
    g_date_time_unref(d);
    return g_strdup(o);
}

char *dm(gint64 t)
{
    GDateTime *d = g_date_time_new_from_unix_local(t);
    if (!d) return g_strdup("");
    int a = g_date_time_get_day_of_month(d), b = g_date_time_get_month(d);
    char *s = month_first() ? g_strdup_printf("%02d/%02d", b, a) : g_strdup_printf("%02d/%02d", a, b);
    g_date_time_unref(d);
    return s;
}

char *date_hm(gint64 t)
{
    GDateTime *d = g_date_time_new_from_unix_local(t);
    if (!d) return g_strdup("");
    char *x = g_date_time_format(d, "%x"), *h = hm(t);   /* date courte de la locale */
    char *s = g_strdup_printf("%s  %s", x ? x : "", h);
    g_free(x);
    g_free(h);
    g_date_time_unref(d);
    return s;
}

const char *day_name(gint64 t, gboolean abbr)
{
    GDateTime *d = g_date_time_new_from_unix_local(t);
    int w = d ? g_date_time_get_day_of_week(d) % 7 : 0;   /* 0 = dimanche */
    if (d) g_date_time_unref(d);
    return TA(abbr ? A_days_short : A_days)[w];
}

const GuideCh *app_guide_ch(int idx)
{
    if (idx < 0 || idx >= app.ch.n) return NULL;
    int k = app.ch.v[idx].gi;
    return k >= 0 && k < app.guide.n ? &app.guide.ch[k] : NULL;
}

const Prog *app_prog_at(int idx, gint64 t)
{
    if (!cfg.show_guide) return NULL;
    return guide_at(app_guide_ch(idx), t);
}

static char *ch_label(int idx)
{
    const Channel *c = &app.ch.v[idx];
    return *c->num ? g_strdup_printf("%s  %s", c->num, c->name) : g_strdup(c->name);
}

/* ======================================================================= */
/* Messages à l'écran                                                      */
/* ======================================================================= */
static void show_status(const char *msg)
{
    if (hr_debug && msg && *msg) g_message("message à l'écran : %s", msg);
    gtk_label_set_text(GTK_LABEL(ui.status), msg);
    gtk_widget_set_visible(ui.status, msg && *msg);
}

static void hide_status(void) { gtk_widget_set_visible(ui.status, FALSE); }

static gboolean flash_off(gpointer p)
{
    (void)p;
    gtk_widget_set_visible(ui.flash, FALSE);
    ui.flash_id = 0;
    return G_SOURCE_REMOVE;
}

void app_flash(const char *msg)
{
    if (!msg || !*msg) return;
    gtk_label_set_text(GTK_LABEL(ui.flash), msg);
    gtk_widget_set_visible(ui.flash, TRUE);
    if (ui.flash_id) g_source_remove(ui.flash_id);
    ui.flash_id = g_timeout_add(3500, flash_off, NULL);
}

void app_flash_for(const char *msg, int ms)
{
    app_flash(msg);
    if (ui.flash_id) g_source_remove(ui.flash_id);
    ui.flash_id = g_timeout_add(ms, flash_off, NULL);
}

static gboolean hud_off(gpointer p)
{
    (void)p;
    gtk_widget_set_visible(ui.hud, FALSE);
    ui.hud_id = 0;
    return G_SOURCE_REMOVE;
}

static void update_hud(void)
{
    if (app.cur < 0 || app.cur >= app.ch.n) return;
    char *t = ch_label(app.cur);
    gtk_label_set_text(GTK_LABEL(ui.hud_title), t);
    gtk_label_set_text(GTK_LABEL(ui.chan_lbl), t);
    g_free(t);
    gint64 now = now_s();
    const Prog *p = app_prog_at(app.cur, now);
    if (p) {
        char *a = hm(p->start), *b = hm(p->end);
        char *s = g_strdup_printf("%s   %s – %s", p->title, a, b);
        gtk_label_set_text(GTK_LABEL(ui.hud_prog), s);
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(ui.hud_bar),
                                      CLAMP((double)(now - p->start) / (double)MAX(p->end - p->start, 1), 0, 1));
        g_free(s); g_free(a); g_free(b);
    }
    gtk_widget_set_visible(ui.hud_prog, p != NULL);
    gtk_widget_set_visible(ui.hud_bar, p != NULL);
    const GuideCh *gc = cfg.show_guide ? app_guide_ch(app.cur) : NULL;
    const Prog *n = guide_next(gc, p ? p->end : now);
    if (n) {
        char *a = hm(n->start);
        char *s = TF(S_next_prog, a, n->title);
        gtk_label_set_text(GTK_LABEL(ui.hud_next), s);
        g_free(s); g_free(a);
    }
    gtk_widget_set_visible(ui.hud_next, n != NULL);
}

/* HUD pendant secs secondes (⚙ Paramètres : 0 = jamais au changement de chaîne ; la touche I l'affiche 3 s) */
static void show_hud_for(int secs)
{
    if (app.cur < 0) return;
    if (ui.hud_id) { g_source_remove(ui.hud_id); ui.hud_id = 0; }
    if (secs <= 0) { gtk_widget_set_visible(ui.hud, FALSE); return; }
    update_hud();
    gtk_widget_set_visible(ui.hud, TRUE);
    ui.hud_id = g_timeout_add((guint)secs * 1000u, hud_off, NULL);
}

static void show_hud(void) { show_hud_for(cfg.hud_secs); }

/* ======================================================================= */
/* Lecture                                                                  */
/* ======================================================================= */
libvlc_media_t *app_new_media(const char *url, gboolean small)
{
    libvlc_media_t *m = g_str_has_prefix(url, "/") ? libvlc_media_new_path(app.vlc, url)
                                                   : libvlc_media_new_location(app.vlc, url);
    if (!m) return NULL;
    char opt[64];
    g_snprintf(opt, sizeof opt, ":network-caching=%d", cfg.caching);
    libvlc_media_add_option(m, opt);
    libvlc_media_add_option(m, cfg.hw ? ":avcodec-hw=any" : ":avcodec-hw=none");
    if (small) libvlc_media_add_option(m, ":avcodec-skiploopfilter=4");   /* petite image : décodage allégé */
    return m;
}

void app_apply_deinterlace(libvlc_media_player_t *mp)
{
    libvlc_video_set_deinterlace(mp, strcmp(cfg.deint, "off") ? cfg.deint : NULL);
}

libvlc_media_player_t *app_sound_player(void)
{
    return app.sound_on_pip && app.pip_idx >= 0 ? app.pip : app.mp;
}

static void apply_volume(void)
{
    int v = ui.muted ? 0 : cfg.volume;
    if (app.mp) libvlc_audio_set_volume(app.mp, app.sound_on_pip && app.pip_idx >= 0 ? 0 : v);
    if (app.pip && app.pip_idx >= 0) libvlc_audio_set_volume(app.pip, app.sound_on_pip ? v : 0);
    /* synchro audio (⚙ Paramètres), en microsecondes pour libVLC */
    if (app.mp) libvlc_audio_set_delay(app.mp, (int64_t)cfg.audio_delay * 1000);
    if (app.pip && app.pip_idx >= 0) libvlc_audio_set_delay(app.pip, (int64_t)cfg.audio_delay * 1000);
    gtk_button_set_label(GTK_BUTTON(ui.btn_mute), T(ui.muted ? S_btn_muted : S_btn_sound));
    if (ABS(gtk_range_get_value(GTK_RANGE(ui.vol)) - cfg.volume) > 0.5) {
        ui.selecting = TRUE;
        gtk_range_set_value(GTK_RANGE(ui.vol), cfg.volume);
        ui.selecting = FALSE;
    }
}

static void change_volume(int delta)
{
    ui.muted = FALSE;
    cfg.volume = CLAMP(cfg.volume + delta, 0, 150);
    apply_volume();
    char *s = TF(S_volume_pct, cfg.volume);
    app_flash(s);
    g_free(s);
}

static void toggle_mute(void)
{
    ui.muted = !ui.muted;
    apply_volume();
    app_flash(T(ui.muted ? S_muted : S_unmuted));
}

/* ---- liste affichée : filtre par groupe, liens web masqués (comme Windows 3.11) ---- */
static int vis_pos(int idx)
{
    for (int k = 0; k < ui.nvis; k++)
        if (ui.vis[k] == idx) return k;
    return -1;
}

/* pays de l'utilisateur (« FR » de fr_FR.UTF-8), pour le premier choix de groupe et le guide XMLTV */
const char *user_country(void)
{
    static char cc[3];
    const char *l = setlocale(LC_MESSAGES, NULL);
    if (!l || !strchr(l, '_')) l = g_getenv("LC_ALL");
    if (!l || !strchr(l, '_')) l = g_getenv("LANG");
    const char *u = l ? strchr(l, '_') : NULL;
    if (u && g_ascii_isalpha(u[1]) && g_ascii_isalpha(u[2])) {
        cc[0] = g_ascii_toupper(u[1]);
        cc[1] = g_ascii_toupper(u[2]);
        cc[2] = 0;
        return cc;
    }
    return "";
}

static const char *cfg_group_key(void) { return !strcmp(cfg.group, ":none:") ? GRP_NONE : cfg.group; }

static gboolean group_filter_on(void) { return ui.ngrp > 0 && *cfg.group && strcmp(cfg.group, "*") != 0; }

/* Groupes de la playlist ; groupe retenu introuvable (ou premier chargement) → celui du pays de l'utilisateur. */
static void rebuild_groups(void)
{
    free(ui.grp);
    free(ui.grp_cnt);
    ui.grp = NULL;
    ui.grp_cnt = NULL;
    ui.ngrp = playlist_groups(&app.ch, cfg.show_web, &ui.grp, &ui.grp_cnt);
    if (!ui.ngrp || !strcmp(cfg.group, "*")) return;
    const char *want = cfg_group_key();
    for (int k = 0; *want && k < ui.ngrp; k++)
        if (!strcmp(ui.grp[k], want)) return;
    const char *g = group_for_country(&app.ch, cfg.show_web, user_country());
    cfg_set(&cfg.group, g ? g : "");
}

static void rebuild_visible(void)
{
    g_free(ui.vis);
    ui.vis = g_new(int, MAX(app.ch.n, 1));
    ui.nvis = 0;
    const char *want = group_filter_on() ? cfg_group_key() : NULL;
    for (int i = 0; i < app.ch.n; i++) {
        if (!ch_listed(&app.ch.v[i], cfg.show_web)) continue;
        if (want && strcmp(ch_group_key(&app.ch.v[i]), want)) continue;
        ui.vis[ui.nvis++] = i;
    }
}

static void fill_group_dd(void)
{
    ui.grp_lock = TRUE;
    GtkStringList *sl = gtk_string_list_new(NULL);
    int total = 0, sel = 0;
    for (int k = 0; k < ui.ngrp; k++) total += ui.grp_cnt[k];
    char *s = TF(S_all_channels, total);
    gtk_string_list_append(sl, s);
    g_free(s);
    const char *want = group_filter_on() ? cfg_group_key() : NULL;
    for (int k = 0; k < ui.ngrp; k++) {
        const char *name = strcmp(ui.grp[k], GRP_NONE) ? ui.grp[k] : T(S_no_group);
        s = g_strdup_printf("%s (%d)", name, ui.grp_cnt[k]);
        gtk_string_list_append(sl, s);
        g_free(s);
        if (want && !strcmp(ui.grp[k], want)) sel = k + 1;
    }
    gtk_drop_down_set_model(GTK_DROP_DOWN(ui.grp_dd), G_LIST_MODEL(sl));
    g_object_unref(sl);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui.grp_dd), (guint)sel);
    gtk_widget_set_visible(ui.grp_dd, ui.ngrp > 0);
    ui.grp_lock = FALSE;
}

static void build_list(void);
static void ts_badge_update(void);
static void fill_pl_dd(void);

static void select_pos(int pos);
static void select_row(int idx)
{
    if (!ui.nav) select_pos(idx >= 0 ? vis_pos(idx) : -1);   /* choix aux flèches en cours : on n'y touche pas */
}

static void select_pos(int pos)
{
    GtkListBoxRow *r = pos >= 0 ? gtk_list_box_get_row_at_index(GTK_LIST_BOX(ui.list), pos) : NULL;
    ui.selecting = TRUE;
    if (r) {
        gtk_list_box_select_row(GTK_LIST_BOX(ui.list), r);
        /* fait défiler la liste jusqu'à la chaîne */
        GtkWidget *sw = gtk_widget_get_ancestor(ui.list, GTK_TYPE_SCROLLED_WINDOW);
        graphene_rect_t b;
        if (sw && gtk_widget_compute_bounds(GTK_WIDGET(r), ui.list, &b)) {
            GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
            double top = gtk_adjustment_get_value(a), page = gtk_adjustment_get_page_size(a);
            if (b.origin.y < top) gtk_adjustment_set_value(a, b.origin.y);
            else if (b.origin.y + b.size.height > top + page) gtk_adjustment_set_value(a, b.origin.y + b.size.height - page);
        }
    } else gtk_list_box_unselect_all(GTK_LIST_BOX(ui.list));
    ui.selecting = FALSE;
}

static void update_badges(void);

static void update_rec_ui(void)
{
    int n = rec_active_count();
    if (n > 1) {
        char *s = g_strdup_printf("%s ×%d", T(S_rec_indicator), n);
        gtk_label_set_text(GTK_LABEL(ui.rec_ind), s);
        g_free(s);
    } else gtk_label_set_text(GTK_LABEL(ui.rec_ind), T(S_rec_indicator));
    gtk_widget_set_visible(ui.rec_ind, n > 0);
    gboolean on = app.cur >= 0 && app.cur < app.ch.n && rec_is_recording(app.ch.v[app.cur].url);
    if (on) gtk_widget_add_css_class(ui.btn_rec, "recording");
    else gtk_widget_remove_css_class(ui.btn_rec, "recording");
}

void app_rec_changed(void) { update_rec_ui(); sched_power(); }

/* Chaîne chiffrée choisie : message, sans toucher à ce qui est regardé. */
gboolean app_drm_refuse(int idx)
{
    if (idx < 0 || idx >= app.ch.n || !app.ch.v[idx].drm) return FALSE;
    app_flash_for(T(S_drm_locked), 5000);
    select_row(app.cur);
    return TRUE;
}

static void play_ex(int idx, gboolean from_retry)
{
    if (idx < 0 || idx >= app.ch.n || !app.mp || app_drm_refuse(idx)) return;
    if (!from_retry) {
        ui.retries = 0;
        ui.ever_played = FALSE;
        if (app.cur != idx && app.cur >= 0) app.last = app.cur;
    }
    ui.media_up = FALSE;
    app.cur = idx;
    app.live_paused = FALSE;
    if (ui.retry_id) { g_source_remove(ui.retry_id); ui.retry_id = 0; }
    const Channel *c = &app.ch.v[idx];
    cfg_set(&cfg.last_channel, c->url);
    /* son AC-4 (ATSC 3.0) : relais ffmpeg, sauf si la chaîne est en cours d'enregistrement converti
       (l'image lit alors ce fichier, déjà en AC-3 : un seul tuner, un seul ffmpeg) */
    char *relay = NULL;
    if (rec_conv_tap(c->url)) ac4_stop(FALSE);
    else relay = ac4_play_url(c->url, FALSE);
    if (relay && hr_debug) g_message("relais AC-4 : %s → %s", c->name, relay);
    char *tsu = ts_play_url(relay ? relay : c->url);   /* pause en différé : flux du tuner mis en mémoire */
    libvlc_media_t *m = app_new_media(tsu ? tsu : relay ? relay : c->url, FALSE);
    g_free(relay);
    g_free(tsu);
    ui.paused = FALSE;
    ts_badge_update();
    if (!m) return;
    libvlc_media_player_set_media(app.mp, m);
    video_set_media(ui.vo, m);
    libvlc_media_release(m);
    app_apply_deinterlace(app.mp);
    libvlc_media_player_play(app.mp);
    ui.playing = TRUE;
    if (!from_retry) {
        char *s = TF(S_opening, c->name);
        show_status(s);
        g_free(s);
        cfg_save();
    }
    select_row(idx);
    update_badges();
    show_hud();
    update_rec_ui();
}

void app_play(int idx) { play_ex(idx, FALSE); }

static void refresh_list_progs(void);

/* Format de l'heure changé : toutes les heures affichées sont refaites. */
void app_time_format_changed(void)
{
    refresh_list_progs();
    update_hud();
    guide_window_refresh();
    recordings_window_refresh();
}

void app_play_restart(void)
{
    if (app.cur >= 0 && app.mp) play_ex(app.cur, TRUE);
}

/* Enregistrement de la chaîne regardée : l'image passe sur le fichier de l'enregistrement (timeshift.c),
   ce qui libère son tuner.  Avec le relais AC-4, seulement si l'enregistrement est converti (sinon muet). */
void app_rec_started(int idx, gboolean conv)
{
    if (idx != app.cur || !app.mp || !ui.playing || app.live_paused || (ac4_active(FALSE) && !conv)) return;
    if (hr_debug) g_message("enregistrement de la chaîne regardée : l'image lit l'enregistrement (un seul tuner)");
    play_ex(idx, FALSE);
}

/* Fin d'un enregistrement converti de la chaîne regardée : le tuner seul serait muet, le relais reprend. */
void app_rec_conv_ended(const char *url)
{
    if (app.cur < 0 || app.cur >= app.ch.n || !app.mp || !ui.playing || app.live_paused) return;
    if (strcmp(app.ch.v[app.cur].url, url) || !ac4_rec_convert(url)) return;
    if (hr_debug) g_message("fin de l'enregistrement converti de la chaîne regardée : le relais AC-4 reprend");
    play_ex(app.cur, FALSE);
}

void app_play_url(const char *url)
{
    int i = playlist_find_url(&app.ch, url);
    if (i >= 0) app_play(i);
}

static void zap(int d)
{
    if (!ui.nvis) return;
    int p = vis_pos(app.cur);
    p = p < 0 ? (d > 0 ? 0 : ui.nvis - 1) : (p + d + ui.nvis) % ui.nvis;
    for (int k = 0; k < ui.nvis && app.ch.v[ui.vis[p]].drm; k++) p = (p + d + ui.nvis) % ui.nvis;
    app_play(ui.vis[p]);
}

/* ---- pause (Espace) et pause en différé : compteur, retour au direct (D) ---- */
static void ts_badge_update(void)
{
    if (!ui.ts_badge) return;
    gint64 d = ts_delay_ms();
    gboolean show = ts_active() && (ts_paused() || d >= 1000);
    gtk_widget_set_visible(ui.ts_badge, show);
    gtk_widget_set_margin_top(ui.rec_ind, show ? 60 : 14);         /* « ● ENR » sous le compteur */
    if (!show) return;
    char *t = ts_fmt(d);
    char *s = TF(ts_paused() ? S_ts_badge_paused : S_ts_badge_live, t);
    gtk_button_set_label(GTK_BUTTON(ui.ts_badge), s);
    g_free(s);
    g_free(t);
    if (ts_paused()) gtk_widget_add_css_class(ui.ts_badge, "paused");
    else gtk_widget_remove_css_class(ui.ts_badge, "paused");
}

/* Toutes les 500 ms pendant une pause ou un différé : compteur, limite de 30 min. */
static gboolean ts_tick(gpointer p)
{
    (void)p;
    if (!ts_active()) { ui.ts_id = 0; ts_badge_update(); return G_SOURCE_REMOVE; }
    if (ts_max_reached()) {
        ui.paused = FALSE;
        if (app.mp) libvlc_media_player_set_pause(app.mp, 0);
        app_flash(T(S_ts_max));
    }
    ts_badge_update();
    if (!ts_paused() && ts_delay_ms() < 1000) { ui.ts_id = 0; return G_SOURCE_REMOVE; }
    return G_SOURCE_CONTINUE;
}

/* Pause / reprise ; relance la lecture si elle était arrêtée. */
static void toggle_pause(void)
{
    if (!app.mp || app.cur < 0 || app.live_paused) return;
    if (!ui.playing) { app_play(app.cur); return; }
    ui.paused = !ui.paused;
    ts_on_pause(ui.paused);                     /* différé : début / fin de la pause */
    libvlc_media_player_set_pause(app.mp, ui.paused);
    app_flash(ui.paused ? T(S_paused) : "▶");
    if (ts_active() && !ui.ts_id) ui.ts_id = g_timeout_add(500, ts_tick, NULL);
    ts_badge_update();
}

/* Retour au direct : nouvelle connexion, donc nouveau flux et segments effacés. */
static void ts_live(void)
{
    if (!ts_active() || (!ts_paused() && ts_delay_ms() < 1000)) return;
    app_play_restart();
    app_flash(T(S_ts_back_live));
}

static void on_ts_badge(GtkButton *b, gpointer ud) { (void)b; (void)ud; ts_live(); }
static void act_live(gpointer p) { (void)p; ts_live(); }

static void stop_main(void)
{
    ui.playing = FALSE;
    ui.paused = FALSE;
    ts_reset();
    ts_badge_update();
    if (ui.retry_id) { g_source_remove(ui.retry_id); ui.retry_id = 0; }
    if (app.mp) libvlc_media_player_stop(app.mp);
    ac4_stop(FALSE);
    video_clear(ui.vo);
}

/* S : arrêt de la lecture (l'image s'efface ; Espace ou double-clic sur une chaîne pour reprendre). */
static void stop_user(void)
{
    if (!app.mp || app.cur < 0 || app.live_paused || !ui.playing) return;
    stop_main();
    show_status(T(S_stopped_msg));
}

static void act_stop(gpointer p) { (void)p; stop_user(); }

static void stop_pip(void);

/* Arrêt auto : tout s'arrête, sauf les enregistrements. */
void app_stop_all(void)
{
    stop_pip();
    stop_main();
    show_status(T(S_stopped_msg));
}

gboolean app_is_playing(void) { return ui.playing; }
static void resume_pip(void);

void app_pause_live(gboolean pause)
{
    if (pause) {
        stop_main();
        stop_pip();
        app.live_paused = TRUE;
    } else if (app.live_paused) {
        app.live_paused = FALSE;
        if (app.cur >= 0) { app_play(app.cur); resume_pip(); }
    }
}

static gboolean retry_cb(gpointer p)
{
    (void)p;
    ui.retry_id = 0;
    if (ui.playing && app.cur >= 0) play_ex(app.cur, TRUE);
    return G_SOURCE_REMOVE;
}

/* Le flux a coupé : nouvelle tentative (délai croissant). */
/* Flux d'un tuner (HDHomeRun : port 5004, ou même machine que la lineup) : on insiste, le tuner peut être
   occupé un instant.  Chaîne IPTV jamais lue : son flux est arrêté ou réservé à un autre pays, inutile d'insister. */
static gboolean tuner_stream(const char *url)
{
    if (strstr(url, ":5004/auto/")) return TRUE;
    GUri *a = g_uri_parse(url, G_URI_FLAGS_NONE, NULL), *b = g_uri_parse(cfg.playlist_url, G_URI_FLAGS_NONE, NULL);
    gboolean same = a && b && g_uri_get_host(a) && g_uri_get_host(b) && !g_ascii_strcasecmp(g_uri_get_host(a), g_uri_get_host(b));
    if (a) g_uri_unref(a);
    if (b) g_uri_unref(b);
    return same;
}

static void schedule_retry(void)
{
    if (ui.retry_id) return;
    if (!ui.ever_played && app.cur >= 0 && !tuner_stream(app.ch.v[app.cur].url)) {
        stop_main();
        show_status(T(S_iptv_dead));
        return;
    }
    char *why = ac4_active(FALSE) ? ac4_fail_text(FALSE) : NULL;      /* relais AC-4 : la cause donnée par ffmpeg */
    if (ui.retries >= 12) {
        char *s = why ? g_strdup(why) : TF(S_cannot_play, app.cur >= 0 ? app.ch.v[app.cur].name : "");
        show_status(s);
        g_free(s);
        g_free(why);
        ui.playing = FALSE;
        return;
    }
    ui.retries++;
    char *r = TF(S_retrying, ui.retries);
    char *s = why ? g_strdup_printf("%s\n%s", why, r) : g_strdup(r);
    show_status(s);
    g_free(s);
    g_free(r);
    g_free(why);
    ui.retry_id = g_timeout_add(1500 * MIN(ui.retries, 6), retry_cb, NULL);
}

static gboolean reset_retries(gpointer p)
{
    (void)p;
    ui.retries = 0;
    ui.reset_id = 0;
    return G_SOURCE_REMOVE;
}

static gboolean tracks_cb(gpointer p)
{
    (void)p;
    ui.tracks_id = 0;
    tracks_apply_prefs(app.mp);
    if (app.pip_idx >= 0) tracks_apply_prefs(app.pip);
    return G_SOURCE_REMOVE;
}

static void schedule_tracks(void)
{
    if (ui.tracks_id) g_source_remove(ui.tracks_id);
    ui.tracks_id = g_timeout_add(600, tracks_cb, NULL);
}

static void fit_refresh(void);             /* fenêtre aux proportions de l'image, plus bas */

static gboolean aspect_cb(gpointer p)
{
    (void)p;
    ui.aspect_id = 0;
    video_update_aspect(ui.vo);
    fit_refresh();
    if (app.pip_idx >= 0) video_update_aspect(ui.pvo);
    return G_SOURCE_REMOVE;
}

/* ---- événements libVLC (thread de VLC → boucle GTK) ---------------------- */
typedef struct { int pip; int type; } VEv;

static gboolean pip_retry_cb(gpointer p)
{
    (void)p;
    if (app.pip_idx >= 0) app_start_pip(app.pip_idx);
    return G_SOURCE_REMOVE;
}

static gboolean on_vlc_event(gpointer p)
{
    VEv *e = p;
    if (hr_debug) g_message("libVLC %s : événement 0x%x", e->pip ? "encart" : "principal", e->type);
    if (!e->pip && ac4_active(FALSE)) {                 /* relais AC-4 : tout ce que fait libVLC va au journal */
        const char *nm = e->type == libvlc_MediaPlayerOpening ? "Opening" : e->type == libvlc_MediaPlayerPlaying ? "Playing" :
                         e->type == libvlc_MediaPlayerVout ? "Vout" : e->type == libvlc_MediaPlayerESAdded ? "ESAdded" :
                         e->type == libvlc_MediaPlayerStopped ? "Stopped" : e->type == libvlc_MediaPlayerEncounteredError ? "Error" :
                         e->type == libvlc_MediaPlayerEndReached ? "EndReached" : "?";
        ac4_log("libVLC : %s (essai %d)", nm, ui.retries);
    }
    if (!e->pip) {
        libvlc_state_t st = app.mp ? libvlc_media_player_get_state(app.mp) : libvlc_Stopped;
        switch (e->type) {
        case libvlc_MediaPlayerOpening:
            ui.media_up = TRUE;
            break;
        case libvlc_MediaPlayerStopped:
            /* arrêt inattendu pendant la lecture (flux IPTV coupé par le serveur) : comme une erreur */
            if (ui.playing && ui.media_up && st == libvlc_Stopped) { ui.media_up = FALSE; schedule_retry(); }
            break;
        case libvlc_MediaPlayerPlaying:
            ui.ever_played = TRUE;
            hide_status();
            if (ui.reset_id) g_source_remove(ui.reset_id);
            ui.reset_id = g_timeout_add_seconds(15, reset_retries, NULL);
            schedule_tracks();
            apply_volume();
            ac4_on_playing();          /* son AC-4 (ATSC 3.0) illisible par VLC ? */
            break;
        case libvlc_MediaPlayerVout:
            hide_status();
            video_update_aspect(ui.vo);
            fit_refresh();
            if (!ui.aspect_id) ui.aspect_id = g_timeout_add(2000, aspect_cb, NULL);
            break;
        case libvlc_MediaPlayerESAdded:
            schedule_tracks();
            break;
        case libvlc_MediaPlayerEncounteredError:
        case libvlc_MediaPlayerEndReached:
            /* ignoré si un autre média est déjà en cours d'ouverture (zapping rapide) */
            if (ui.playing && (st == libvlc_Error || st == libvlc_Ended || st == libvlc_Stopped)) schedule_retry();
            break;
        }
    } else if (app.pip_idx >= 0) {
        switch (e->type) {
        case libvlc_MediaPlayerPlaying:
            ui.pip_retries = 0;
            apply_volume();
            ac4_on_pip_playing();      /* son AC-4 (ATSC 3.0) illisible par VLC ? */
            if (app.sound_on_pip) schedule_tracks();
            break;
        case libvlc_MediaPlayerVout:
            video_update_aspect(ui.pvo);
            break;
        case libvlc_MediaPlayerESAdded:
            if (app.sound_on_pip) schedule_tracks();
            break;
        case libvlc_MediaPlayerEncounteredError:
        case libvlc_MediaPlayerEndReached:
            if (app.sound_on_pip && ac4_active(TRUE)) {        /* la cause donnée par ffmpeg */
                char *why = ac4_fail_text(TRUE);
                if (why) app_flash_for(why, 8000);
                g_free(why);
            }
            if (ui.pip_retries++ < 8) g_timeout_add(2000, pip_retry_cb, NULL);
            break;
        }
    }
    g_free(e);
    return G_SOURCE_REMOVE;
}

static void vlc_event(const libvlc_event_t *ev, void *ud)
{
    VEv *e = g_new(VEv, 1);
    e->pip = GPOINTER_TO_INT(ud);
    e->type = ev->type;
    g_idle_add(on_vlc_event, e);
}

static void attach_events(libvlc_media_player_t *mp, int pip)
{
    libvlc_event_manager_t *em = libvlc_media_player_event_manager(mp);
    const libvlc_event_type_t types[] = { libvlc_MediaPlayerOpening, libvlc_MediaPlayerPlaying, libvlc_MediaPlayerVout,
                                          libvlc_MediaPlayerESAdded, libvlc_MediaPlayerStopped,
                                          libvlc_MediaPlayerEncounteredError, libvlc_MediaPlayerEndReached };
    for (size_t i = 0; i < G_N_ELEMENTS(types); i++) libvlc_event_attach(em, types[i], vlc_event, GINT_TO_POINTER(pip));
}

/* ======================================================================= */
/* Image dans l'image (encart)                                             */
/* ======================================================================= */
/* Deux images côte à côte (J) plutôt qu'un encart : une moitié de la zone chacune. */
static gboolean side_shown(void) { return cfg.pip_side && app.pip_idx >= 0; }

static void css_class(GtkWidget *w, const char *c, gboolean on)
{
    if (on) gtk_widget_add_css_class(w, c);
    else gtk_widget_remove_css_class(w, c);
}

static void update_pip_border(void)
{
    css_class(ui.pip_box, "active", app.sound_on_pip);
    css_class(ui.frame, "sideimg", side_shown());
    css_class(ui.frame, "active", side_shown() && !app.sound_on_pip);
}

/* Place de l'image principale (à gauche) et de la seconde (à droite) en côte à côte ; sinon, règles habituelles. */
static gboolean on_side_position(GtkOverlay *o, GtkWidget *w, GdkRectangle *r, gpointer ud)
{
    (void)ud;
    if (!side_shown() || (w != ui.frame && w != ui.pip_box)) return FALSE;
    int W = gtk_widget_get_width(GTK_WIDGET(o)), H = gtk_widget_get_height(GTK_WIDGET(o)), b = 4;   /* liseré : 2 px de chaque côté */
    int cw = W / 2, ch = (cw - b) * 9 / 16 + b;
    if (ch > H) { ch = H; cw = (ch - b) * 16 / 9 + b; }
    r->width = MAX(cw, 1);
    r->height = MAX(ch, 1);
    r->x = w == ui.frame ? W / 2 - cw : W / 2;
    r->y = (H - ch) / 2;
    return TRUE;
}

static GtkWidget *bar_sw;
static gboolean auto_bar(void);

static void place_pip(void)
{
    int c = cfg.pip_corner, m = side_shown() ? 0 : 16;
    gtk_widget_set_margin_start(ui.pip_box, m);
    gtk_widget_set_margin_end(ui.pip_box, m);
    gtk_widget_set_margin_top(ui.pip_box, m);
    int bh = 0;                                            /* barre passagère : l'encart se place au-dessus */
    if (bar_sw && m && ui.peek && auto_bar()) gtk_widget_measure(bar_sw, GTK_ORIENTATION_VERTICAL, -1, NULL, &bh, NULL, NULL);
    gtk_widget_set_margin_bottom(ui.pip_box, m + bh);
    if (side_shown()) gtk_widget_set_size_request(ui.pip_box, -1, -1);
    gboolean fill = side_shown();                       /* sinon l'image se réduit à un coin de sa moitié */
    gtk_widget_set_halign(ui.pip_box, fill ? GTK_ALIGN_FILL : c % 2 == 0 ? GTK_ALIGN_START : GTK_ALIGN_END);
    gtk_widget_set_valign(ui.pip_box, fill ? GTK_ALIGN_FILL : c < 2 ? GTK_ALIGN_START : GTK_ALIGN_END);
    gtk_widget_queue_allocate(ui.overlay);
}

static void bar_compact(void);

/* Encart <-> côte à côte : nouvelle place des images, puis proportions de la fenêtre si elle est ajustée. */
static void side_layout(void)
{
    place_pip();
    update_pip_border();
    if (cfg.pip_side) fit_refresh();
}

static gboolean pip_size_cb(gpointer p)
{
    (void)p;
    int w = gtk_widget_get_width(ui.overlay);
    bar_compact();
    if (side_shown()) {
        static int lw, lh;
        int a = gtk_widget_get_width(ui.frame), b = gtk_widget_get_width(ui.pip_box), h = gtk_widget_get_height(ui.pip_box);
        if (hr_debug && (a != lw || h != lh)) { lw = a; lh = h; g_message("côte à côte : %d et %d px de large, %d de haut, sur %d", a, b, h, w); }
    } else if (w > 0) {
        int pw = MAX(160, w * cfg.pip_size / 100), ph = pw * 9 / 16;
        int cw, ch;
        gtk_widget_get_size_request(ui.pip_box, &cw, &ch);
        if (cw != pw || ch != ph) gtk_widget_set_size_request(ui.pip_box, pw, ph);
        else if (hr_debug && app.pip_idx >= 0) {
            static int lw;
            int bw = gtk_widget_get_width(ui.pip_box);
            if (bw > 0 && bw != lw) { lw = bw; g_message("encart : %d px sur %d (%d %% demandés)", bw, w, cfg.pip_size); }
        }
    }
    return G_SOURCE_CONTINUE;
}

void app_start_pip(int idx)
{
    if (idx < 0 || idx >= app.ch.n || !app.pip || app_drm_refuse(idx)) return;
    gboolean fresh = app.pip_idx != idx, opened = app.pip_idx < 0;
    app.pip_idx = idx;
    if (fresh) {
        ui.pip_retries = 0;
        cfg.pip_on = TRUE;                        /* rouvert au prochain démarrage */
        cfg_set(&cfg.pip_last, app.ch.v[idx].url);
        cfg_save();
    }
    /* son AC-4 : converti seulement si c'est cette image qu'on écoute */
    char *relay = NULL;
    if (app.sound_on_pip) relay = ac4_play_url(app.ch.v[idx].url, TRUE);
    else ac4_stop(TRUE);
    libvlc_media_t *m = app_new_media(relay ? relay : app.ch.v[idx].url, !cfg.pip_side);
    g_free(relay);
    if (!m) return;
    video_set_max_h(ui.pvo, cfg.pip_side ? 1080 : 360);      /* petit encart : image réduite au décodage */
    libvlc_media_player_set_media(app.pip, m);
    video_set_media(ui.pvo, m);
    libvlc_media_release(m);
    app_apply_deinterlace(app.pip);
    libvlc_audio_set_volume(app.pip, 0);
    libvlc_media_player_play(app.pip);
    char *l = ch_label(idx);
    gtk_label_set_text(GTK_LABEL(ui.pip_lbl), l);
    gtk_label_set_text(GTK_LABEL(ui.pip_name), l);
    g_free(l);
    gtk_widget_set_visible(ui.pip_box, TRUE);
    if (opened) side_layout();
    apply_volume();
    update_pip_border();
    update_badges();
}

/* Encart laissé ouvert : rouvert (démarrage, playlist rechargée, retour d'un enregistrement). */
static void resume_pip(void)
{
    if (!cfg.pip_on || app.pip_idx >= 0 || !app.pip || app.cur < 0) return;
    int i = playlist_find_url(&app.ch, cfg.pip_last);
    if (i < 0 || i == app.cur || app.ch.v[i].hidden) return;
    g_message("encart rouvert : %s", app.ch.v[i].name);
    app_start_pip(i);
}

static void stop_pip(void)
{
    if (app.pip_idx < 0) return;
    app.pip_idx = -1;
    if (app.pip) libvlc_media_player_stop(app.pip);
    ac4_stop(TRUE);
    video_clear(ui.pvo);
    gtk_widget_set_visible(ui.pip_box, FALSE);
    if (app.sound_on_pip) app.sound_on_pip = FALSE;
    side_layout();
    apply_volume();
    update_badges();
}

/* Le son suit l'image choisie. */
static void set_sound(gboolean on_pip)
{
    if (app.pip_idx < 0) on_pip = FALSE;
    app.sound_on_pip = on_pip;
    apply_volume();
    update_pip_border();
    update_badges();
    app_flash(T(side_shown() ? (on_pip ? S_side_sound_right : S_side_sound_left) : on_pip ? S_pip_sound_pip : S_pip_sound_main));
    schedule_tracks();
    if (on_pip) ac4_pip_check();
}

/* Menu d'un bouton de la barre : sur le bouton, ou à l'endroit de la souris quand la barre est masquée. */
static GtkWidget *menu_anchor(GtkWidget *btn) { return gtk_widget_get_mapped(btn) ? btn : ui.overlay; }

static void on_pip_pick(gpointer p) { app_start_pip(GPOINTER_TO_INT(p) - 1); }

static void channel_chooser(GtkWidget *anchor, MenuFn fn)
{
    GtkWidget *m = menu_new(anchor);
    for (int k = 0; k < ui.nvis; k++) {
        int i = ui.vis[k];
        char *l = ch_label(i);
        menu_add(m, l, fn, GINT_TO_POINTER(i + 1), NULL);
        g_free(l);
    }
    menu_popup(m);
}

/* ---- encart à la souris : barre de chaînes et déplacement ---- */
/* Chaîne précédente ou suivante dans l'encart, sans toucher au son ; celle de l'image principale est sautée.   (↔ PipZap) */
static void pip_zap(int d)
{
    if (app.pip_idx < 0 || ui.nvis <= 0) return;
    int p = -1;
    for (int k = 0; k < ui.nvis; k++) if (ui.vis[k] == app.pip_idx) p = k;
    if (p < 0) p = d > 0 ? -1 : 0;
    for (int k = 0; k < ui.nvis; k++) {
        p = (p + d + ui.nvis) % ui.nvis;
        if (ui.vis[p] != app.cur && !app.ch.v[ui.vis[p]].drm) break;
    }
    if (ui.vis[p] != app.pip_idx) app_start_pip(ui.vis[p]);
}

static gboolean pip_bar_off(gpointer p)
{
    (void)p;
    ui.pip_bar_id = 0;
    gtk_widget_set_visible(ui.pip_bar, FALSE);
    gtk_widget_set_visible(ui.pip_lbl, TRUE);
    return G_SOURCE_REMOVE;
}

/* Montre la barre, cachée 2,5 s après le dernier mouvement. */
static void pip_bar_wake(void)
{
    if (ui.pip_bar_id) g_source_remove(ui.pip_bar_id);
    ui.pip_bar_id = g_timeout_add(2500, pip_bar_off, NULL);
    gtk_widget_set_visible(ui.pip_bar, TRUE);
    gtk_widget_set_visible(ui.pip_lbl, FALSE);             /* le nom est dans la barre */
}

static struct { gboolean on; double x0, y0; } pdrag;       /* encart tiré ; point saisi, dans l'encart */

static void on_pip_motion(GtkEventControllerMotion *c, double x, double y, gpointer ud)
{
    (void)c; (void)ud;
    static double lx = -1, ly = -1;
    if (pdrag.on || (ABS(x - lx) < 1 && ABS(y - ly) < 1)) return;
    lx = x; ly = y;
    pip_bar_wake();
}

static void on_pip_step(GtkButton *b, gpointer ud) { (void)b; pip_bar_wake(); pip_zap(GPOINTER_TO_INT(ud)); }
static void on_pip_name(GtkButton *b, gpointer ud) { (void)b; (void)ud; channel_chooser(ui.pip_box, on_pip_pick); }

static void on_pip_drag_begin(GtkGestureDrag *g, double x, double y, gpointer ud)
{
    (void)ud;
    pdrag.on = FALSE;
    pdrag.x0 = x;
    pdrag.y0 = y;
    if (side_shown()) gtk_gesture_set_state(GTK_GESTURE(g), GTK_EVENT_SEQUENCE_DENIED);
}

static void on_pip_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer ud)
{
    (void)ud;
    if (!pdrag.on) {
        if (ABS(ox) < 8 && ABS(oy) < 8) return;            /* simple clic : le son */
        pdrag.on = TRUE;
        gtk_gesture_set_state(GTK_GESTURE(g), GTK_EVENT_SEQUENCE_CLAIMED);
        gtk_widget_set_cursor_from_name(ui.pip_box, "grabbing");
        gtk_widget_set_halign(ui.pip_box, GTK_ALIGN_START);
        gtk_widget_set_valign(ui.pip_box, GTK_ALIGN_START);
    }
    graphene_point_t in = GRAPHENE_POINT_INIT((float)(pdrag.x0 + ox), (float)(pdrag.y0 + oy)), out;
    if (!gtk_widget_compute_point(ui.pip_box, ui.overlay, &in, &out)) return;
    int mx = gtk_widget_get_width(ui.overlay) - gtk_widget_get_width(ui.pip_box);
    int my = gtk_widget_get_height(ui.overlay) - gtk_widget_get_height(ui.pip_box);
    gtk_widget_set_margin_end(ui.pip_box, 0);
    gtk_widget_set_margin_bottom(ui.pip_box, 0);
    gtk_widget_set_margin_start(ui.pip_box, CLAMP((int)(out.x - pdrag.x0), 0, MAX(mx, 0)));
    gtk_widget_set_margin_top(ui.pip_box, CLAMP((int)(out.y - pdrag.y0), 0, MAX(my, 0)));
}

/* Lâché : l'encart se cale dans le coin le plus proche.   (↔ PipDrop) */
static void on_pip_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer ud)
{
    (void)g; (void)ox; (void)oy; (void)ud;
    if (!pdrag.on) return;
    pdrag.on = FALSE;
    gtk_widget_set_cursor(ui.pip_box, NULL);
    int cx = 2 * gtk_widget_get_margin_start(ui.pip_box) + gtk_widget_get_width(ui.pip_box);
    int cy = 2 * gtk_widget_get_margin_top(ui.pip_box) + gtk_widget_get_height(ui.pip_box);
    cfg.pip_corner = (cx > gtk_widget_get_width(ui.overlay) ? 1 : 0) | (cy > gtk_widget_get_height(ui.overlay) ? 2 : 0);
    if (hr_debug) g_message("encart déplacé à la souris : coin %d", cfg.pip_corner);
    place_pip();
    cfg_save();
}

static void pip_change(gpointer p) { (void)p; channel_chooser(menu_anchor(ui.btn_pip), on_pip_pick); }

static void pip_swap(gpointer p)
{
    (void)p;
    int a = app.cur, b = app.pip_idx;
    if (a < 0 || b < 0) return;
    app_play(b);
    app_start_pip(a);
}

static void pip_sound(gpointer p) { (void)p; set_sound(!app.sound_on_pip); }

static void pip_move(gpointer p)
{
    (void)p;
    static const int next[4] = { 1, 3, 0, 2 };   /* sens des aiguilles d'une montre */
    cfg.pip_corner = next[cfg.pip_corner & 3];
    place_pip();
    cfg_save();
}

static void pip_close(gpointer p)
{
    (void)p;
    cfg.pip_on = FALSE;
    stop_pip();
    cfg_save();
}

/* J : deux images de même taille côte à côte, ou retour à l'encart.  Encart fermé : l'ouvre ainsi, sur sa dernière
   chaîne, à défaut la suivante de la liste. */
static void side_toggle(gpointer p)
{
    (void)p;
    if (!app.ch.n) return;
    if (app.pip_idx < 0) {
        int i = playlist_find_url(&app.ch, cfg.pip_last);
        if (i < 0 || i == app.cur || app.ch.v[i].hidden) {
            int pos = vis_pos(app.cur);
            i = -1;
            for (int k = 1; i < 0 && k <= ui.nvis; k++)
                if (!app.ch.v[ui.vis[(pos + k) % ui.nvis]].drm) i = ui.vis[(pos + k) % ui.nvis];
        }
        if (i < 0) return;
        cfg.pip_side = TRUE;
        app_start_pip(i);
    } else {
        cfg.pip_side = !cfg.pip_side;
        app_start_pip(app.pip_idx);              /* même chaîne, décodée pour sa nouvelle taille */
        place_pip();
        update_pip_border();
        fit_refresh();
        app_flash(T(cfg.pip_side ? S_side_on : S_pip_title));
    }
    cfg_save();
}

static void pip_menu(GtkWidget *anchor)
{
    if (!app.ch.n) return;
    if (app.pip_idx < 0) { channel_chooser(anchor, on_pip_pick); return; }
    GtkWidget *m = menu_new(anchor);
    menu_add(m, T(cfg.pip_side ? (app.sound_on_pip ? S_side_sound_left : S_side_sound_right) : app.sound_on_pip ? S_pip_sound_to_main : S_pip_sound_to_pip), pip_sound, NULL, NULL);
    menu_add(m, T(S_pip_change), pip_change, NULL, NULL);
    menu_add(m, T(S_pip_swap), pip_swap, NULL, NULL);
    menu_add(m, T(cfg.pip_side ? S_side_off : S_side_on), side_toggle, NULL, NULL);
    if (!cfg.pip_side) menu_add(m, T(S_pip_move), pip_move, NULL, NULL);
    menu_add(m, T(S_pip_close), pip_close, NULL, NULL);
    menu_popup(m);
}

/* ======================================================================= */
/* Playlist et guide                                                        */
/* ======================================================================= */
/* Repères « TV » (image principale) et « PIP » dans la liste quand l'encart est ouvert ; ♪ sur celui qui a le son. */
static void update_badges(void)
{
    for (int k = 0; k < 2; k++) if (ui.bdg[k]) {
        gtk_box_remove(GTK_BOX(gtk_widget_get_parent(ui.bdg[k])), ui.bdg[k]);
        ui.bdg[k] = NULL;
    }
    if (app.pip_idx < 0 || !ui.row_prog) return;
    for (int k = 0; k < 2; k++) {
        int pos = vis_pos(k ? app.pip_idx : app.cur);
        if (pos < 0 || pos >= (int)ui.row_prog->len || (k && app.pip_idx == app.cur)) continue;
        char *t = g_strconcat(!!app.sound_on_pip == k ? "♪ " : "", k ? "PIP" : "TV", NULL);
        ui.bdg[k] = gtk_label_new(t);
        if (hr_debug) g_message("repère « %s » : %s", t, app.ch.v[ui.vis[pos]].name);
        g_free(t);
        gtk_widget_add_css_class(ui.bdg[k], "chbadge");
        gtk_widget_add_css_class(ui.bdg[k], k ? "pipb" : "tvb");
        gtk_widget_set_valign(ui.bdg[k], GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(g_object_get_data(G_OBJECT(g_ptr_array_index(ui.row_prog, pos)), "top")), ui.bdg[k]);
    }
}

/* Redessine les miniatures des lignes visibles : image arrivée, ou liste défilée. */
static void thumbs_redraw(void)
{
    if (!cfg.thumbs || !ui.row_thumb || !ui.list_sw) return;
    GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.list_sw));
    double y = gtk_adjustment_get_value(a);
    GtkListBoxRow *r0 = gtk_list_box_get_row_at_y(GTK_LIST_BOX(ui.list), (int)y);
    GtkListBoxRow *r1 = gtk_list_box_get_row_at_y(GTK_LIST_BOX(ui.list), (int)(y + gtk_adjustment_get_page_size(a)));
    int i0 = r0 ? gtk_list_box_row_get_index(r0) : 0, i1 = r1 ? gtk_list_box_row_get_index(r1) : (int)ui.row_thumb->len - 1;
    for (int i = i0; i <= i1 && i < (int)ui.row_thumb->len; i++) gtk_widget_queue_draw(g_ptr_array_index(ui.row_thumb, i));
}

static void on_list_scrolled(GtkAdjustment *a, gpointer ud) { (void)a; (void)ud; thumbs_redraw(); }

/* Image de l'émission en cours, à défaut le logo de la chaîne ; demandée seulement si la ligne est visible. */
static void thumb_draw(GtkDrawingArea *d, cairo_t *cr, int w, int h, gpointer ud)
{
    int pos = GPOINTER_TO_INT(ud);
    graphene_rect_t b;
    if (pos >= ui.nvis || !gtk_widget_compute_bounds(GTK_WIDGET(d), ui.list_sw, &b)
        || b.origin.y + b.size.height < 0 || b.origin.y > gtk_widget_get_height(ui.list_sw)) return;
    const Prog *p = app_prog_at(ui.vis[pos], now_s());
    const GuideCh *g = app_guide_ch(ui.vis[pos]);
    cairo_set_source_rgba(cr, 0.5, 0.5, 0.55, 0.18);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);
    cairo_surface_t *im = mini_get(p && p->image ? p->image : g ? g->logo : NULL, thumbs_redraw);
    if (!im) return;
    double iw = cairo_image_surface_get_width(im), ih = cairo_image_surface_get_height(im), k = MIN(w / iw, h / ih);
    cairo_translate(cr, (w - iw * k) / 2, (h - ih * k) / 2);
    cairo_scale(cr, k, k);
    cairo_set_source_surface(cr, im, 0, 0);
    cairo_paint(cr);
}

static void refresh_list_progs(void)
{
    if (!ui.row_prog) return;
    int nb = 0;
    gint64 now = now_s();
    for (guint i = 0; i < ui.row_prog->len && (int)i < ui.nvis; i++) {
        GtkWidget *l = g_ptr_array_index(ui.row_prog, i);
        const Prog *p = app_prog_at(ui.vis[i], now);
        gtk_label_set_text(GTK_LABEL(l), p ? p->title : "");
        gtk_widget_set_visible(l, p != NULL);
        GtkWidget *th = g_ptr_array_index(ui.row_thumb, i);
        gtk_widget_set_visible(th, cfg.thumbs && cfg.show_guide && app.guide.n > 0);
        gtk_widget_queue_draw(th);
        GtkWidget *b = g_object_get_data(G_OBJECT(l), "bar");            /* avancement de l'émission, créé au besoin */
        if (p && !b) {
            b = gtk_progress_bar_new();
            gtk_widget_add_css_class(b, "chbar");
            gtk_box_append(GTK_BOX(gtk_widget_get_parent(l)), b);
            g_object_set_data(G_OBJECT(l), "bar", b);
        }
        if (b) {
            if (p) gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(b), CLAMP((double)(now - p->start) / (double)MAX(p->end - p->start, 1), 0, 1));
            gtk_widget_set_visible(b, p != NULL);
        }
        nb += p != NULL;
    }
    if (hr_debug && nb) g_message("liste : avancement affiché sur %d chaînes", nb);
}

static void build_list(void)
{
    ui.bdg[0] = ui.bdg[1] = NULL;                  /* détruits avec leurs lignes */
    gtk_list_box_remove_all(GTK_LIST_BOX(ui.list));
    if (ui.row_prog) g_ptr_array_free(ui.row_prog, TRUE);
    ui.row_prog = g_ptr_array_new();
    if (ui.row_thumb) g_ptr_array_free(ui.row_thumb, TRUE);
    ui.row_thumb = g_ptr_array_new();
    for (int k = 0; k < ui.nvis; k++) {
        int i = ui.vis[k];
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
        gtk_widget_set_hexpand(box, TRUE);
        gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *th = gtk_drawing_area_new();
        gtk_widget_add_css_class(row, "chrow");
        gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(th), MINI_W);
        gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(th), MINI_H);
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(th), thumb_draw, GINT_TO_POINTER(k), NULL);
        gtk_widget_set_valign(th, GTK_ALIGN_CENTER);
        gtk_widget_set_visible(th, FALSE);
        gtk_box_append(GTK_BOX(row), th);
        gtk_box_append(GTK_BOX(row), box);
        g_ptr_array_add(ui.row_thumb, th);
        char *t = ch_label(i);
        GtkWidget *l1 = gtk_label_new(t);
        g_free(t);
        gtk_label_set_xalign(GTK_LABEL(l1), 0);
        gtk_label_set_ellipsize(GTK_LABEL(l1), PANGO_ELLIPSIZE_END);
        gtk_widget_add_css_class(l1, "chname");
        gtk_widget_set_hexpand(l1, TRUE);
        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);   /* nom, puis repère « TV » / « PIP » */
        gtk_box_append(GTK_BOX(top), l1);
        GtkWidget *l2 = gtk_label_new("");
        gtk_label_set_xalign(GTK_LABEL(l2), 0);
        gtk_label_set_ellipsize(GTK_LABEL(l2), PANGO_ELLIPSIZE_END);
        gtk_widget_add_css_class(l2, "chprog");
        gtk_widget_set_visible(l2, FALSE);
        gtk_box_append(GTK_BOX(box), top);
        gtk_box_append(GTK_BOX(box), l2);
        g_object_set_data(G_OBJECT(l2), "top", top);
        gtk_list_box_append(GTK_LIST_BOX(ui.list), row);
        g_ptr_array_add(ui.row_prog, l2);
    }
    char *s = TF(S_channels_count, ui.nvis);
    gtk_label_set_text(GTK_LABEL(ui.count_lbl), s);
    g_free(s);
    refresh_list_progs();
    update_badges();
}

typedef struct { char *url, *text, *err; char *json; } PlJob;

/* ---- Chaînes renommées, masquées, réordonnées ---------------------------------------------------------
   ~/.config/homerun-player/channels.ini, groupes [names] [hidden] [order] comme [Noms] [Masquees] [Ordre] de
   Windows : clé = hash FNV-1a de l'URL (« %016llx »), donc valable quelle que soit la playlist. */
static void ch_prefs_load(void)
{
    GKeyFile *k = g_key_file_new();
    char *path = cfg_path("channels.ini");
    g_key_file_load_from_file(k, path, G_KEY_FILE_NONE, NULL);
    g_free(path);
    for (int i = 0; i < app.ch.n; i++) {
        Channel *c = &app.ch.v[i];
        char key[24];
        g_snprintf(key, sizeof key, "%016llx", url_key(c->url));
        char *nm = g_key_file_get_string(k, "names", key, NULL);
        if (nm && *nm) ch_set_name(c, nm);
        g_free(nm);
        c->hidden = g_key_file_get_boolean(k, "hidden", key, NULL);
        GError *e = NULL;
        int o = g_key_file_get_integer(k, "order", key, &e);
        if (e) { g_error_free(e); o = -1; }
        c->order = o;
    }
    playlist_apply_order(&app.ch);
    int nr = 0, nh = 0, no = 0;
    for (int i = 0; i < app.ch.n; i++) {
        nr += ch_renamed(&app.ch.v[i]);
        nh += app.ch.v[i].hidden;
        no += app.ch.v[i].order >= 0;
    }
    if (nr || nh || no)
        g_message("chaînes : %d renommée(s), %d masquée(s), %d avec un ordre ; première : %s", nr, nh, no,
                  app.ch.n ? app.ch.v[0].name : "");
    g_key_file_free(k);
}

static void ch_prefs_save(void)
{
    if (!app.ch.n) return;
    GKeyFile *k = g_key_file_new();
    char *path = cfg_path("channels.ini");
    g_key_file_load_from_file(k, path, G_KEY_FILE_KEEP_COMMENTS, NULL);   /* chaînes des autres playlists gardées */
    for (int i = 0; i < app.ch.n; i++) {
        Channel *c = &app.ch.v[i];
        char key[24];
        g_snprintf(key, sizeof key, "%016llx", url_key(c->url));
        if (ch_renamed(c)) g_key_file_set_string(k, "names", key, c->name);
        else g_key_file_remove_key(k, "names", key, NULL);
        if (c->hidden) g_key_file_set_boolean(k, "hidden", key, TRUE);
        else g_key_file_remove_key(k, "hidden", key, NULL);
        g_key_file_set_integer(k, "order", key, i);
        c->order = i;
    }
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0700);
    GError *e = NULL;
    if (!g_key_file_save_to_file(k, path, &e)) {
        g_warning("channels.ini : %s", e->message);
        g_error_free(e);
    }
    g_free(dir);
    g_free(path);
    g_key_file_free(k);
}

/* Après un changement : enregistré, liste principale, groupes, guide. */
static void channels_changed(void)
{
    ch_prefs_save();
    rebuild_groups();
    rebuild_visible();
    fill_group_dd();
    build_list();
    select_row(app.pip_idx >= 0 && app.sound_on_pip ? app.pip_idx : app.cur);
    guide_window_refresh();
}

void app_channel_rename(int idx, const char *name)
{
    if (idx < 0 || idx >= app.ch.n) return;
    ch_set_name(&app.ch.v[idx], name);
    channels_changed();
}

void app_channel_hide(int idx, gboolean hidden)
{
    if (idx < 0 || idx >= app.ch.n || !app.ch.v[idx].hidden == !hidden) return;
    app.ch.v[idx].hidden = hidden;
    channels_changed();
}

void app_channels_show_all(void)
{
    for (int i = 0; i < app.ch.n; i++) app.ch.v[i].hidden = 0;
    channels_changed();
}

int app_channel_move(int idx, int dir)
{
    int t = idx + dir;
    if (idx < 0 || idx >= app.ch.n || t < 0 || t >= app.ch.n) return -1;
    Channel tmp = app.ch.v[idx];
    app.ch.v[idx] = app.ch.v[t];
    app.ch.v[t] = tmp;
#define SWAPI(v) do { if ((v) == idx) (v) = t; else if ((v) == t) (v) = idx; } while (0)
    SWAPI(app.cur);
    SWAPI(app.last);
    SWAPI(app.pip_idx);
#undef SWAPI
    channels_changed();
    return t;
}

static void pl_work(gpointer p)
{
    PlJob *j = p;
    j->text = net_get(j->url, 10000, &j->err);
    char *ju = j->text ? lineup_json_url(j->url) : NULL;       /* HDHomeRun : ses chaînes chiffrées */
    if (ju) {
        char *e = NULL;
        j->json = net_get(ju, 5000, &e);
        g_free(e);
        free(ju);
    }
}

/* Démarrage : l'adresse par défaut ne répond pas et l'utilisateur n'en a jamais saisi → détection silencieuse,
   tuner adopté s'il est seul (et confirmé par son discover.json). */
static gboolean auto_disc_tried;

static void auto_disc_done(DiscDev *d, int n, gpointer ud)
{
    (void)ud;
    if (n == 1 && d[0].confirmed && !cfg.playlist_user) discover_use(&d[0]);
    else g_message("détection au démarrage : %d HDHomeRun, rien d'adopté", n);
}

static void pl_done(gpointer p)
{
    PlJob *j = p;
    ui.playlist_busy = FALSE;
    if (g_strcmp0(j->url, cfg.playlist_url)) {         /* playlist changée pendant le chargement : la nouvelle */
        g_free(j->url);
        g_free(j->text);
    g_free(j->json);
        g_free(j->err);
        g_free(j);
        app_reload_playlist();
        return;
    }
    if (j->text) {
        ChannelList l;
        playlist_parse(j->text, &l);
        if (j->json) playlist_add_drm(&l, j->json);
        playlist_free(&app.ch);
        app.ch = l;
        app.cur = app.last = -1;
        app.pip_idx = -1;
        ch_prefs_load();                                /* noms, masquage et ordre choisis par l'utilisateur */
        guide_link(&app.ch, &app.guide);
        rebuild_groups();
        rebuild_visible();
        fill_group_dd();
        fill_pl_dd();
        build_list();
        settings_channels_refresh();
        g_message("playlist : %d chaînes (%s)", l.n, cfg.playlist_url);
        if (ui.ngrp) g_message("groupes : %d, filtre « %s », %d chaînes affichées", ui.ngrp, cfg.group, ui.nvis);
        if (!l.n) show_status(T(S_playlist_empty));
        else {
            /* dernière chaîne (si elle est dans la liste affichée), sinon la première ; rien sans lecture auto */
            int i = cfg.resume ? playlist_find_url(&app.ch, cfg.last_channel) : -1;
            if (i >= 0 && vis_pos(i) < 0) i = -1;
            for (int v = 0; i < 0 && v < ui.nvis; v++) if (!app.ch.v[ui.vis[v]].drm) i = ui.vis[v];
            if (!cfg.autoplay) i = -1;
            if (i >= 0 && app.mp) { app_play(i); resume_pip(); }
            else if (!app.mp) show_status(T(S_vlc_failed));
            else show_status(T(S_choose_channel));
        }
        app_refresh_guide(FALSE);
        tuner_check_firmware();
        guide_window_refresh();
    } else {
        char *s = TF(S_playlist_error, j->err ? j->err : "?");
        show_status(s);
        g_free(s);
        if (!auto_disc_tried && !cfg.playlist_user && !strcmp(cfg.playlist_url, DEFAULT_PLAYLIST)) {
            auto_disc_tried = TRUE;
            g_message("playlist par défaut injoignable : détection des HDHomeRun");
            discover_run(auto_disc_done, NULL);
        }
    }
    g_free(j->url);
    g_free(j->text);
    g_free(j->json);
    g_free(j->err);
    g_free(j);
}

void app_reload_playlist(void)
{
    stop_main();
    stop_pip();
    app.live_paused = FALSE;
    if (!*cfg.playlist_url) { show_status(T(S_no_playlist)); return; }
    if (ui.playlist_busy) return;
    ui.playlist_busy = TRUE;
    show_status(T(S_loading_playlist));
    PlJob *j = g_new0(PlJob, 1);
    j->url = g_strdup(cfg.playlist_url);
    bg_run(pl_work, pl_done, j);
}

/* ---- guide : SiliconDust (tuner) ou XMLTV (choisi pour la playlist, sinon annoncé par elle : url-tvg) ---- */
typedef struct { char *base, *xml, *key; Guide g; int r; char *err; } GdJob;

static const char *xmltv_err_text(int e)
{
    switch (e) {
    case XMLTV_ERR_TOOBIG: return T(S_xmltv_toobig);
    case XMLTV_ERR_NOMEM: return T(S_xmltv_nomem);
    case XMLTV_ERR_EMPTY_ZIP: return T(S_xmltv_empty_zip);
    case XMLTV_ERR_METHOD: return T(S_xmltv_method);
    default: return T(S_xmltv_damaged);
    }
}

static void gd_work(gpointer p)
{
    GdJob *j = p;
    if (!j->xml) {
        char *e = NULL;
        j->r = guide_load(j->base, net_fetch, NULL, now_s(), &j->g, &e);
        j->err = g_strdup(e);
        free(e);
        return;
    }
    /* XMLTV : adresse http(s) ou fichier local (chemin ou file://) */
    j->r = GUIDE_ERR_SERVICE;
    gsize len = 0;
    char *buf = NULL;
    if (strstr(j->xml, "://") && g_ascii_strncasecmp(j->xml, "file:", 5)) buf = net_get_bin(j->xml, 120000, &len, &j->err);
    else {
        GError *ge = NULL;
        char *path = g_ascii_strncasecmp(j->xml, "file:", 5) ? g_strdup(j->xml) : g_filename_from_uri(j->xml, NULL, &ge);
        if (path && !g_file_get_contents(path, &buf, &len, &ge)) buf = NULL;
        if (!buf) j->err = g_strdup(ge ? ge->message : "?");
        if (ge) g_error_free(ge);
        g_free(path);
    }
    if (!buf) return;
    size_t xl = 0;
    int xe = 0;
    char *x = xml_unpack(buf, len, &xl, &xe);
    g_free(buf);
    if (!x) { j->err = g_strdup(xmltv_err_text(xe)); return; }
    if (!strstr(x, "<tv")) j->err = g_strdup(T(S_xmltv_not));
    else if (xmltv_parse(x, now_s(), &j->g) > 0) j->r = GUIDE_OK;
    else j->err = g_strdup(T(S_xmltv_noprog));
    free(x);
#ifdef __GLIBC__
    malloc_trim(0);                  /* le document XML (souvent des centaines de Mo) est rendu au système */
#endif
}

static char *guide_status_text(int linked)
{
    if (!app.guide.xml || !app.guide.n) return NULL;
    GDateTime *d = g_date_time_new_from_unix_local(app.guide.max_end);
    char *t = hm(app.guide.max_end);
    char *s = TF(S_xmltv_linked, linked, day_name(app.guide.max_end, FALSE), d ? g_date_time_get_day_of_month(d) : 0, t);
    g_free(t);
    if (d) g_date_time_unref(d);
    return s;
}

static void gd_done(gpointer p)
{
    GdJob *j = p;
    ui.guide_busy = FALSE;
    if (g_strcmp0(j->key, ui.guide_key)) {           /* autre playlist ou autre guide entre-temps */
        guide_free(&j->g);
    } else if (j->r == GUIDE_OK) {
        guide_free(&app.guide);
        app.guide = j->g;
        app.guide_loaded_at = now_s();
        int linked = guide_link(&app.ch, &app.guide);
        char *s = guide_status_text(linked);
        guide_window_set_status(s);
        g_message("guide%s : %d chaînes, %d reliées, jusqu'à %lld", app.guide.xml ? " XMLTV" : "", app.guide.n, linked,
                  (long long)app.guide.max_end);
        g_free(s);
    } else {
        guide_free(&j->g);
        int id = j->xml ? S_guide_err_service : j->r == GUIDE_ERR_NO_TUNER ? S_guide_err_no_tuner
               : j->r == GUIDE_ERR_SERVICE ? S_guide_err_service : S_guide_err_empty;
        char *s = TF(id, j->err ? j->err : "");
        guide_window_set_status(s);
        g_message("%s", s);
        g_free(s);
    }
    refresh_list_progs();
    if (gtk_widget_get_visible(ui.hud)) update_hud();
    guide_window_refresh();
    g_free(j->base);
    g_free(j->xml);
    g_free(j->key);
    g_free(j->err);
    g_free(j);
}

static void guide_clear(void)
{
    guide_free(&app.guide);
    app.guide_loaded_at = 0;
    ui.guide_try_at = 0;
    guide_link(&app.ch, NULL);
}

void app_refresh_guide(gboolean force)
{
    if (!cfg.show_guide || ui.guide_busy) return;
    char xml[2048];
    snprintf(xml, sizeof xml, "%s", pl_epg());
    if (!xml[0]) pick_tvg(app.ch.tvg_list, user_country(), xml, sizeof xml);
    char *base = xml[0] ? NULL : cfg_tuner_base();
    char *key = xml[0] ? g_strconcat("X:", xml, NULL) : base ? g_strconcat("H:", base, NULL) : g_strdup("");
    if (g_strcmp0(key, ui.guide_key)) {              /* autre source : l'ancien guide ne vaut plus */
        guide_clear();
        g_free(ui.guide_key);
        ui.guide_key = g_strdup(key);
        force = TRUE;
        refresh_list_progs();
        guide_window_refresh();
    }
    if (!*key) {
        guide_window_set_status(T(S_guide_need_xmltv));
        g_free(key);
        return;
    }
    gint64 now = now_s();
    gboolean stale = xml[0] ? app.guide_loaded_at == 0 || now - app.guide_loaded_at > 6 * 3600   /* XMLTV : toutes les 6 h */
                            : app.guide_loaded_at == 0 || now - app.guide_loaded_at > 3 * 3600 || app.guide.max_end < now + 6 * 3600;
    if (!force && (!stale || now - ui.guide_try_at < 600)) { g_free(base); g_free(key); return; }
    ui.guide_try_at = now;
    ui.guide_busy = TRUE;
    if (!app.guide.n) guide_window_set_status(T(S_guide_loading));
    GdJob *j = g_new0(GdJob, 1);
    j->base = base;
    j->xml = xml[0] ? g_strdup(xml) : NULL;
    j->key = key;
    bg_run(gd_work, gd_done, j);
}

/* ---- playlists mémorisées : menu au-dessus de la liste (2 playlists ou plus), Ctrl+1…5, ⚙ Paramètres ---- */
static void fill_pl_dd(void)
{
    ui.pl_lock = TRUE;
    GtkStringList *sl = gtk_string_list_new(NULL);
    int n = 0, sel = 0;
    for (int i = 0; i < NPL; i++) {
        if (!*pl_url(i) && i != cfg.pl_cur) continue;
        char *t = pl_label(i);
        gtk_string_list_append(sl, t);
        g_free(t);
        if (i == cfg.pl_cur) sel = n;
        ui.pl_map[n++] = i;
    }
    gtk_drop_down_set_model(GTK_DROP_DOWN(ui.pl_dd), G_LIST_MODEL(sl));
    g_object_unref(sl);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(ui.pl_dd), (guint)sel);
    gtk_widget_set_visible(ui.pl_dd, pl_count() >= 2);
    ui.pl_lock = FALSE;
}

void app_playlists_changed(void) { fill_pl_dd(); }

static gboolean pl_switch_idle(gpointer p)
{
    app_pl_switch(GPOINTER_TO_INT(p));
    return G_SOURCE_REMOVE;
}

static void on_pl_changed(GObject *o, GParamSpec *ps, gpointer ud)
{
    (void)ps; (void)ud;
    if (ui.pl_lock) return;
    guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(o));
    if (sel < NPL) g_idle_add(pl_switch_idle, GINT_TO_POINTER(ui.pl_map[sel]));   /* après le signal (menu refait) */
}

/* Passe à la playlist i : sa liste de chaînes, son guide, son groupe et sa dernière chaîne. */
void app_pl_switch(int i)
{
    if (i < 0 || i >= NPL || i == cfg.pl_cur) return;
    cfg_set(&cfg.pl_url[cfg.pl_cur], cfg.playlist_url);
    cfg_set(&cfg.pl_last[cfg.pl_cur], cfg.last_channel);
    cfg_set(&cfg.pl_group[cfg.pl_cur], cfg.group);
    cfg.pl_cur = i;
    cfg_set(&cfg.playlist_url, cfg.pl_url[i]);
    cfg_set(&cfg.last_channel, cfg.pl_last[i]);
    cfg_set(&cfg.group, cfg.pl_group[i]);
    cfg_save();
    stop_main();
    stop_pip();
    /* les chaînes de l'autre playlist ne sont plus dans la liste */
    playlist_free(&app.ch);
    memset(&app.ch, 0, sizeof app.ch);
    app.cur = app.last = -1;
    rebuild_groups();
    rebuild_visible();
    fill_group_dd();
    build_list();
    fill_pl_dd();
    app_reload_playlist();
    app_refresh_guide(FALSE);
    settings_playlist_changed(NULL);
    char *t = pl_label(i);
    app_flash(t);
    g_free(t);
}

void app_options_changed(gboolean playlist_changed)
{
    if (playlist_changed) {
        guide_clear();
        app_reload_playlist();
        fill_pl_dd();
        return;
    }
    if (!cfg.show_guide) refresh_list_progs();
    else app_refresh_guide(FALSE);
    if (app.cur >= 0 && !app.live_paused) app_play(app.cur);
    if (app.pip_idx >= 0) app_start_pip(app.pip_idx);
}

static gboolean minute_tick(gpointer p)
{
    (void)p;
    refresh_list_progs();
    if (gtk_widget_get_visible(ui.hud)) update_hud();
    app_refresh_guide(FALSE);
    guide_window_refresh();
    return G_SOURCE_CONTINUE;
}

/* ======================================================================= */
/* Interface : plein écran, visibilité, commandes                          */
/* ======================================================================= */
static GtkWidget *bar_sw;          /* zone défilante de la barre de commandes */
/* La barre se masque toute seule : plein écran, interface masquée (H), bordure fine si l'option est active. */
static gboolean auto_bar(void)
{
    return ui.ui_hidden || (cfg.bar_mode != 1 && (cfg.bar_mode == 2 || gtk_window_is_fullscreen(app.win) || (cfg.thin && cfg.thin_bar)));
}

/* Barre qui se masque : par-dessus l'image, qui garde sa taille ; barre fixe : sous l'image. */
static void bar_place(void)
{
    static gboolean over;
    gboolean on = auto_bar();
    if (on == over) return;
    over = on;
    g_object_ref(bar_sw);
    if (on) {
        gtk_box_remove(GTK_BOX(gtk_widget_get_parent(bar_sw)), bar_sw);
        gtk_widget_set_valign(bar_sw, GTK_ALIGN_END);
        gtk_widget_add_css_class(bar_sw, "over");
        gtk_overlay_add_overlay(GTK_OVERLAY(ui.overlay), bar_sw);
    } else {
        gtk_overlay_remove_overlay(GTK_OVERLAY(ui.overlay), bar_sw);
        gtk_widget_set_valign(bar_sw, GTK_ALIGN_FILL);
        gtk_widget_remove_css_class(bar_sw, "over");
        gtk_box_append(GTK_BOX(gtk_widget_get_parent(ui.paned)), bar_sw);
    }
    g_object_unref(bar_sw);
}

static void apply_visibility(void)
{
    gboolean fs = gtk_window_is_fullscreen(app.win);
    gtk_widget_set_visible(ui.side, (cfg.panel && !fs && !ui.ui_hidden) || ui.nav);
    bar_place();
    gtk_widget_set_visible(bar_sw, !auto_bar() || ui.peek);
    if (!pdrag.on) place_pip();                         /* encart au-dessus de la barre passagère */
}

/* ---- fenêtre aux proportions de l'image --------------------------------- */
/* Tirer le coin bas droit de l'image redimensionne la fenêtre en direct, proportions gardées.  Les autres coins et
   les bords de la fenêtre passent par le gestionnaire de fenêtres (GTK 4 ne permet ni de déplacer la fenêtre, ni de
   lui imposer des proportions) : elle prend celles de l'image dès que la souris s'arrête. */
static struct { int v, seen_w, seen_h, ov_w, ov_h; guint id, later; double dx, dy, x0, y0; gboolean drag, move; } fit;

/* Proportions de la zone des images : deux 16:9 l'une à côté de l'autre, sinon celles de l'image. */
static double fit_ratio(void) { return side_shown() ? 32.0 / 9 : gtk_aspect_frame_get_ratio(GTK_ASPECT_FRAME(ui.frame)); }

static gboolean fit_free_window(void)                      /* ni plein écran, ni agrandie, ni ancrée à un bord */
{
    if (gtk_window_is_fullscreen(app.win) || gtk_window_is_maximized(app.win)) return FALSE;
    GdkSurface *sf = gtk_native_get_surface(GTK_NATIVE(app.win));
    return sf && !(gdk_toplevel_get_state(GDK_TOPLEVEL(sf)) &
                   (GDK_TOPLEVEL_STATE_TILED | GDK_TOPLEVEL_STATE_TOP_TILED | GDK_TOPLEVEL_STATE_BOTTOM_TILED |
                    GDK_TOPLEVEL_STATE_LEFT_TILED | GDK_TOPLEVEL_STATE_RIGHT_TILED));
}

static void fit_seen(int w, int h)
{
    fit.seen_w = w;
    fit.seen_h = h;
    fit.ov_w = gtk_widget_get_width(ui.overlay);
    fit.ov_h = gtk_widget_get_height(ui.overlay);
}

/* Fenêtre dimensionnée pour une image large de v, dans la limite de l'écran. */
static void fit_window(int v)
{
    double r = fit_ratio();
    int ww = gtk_widget_get_width(GTK_WIDGET(app.win)), wh = gtk_widget_get_height(GTK_WIDGET(app.win));
    int ex = MAX(0, ww - gtk_widget_get_width(ui.overlay)), ey = MAX(0, wh - gtk_widget_get_height(ui.overlay));
    GdkSurface *sf = gtk_native_get_surface(GTK_NATIVE(app.win));
    GdkMonitor *mon = sf ? gdk_display_get_monitor_at_surface(gtk_widget_get_display(GTK_WIDGET(app.win)), sf) : NULL;
    if (r <= 0 || ww <= 0) return;
    if (mon) {
        GdkRectangle g;
        gdk_monitor_get_geometry(mon, &g);
        v = MIN(v, g.width - ex);
        v = MIN(v, (int)((g.height - ey) * r));
    }
    v = MAX(v, side_shown() ? 480 : 240);
    int w = v + ex, h = (int)(v / r + 0.5) + ey;
    gtk_window_set_default_size(app.win, w, h);
    fit_seen(w, h);
    if (hr_debug && !fit.drag) g_message("fenêtre ajustée : image %d×%d (%.3f), fenêtre %d×%d", v, h - ey, r, w, h);
}

static gboolean fit_later_cb(gpointer p)
{
    (void)p;
    fit.later = 0;
    if (!cfg.fit || !fit_free_window()) return G_SOURCE_REMOVE;
    if (!fit.v) fit.v = gtk_widget_get_width(ui.overlay);
    fit_window(fit.v);
    return G_SOURCE_REMOVE;
}

/* Format de l'image, liste ou cadre changés : la fenêtre ajustée le reste, l'image gardant sa largeur. */
static void fit_refresh(void)
{
    if (!cfg.fit || fit.drag) return;
    if (fit.later) g_source_remove(fit.later);
    fit.later = g_timeout_add(200, fit_later_cb, NULL);    /* une fois la nouvelle mise en page faite */
}

/* Fenêtre redimensionnée par ses bords : proportions de l'image quand la souris s'arrête. */
static gboolean fit_resized(gpointer p)
{
    (void)p;
    fit.id = 0;
    int w = gtk_widget_get_width(GTK_WIDGET(app.win)), h = gtk_widget_get_height(GTK_WIDGET(app.win));
    if (fit.drag || fit.later || (w == fit.seen_w && h == fit.seen_h)) return G_SOURCE_REMOVE;
    if (!fit_free_window()) {
        if (!gtk_window_is_fullscreen(app.win) && !gtk_window_is_maximized(app.win)) cfg.fit = FALSE;   /* ancrée */
        return G_SOURCE_REMOVE;
    }
    double r = fit_ratio();
    int vw = gtk_widget_get_width(ui.overlay), vh = gtk_widget_get_height(ui.overlay), byh = (int)(vh * r + 0.5);
    gboolean dw = w != fit.seen_w, dh = h != fit.seen_h;
    fit.v = dw && !dh ? vw : dh && !dw ? byh : MAX(vw, byh);
    cfg.fit = TRUE;
    cfg.size_idx = -1;
    fit_window(fit.v);
    return G_SOURCE_REMOVE;
}

static void on_win_size(GObject *o, GParamSpec *ps, gpointer ud)
{
    (void)o; (void)ps; (void)ud;
    if (fit.drag) return;
    if (!fit.seen_w) return;                               /* pas encore affichée */
    if (fit.id) g_source_remove(fit.id);
    fit.id = g_timeout_add(350, fit_resized, NULL);
}

static gboolean fit_start(gpointer p)                      /* taille de départ, une fois la fenêtre affichée */
{
    (void)p;
    fit_seen(gtk_widget_get_width(GTK_WIDGET(app.win)), gtk_widget_get_height(GTK_WIDGET(app.win)));
    fit_refresh();
    return G_SOURCE_REMOVE;
}

/* Curseur de chaque bord (GdkSurfaceEdge). */
static const char *const EDGE_CURSOR[8] = { "nwse-resize", "ns-resize", "nesw-resize", "ew-resize", "ew-resize", "nesw-resize", "ns-resize", "nwse-resize" };

/* Coin ou bord de l'image (ou de la zone vidéo) sous le point : GdkSurfaceEdge ; -1 ailleurs. */
static int fit_corner(double x, double y)
{
    if (!fit_free_window()) return -1;
    if (ui.peek && auto_bar() && y > gtk_widget_get_height(ui.overlay) - gtk_widget_get_height(bar_sw)) return -1;   /* sur la barre */
    double W = gtk_widget_get_width(ui.overlay), H = gtk_widget_get_height(ui.overlay);
    double r = fit_ratio(), bx = 0, by = 0, g = 18, e = 7;
    if (W > H * r) bx = (W - H * r) / 2; else by = (H - W / r) / 2;
    double rx[2] = { bx, 0 }, ry[2] = { by, 0 };
    for (int k = 0; k < 2; k++) {
        gboolean l = ABS(x - rx[k]) <= g, rr = ABS(x - (W - rx[k])) <= g, t = ABS(y - ry[k]) <= g, b = ABS(y - (H - ry[k])) <= g;
        if ((l || rr) && (t || b))
            return t ? (rr ? GDK_SURFACE_EDGE_NORTH_EAST : GDK_SURFACE_EDGE_NORTH_WEST)
                     : (rr ? GDK_SURFACE_EDGE_SOUTH_EAST : GDK_SURFACE_EDGE_SOUTH_WEST);
    }
    for (int k = 0; k < 2; k++) {                          /* bords de l'image : un seul côté */
        gboolean inx = x > rx[k] && x < W - rx[k], iny = y > ry[k] && y < H - ry[k];
        if (iny && ABS(x - rx[k]) <= e) return GDK_SURFACE_EDGE_WEST;
        if (iny && ABS(x - (W - rx[k])) <= e) return GDK_SURFACE_EDGE_EAST;
        if (inx && ABS(y - ry[k]) <= e) return GDK_SURFACE_EDGE_NORTH;
        if (inx && ABS(y - (H - ry[k])) <= e) return GDK_SURFACE_EDGE_SOUTH;
    }
    return -1;
}

/* Laisse le gestionnaire de fenêtres déplacer la fenêtre (edge < 0) ou tirer un de ses bords ; x, y : point de w. */
static void wm_drag(GtkGestureDrag *d, GtkWidget *w, double x, double y, int edge)
{
    GdkSurface *sf = gtk_native_get_surface(GTK_NATIVE(app.win));
    graphene_point_t in = GRAPHENE_POINT_INIT((float)x, (float)y), out;
    double tx = 0, ty = 0;
    if (!sf || !gtk_widget_compute_point(w, GTK_WIDGET(app.win), &in, &out)) return;
    gtk_native_get_surface_transform(GTK_NATIVE(app.win), &tx, &ty);
    GdkDevice *dev = gtk_gesture_get_device(GTK_GESTURE(d));
    guint32 t = gtk_event_controller_get_current_event_time(GTK_EVENT_CONTROLLER(d));
    if (edge < 0) gdk_toplevel_begin_move(GDK_TOPLEVEL(sf), dev, GDK_BUTTON_PRIMARY, out.x + tx, out.y + ty, t);
    else gdk_toplevel_begin_resize(GDK_TOPLEVEL(sf), (GdkSurfaceEdge)edge, dev, GDK_BUTTON_PRIMARY, out.x + tx, out.y + ty, t);
    if (hr_debug && edge < 0) g_message("bordure fine : déplacement");
    if (hr_debug && edge >= 0) g_message("fenêtre tirée par un bord (%d)", edge);
    gtk_event_controller_reset(GTK_EVENT_CONTROLLER(d));
}

/* Bordure fine : la fenêtre n'a plus de cadre, donc plus de poignées ; ses 6 derniers pixels en font office.
   Bord sous le point (coordonnées de la fenêtre), -1 ailleurs. */
static int thin_edge(double x, double y)
{
    if (!cfg.thin || !fit_free_window()) return -1;
    int w = gtk_widget_get_width(GTK_WIDGET(app.win)), h = gtk_widget_get_height(GTK_WIDGET(app.win)), g = 6;
    gboolean l = x < g, r = x >= w - g, t = y < g, b = y >= h - g;
    if (!l && !r && !t && !b) return -1;
    graphene_point_t in = GRAPHENE_POINT_INIT((float)x, (float)y), out;
    if (gtk_widget_compute_point(GTK_WIDGET(app.win), ui.overlay, &in, &out) && fit_corner(out.x, out.y) >= 0) return -1;
    if (t) return l ? GDK_SURFACE_EDGE_NORTH_WEST : r ? GDK_SURFACE_EDGE_NORTH_EAST : GDK_SURFACE_EDGE_NORTH;
    if (b) return l ? GDK_SURFACE_EDGE_SOUTH_WEST : r ? GDK_SURFACE_EDGE_SOUTH_EAST : GDK_SURFACE_EDGE_SOUTH;
    return l ? GDK_SURFACE_EDGE_WEST : GDK_SURFACE_EDGE_EAST;
}

static void on_edge_begin(GtkGestureDrag *d, double x, double y, gpointer ud)
{
    (void)ud;
    int e = thin_edge(x, y);
    if (e < 0) { gtk_gesture_set_state(GTK_GESTURE(d), GTK_EVENT_SEQUENCE_DENIED); return; }
    gtk_gesture_set_state(GTK_GESTURE(d), GTK_EVENT_SEQUENCE_CLAIMED);
    wm_drag(d, GTK_WIDGET(app.win), x, y, e);
}

static void on_edge_motion(GtkEventControllerMotion *c, double x, double y, gpointer ud)
{
    (void)c; (void)ud;
    static int last = -1;
    int e = thin_edge(x, y);
    if (e == last) return;
    last = e;
    if (e < 0) gtk_widget_set_cursor(GTK_WIDGET(app.win), NULL);
    else gtk_widget_set_cursor_from_name(GTK_WIDGET(app.win), EDGE_CURSOR[e]);
}

static void on_fit_begin(GtkGestureDrag *d, double x, double y, gpointer ud)
{
    (void)ud;
    int c = fit_corner(x, y);
    fit.move = FALSE;
    if (c < 0 && app.pip_idx >= 0) {                       /* sur l'encart : c'est lui qu'on tire */
        GtkWidget *u = gtk_widget_pick(ui.overlay, x, y, GTK_PICK_DEFAULT);
        if (u && (u == ui.pip_box || gtk_widget_is_ancestor(u, ui.pip_box))) {
            gtk_gesture_set_state(GTK_GESTURE(d), GTK_EVENT_SEQUENCE_DENIED);
            return;
        }
    }
    if (c < 0 && cfg.thin && fit_free_window()) {          /* bordure fine : glisser l'image déplace la fenêtre */
        fit.move = TRUE;
        fit.x0 = x;
        fit.y0 = y;
        return;                                            /* pas réservé : un simple clic garde son rôle */
    }
    if (c < 0) { gtk_gesture_set_state(GTK_GESTURE(d), GTK_EVENT_SEQUENCE_DENIED); return; }
    gtk_gesture_set_state(GTK_GESTURE(d), GTK_EVENT_SEQUENCE_CLAIMED);
    if (c == GDK_SURFACE_EDGE_SOUTH_EAST) {                /* bas droit : nous-mêmes, en direct */
        fit.drag = TRUE;
        fit.x0 = x;
        fit.y0 = y;
        fit.dx = gtk_widget_get_width(ui.overlay) - x;
        fit.dy = gtk_widget_get_height(ui.overlay) - y;
        return;
    }
    wm_drag(d, ui.overlay, x, y, c);                       /* autres coins et bords : le gestionnaire de fenêtres */
}

static void on_fit_update(GtkGestureDrag *d, double ox, double oy, gpointer ud)
{
    (void)ud;
    if (fit.move) {
        if (ABS(ox) < 8 && ABS(oy) < 8) return;
        fit.move = FALSE;
        gtk_gesture_set_state(GTK_GESTURE(d), GTK_EVENT_SEQUENCE_CLAIMED);
        wm_drag(d, ui.overlay, fit.x0 + ox, fit.y0 + oy, -1);
        return;
    }
    if (!fit.drag || (ABS(ox) < 3 && ABS(oy) < 3)) return;
    double r = fit_ratio();
    double vw = fit.x0 + ox + fit.dx, vh = fit.y0 + oy + fit.dy;
    fit.v = (int)MAX(vw, vh * r);
    cfg.fit = TRUE;
    cfg.size_idx = -1;
    fit_window(fit.v);
}

static void on_fit_end(GtkGestureDrag *d, double ox, double oy, gpointer ud)
{
    (void)d; (void)ox; (void)oy; (void)ud;
    fit.move = FALSE;
    if (!fit.drag) return;
    fit.drag = FALSE;
    if (cfg.fit) { fit_refresh(); cfg_save(); }
}

static void toggle_fullscreen(void)
{
    if (gtk_window_is_fullscreen(app.win)) gtk_window_unfullscreen(app.win);
    else gtk_window_fullscreen(app.win);
}

static void on_fullscreen_changed(GObject *o, GParamSpec *ps, gpointer ud)
{
    (void)o; (void)ps; (void)ud;
    gboolean fs = gtk_window_is_fullscreen(app.win);
    if (fs) gtk_widget_add_css_class(ui.overlay, "fullscreen");
    else gtk_widget_remove_css_class(ui.overlay, "fullscreen");
    apply_visibility();
    if (!fs) fit_refresh();
}

static gboolean peek_off(gpointer p)
{
    (void)p;
    if (ui.bar_mo && gtk_event_controller_motion_contains_pointer(GTK_EVENT_CONTROLLER_MOTION(ui.bar_mo)))
        return G_SOURCE_CONTINUE;                          /* souris sur la barre : elle reste */
    if (hr_debug && ui.peek) g_message("barre de commandes masquée, image %d px de haut", gtk_widget_get_height(ui.overlay));
    ui.peek = FALSE;
    ui.peek_id = 0;
    apply_visibility();
    if (gtk_window_is_fullscreen(app.win)) gtk_widget_set_cursor_from_name(ui.overlay, "none");
    return G_SOURCE_REMOVE;
}

static void on_motion(GtkEventControllerMotion *c, double x, double y, gpointer ud)
{
    (void)c; (void)ud;
    static double lx = -1, ly = -1;
    if (ABS(x - lx) < 2 && ABS(y - ly) < 2) return;
    lx = x; ly = y;
    menu_point(ui.overlay, x, y);
    int corner = fit_corner(x, y);
    if (corner >= 0) gtk_widget_set_cursor_from_name(ui.overlay, EDGE_CURSOR[corner]);
    else gtk_widget_set_cursor(ui.overlay, NULL);
    if (!auto_bar()) return;
    gboolean low = cfg.bar_mode != 2 && y >= gtk_widget_get_height(ui.overlay) - 70;   /* barre : près du bas seulement */
    if (!low && !ui.peek && !gtk_window_is_fullscreen(app.win)) return;
    if (low && !ui.peek) {
        if (hr_debug) g_message("barre de commandes affichée au survol, image %d px de haut", gtk_widget_get_height(ui.overlay));
        ui.peek = TRUE;
        apply_visibility();
    } else if (!low && ui.peek) return;                    /* le délai déjà lancé la masque */
    if (ui.peek_id) g_source_remove(ui.peek_id);
    ui.peek_id = g_timeout_add(2500, peek_off, NULL);
}

/* Fenêtre trop étroite pour les libellés : la barre passe en icônes, les noms restent en infobulle. */
static void bar_compact(void)
{
    static const struct { int id, full; const char *ico; } B[] = {
        { 1, S_btn_list, "☰" }, { 4, S_btn_guide, "☷" }, { 5, S_btn_lang, "♫" }, { 6, S_btn_rec, "●" },
        { 8, S_btn_recs, "▤" }, { 13, S_btn_side, "◫" }, { 10, S_btn_full, "⛶" }, { 11, S_btn_settings, "⚙" } };
    int w = gtk_widget_get_width(bar_sw);
    if (!ui.compact) gtk_widget_measure(ui.bar, GTK_ORIENTATION_HORIZONTAL, -1, &ui.bar_full, NULL, NULL, NULL);
    if (w <= 1 || !gtk_widget_get_visible(bar_sw)) return;
    gboolean c = w < ui.bar_full + 40;                     /* + un peu de place pour le nom de la chaîne */
    if (c == ui.compact) return;
    ui.compact = c;
    if (c) gtk_widget_add_css_class(ui.bar, "compact");
    else gtk_widget_remove_css_class(ui.bar, "compact");
    for (size_t i = 0; i < G_N_ELEMENTS(B); i++) gtk_button_set_label(GTK_BUTTON(ui.cbtn[B[i].id]), c ? B[i].ico : T(B[i].full));
    app_sleep_button();
    if (hr_debug) g_message("barre de commandes : %s (%d px, il en faut %d)", c ? "icônes" : "libellés", w, ui.bar_full);
}

void app_sleep_button(void)
{
    char *l = sleep_button_label(ui.compact);
    gtk_button_set_label(GTK_BUTTON(ui.cbtn[14]), l);
    g_free(l);
}

static void toggle_panel(void)
{
    if (gtk_window_is_fullscreen(app.win) || ui.ui_hidden) { ui.ui_hidden = FALSE; cfg.panel = TRUE; }
    else cfg.panel = !cfg.panel;
    apply_visibility();
    fit_refresh();
    cfg_save();
}

void app_show_keys(void) { ui_message(app.win, T(S_keys_title), T(S_keys_help)); }

static void on_play_digits(void)
{
    int i = -1;
    for (int k = 0; k < ui.nvis && i < 0; k++)
        if (!strcmp(app.ch.v[ui.vis[k]].num, ui.digits)) i = ui.vis[k];
    if (i < 0) i = playlist_find_num(&app.ch, ui.digits);
    if (i >= 0) app_play(i);
    else {
        char *s = TF(S_no_channel_num, ui.digits);
        app_flash(s);
        g_free(s);
    }
    ui.digits[0] = 0;
}

static gboolean digits_cb(gpointer p)
{
    (void)p;
    ui.digits_id = 0;
    on_play_digits();
    return G_SOURCE_REMOVE;
}

/* B : bordure fine (fenêtre sans barre de titre) / fenêtre normale */
static void set_thin(gboolean on)
{
    if (on == cfg.thin) return;
    cfg.thin = on;
    gtk_window_set_decorated(app.win, !on);
    apply_visibility();
    fit_refresh();
    cfg_save();
    app_flash(T(on ? S_thin_on : S_thin_off));
}

static void act_thin(gpointer p) { (void)p; set_thin(!cfg.thin); }

/* Bordure fine et synchro audio changées dans ⚙ Paramètres. */
void app_ui_options_changed(void)
{
    refresh_list_progs();                                  /* miniatures */
    gtk_window_set_decorated(app.win, !cfg.thin);
    ui.peek = FALSE;
    apply_visibility();
    fit_refresh();
    apply_volume();
}

/* T : taille prédéfinie suivante — la fenêtre est redimensionnée pour que l'image ait exactement cette taille
   (liste, barre et bordure comprises), sans dépasser l'écran. */
static void apply_size(int idx);

static gboolean apply_size_later(gpointer p) { apply_size(GPOINTER_TO_INT(p)); return G_SOURCE_REMOVE; }

static void apply_size(int idx)
{
    SizePreset ps[16];
    int n = parse_sizes(cfg.sizes, ps, 16);
    if (!n) { app_flash(T(S_no_sizes)); return; }
    if (idx < 0 || idx >= n) idx = 0;
    if (gtk_window_is_fullscreen(app.win) || gtk_window_is_maximized(app.win)) {
        gtk_window_unfullscreen(app.win);
        gtk_window_unmaximize(app.win);
        g_timeout_add(300, apply_size_later, GINT_TO_POINTER(idx));    /* une fois la fenêtre revenue */
        return;
    }
    int ww = gtk_widget_get_width(GTK_WIDGET(app.win)), wh = gtk_widget_get_height(GTK_WIDGET(app.win));
    int vw = gtk_widget_get_width(ui.overlay), vh = gtk_widget_get_height(ui.overlay);
    int w = ps[idx].w + MAX(0, ww - vw), h = ps[idx].h + MAX(0, wh - vh);
    gboolean clipped = FALSE;
    GdkSurface *sf = gtk_native_get_surface(GTK_NATIVE(app.win));
    GdkMonitor *mon = sf ? gdk_display_get_monitor_at_surface(gtk_widget_get_display(GTK_WIDGET(app.win)), sf) : NULL;
    if (mon) {
        GdkRectangle g;
        gdk_monitor_get_geometry(mon, &g);
        if (w > g.width) { w = g.width; clipped = TRUE; }
        if (h > g.height) { h = g.height; clipped = TRUE; }
    }
    gtk_window_set_default_size(app.win, w, h);
    fit_seen(w, h);
    cfg.fit = FALSE;
    cfg.size_idx = idx;
    cfg_save();
    if (hr_debug) g_message("taille : image %d×%d, fenêtre %d×%d (avant %d×%d, image %d×%d)", ps[idx].w, ps[idx].h, w, h, ww, wh, vw, vh);
    char *t = TF(clipped ? S_size_img_clip : S_size_img, ps[idx].w, ps[idx].h);
    app_flash(t);
    g_free(t);
}

static void act_size(gpointer p) { apply_size(GPOINTER_TO_INT(p) - 1); }

/* Touches de télécommande sans nom dans GDK (codes evdev du noyau, XF86…) */
#define GDK_KEY_OK_          0x10081160
#define GDK_KEY_Info_        0x10081166
#define GDK_KEY_Guide_       0x1008116a
#define GDK_KEY_ChannelUp_   0x10081192
#define GDK_KEY_ChannelDown_ 0x10081193

static void act_guide(gpointer p) { (void)p; guide_window_show(); }
static void act_lang(gpointer p) { (void)p; tracks_menu(menu_anchor(ui.btn_lang), app_sound_player()); }
static void act_rec(gpointer p) { (void)p; if (app.cur >= 0) rec_menu(menu_anchor(ui.btn_rec), app.cur); }
static void act_pip(gpointer p) { (void)p; pip_menu(menu_anchor(ui.btn_pip)); }
static void act_full(gpointer p) { (void)p; toggle_fullscreen(); }

/* ---- télécommande : choix d'une chaîne dans la liste, aux flèches ------- */
/* OK ouvre le choix : ↑/↓ déplacent la sélection sans changer de chaîne, OK regarde, Retour annule.  En plein
   écran (ou liste masquée) la liste s'affiche le temps du choix. */
static void nav_close(void)
{
    if (!ui.nav) return;
    ui.nav = FALSE;
    if (ui.nav_id) { g_source_remove(ui.nav_id); ui.nav_id = 0; }
    select_row(app.cur);
    apply_visibility();
}

static gboolean nav_timeout(gpointer p) { (void)p; ui.nav_id = 0; nav_close(); return G_SOURCE_REMOVE; }

static void nav_rearm(void)
{
    if (ui.nav_id) g_source_remove(ui.nav_id);
    ui.nav_id = g_timeout_add_seconds(12, nav_timeout, NULL);
}

static void nav_open(void)
{
    if (!ui.nvis) return;
    int p = vis_pos(app.cur);
    ui.nav = TRUE;
    apply_visibility();
    select_pos(MAX(p, 0));
    nav_rearm();
    if (hr_debug) g_message("choix de chaîne : ouvert");
}

static void km_run(int act, gboolean rep);
static gboolean nav_key(guint k)
{
    GtkListBoxRow *r = gtk_list_box_get_selected_row(GTK_LIST_BOX(ui.list));
    int s = r ? gtk_list_box_row_get_index(r) : 0, d = 0;
    switch (k) {
    case GDK_KEY_Up: d = -1; break;
    case GDK_KEY_Down: d = 1; break;
    case GDK_KEY_Left: case GDK_KEY_Page_Up: d = -8; break;
    case GDK_KEY_Right: case GDK_KEY_Page_Down: d = 8; break;
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: case GDK_KEY_OK_: {
        int i = r && s < ui.nvis ? ui.vis[s] : -1;
        nav_close();
        if (hr_debug) g_message("choix de chaîne : %d", s + 1);
        if (i >= 0 && (i != app.cur || !ui.playing)) app_play(i);
        return TRUE;
    }
    case GDK_KEY_Escape: case GDK_KEY_BackSpace: case GDK_KEY_Back: nav_close(); return TRUE;
    default: return FALSE;
    }
    if (d == 1 && s >= ui.nvis - 1) s = 0;                /* la liste boucle, une chaîne à la fois */
    else if (d == -1 && s <= 0) s = ui.nvis - 1;
    else s = CLAMP(s + d, 0, ui.nvis - 1);
    select_pos(s);
    nav_rearm();
    return TRUE;
}

static void toggle_guide(void)
{
    GtkWindow *g = guide_window_get();
    nav_close();
    if (g && gtk_window_is_active(g)) gtk_window_close(g); else guide_window_show();
}

static void cycle_audio(void)
{
    char *s = tracks_cycle_audio(app_sound_player());
    app_flash(s ? s : T(S_trk_none));
    g_free(s);
}

static void act_hide_ui(gpointer p);

static gboolean on_key(GtkEventControllerKey *c, guint kv, guint code, GdkModifierType st, gpointer ud)
{
    (void)c; (void)code; (void)ud;
    if (menu_any_open()) return FALSE;
    GtkWidget *foc = gtk_window_get_focus(app.win);
    if (foc && gtk_widget_get_ancestor(foc, GTK_TYPE_POPOVER)) return FALSE;   /* menu déroulant (groupe, playlist) */
    if ((st & GDK_CONTROL_MASK) && !(st & (GDK_ALT_MASK | GDK_SUPER_MASK)) &&
        ((kv >= GDK_KEY_1 && kv <= GDK_KEY_5) || (kv >= GDK_KEY_KP_1 && kv <= GDK_KEY_KP_5) || (code >= 10 && code <= 14))) {
        /* rangée des chiffres par sa position (clavier AZERTY : Ctrl+& …), ou pavé numérique */
        int i = kv >= GDK_KEY_KP_1 && kv <= GDK_KEY_KP_5 ? (int)(kv - GDK_KEY_KP_1)
              : kv >= GDK_KEY_1 && kv <= GDK_KEY_5 ? (int)(kv - GDK_KEY_1) : (int)code - 10;
        if (*pl_url(i)) app_pl_switch(i);                 /* Ctrl+1…5 : playlist mémorisée */
        return TRUE;
    }
    if (st & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK)) return FALSE;
    guint k = gdk_keyval_to_lower(kv);
    if ((k == GDK_KEY_Return || k == GDK_KEY_KP_Enter || k == GDK_KEY_OK_ || k == GDK_KEY_Escape || k == GDK_KEY_Back)
        && sleep_key(k != GDK_KEY_Escape && k != GDK_KEY_Back)) return TRUE;
    if ((k >= GDK_KEY_0 && k <= GDK_KEY_9) || (k >= GDK_KEY_KP_0 && k <= GDK_KEY_KP_9)) {
        int d = k >= GDK_KEY_KP_0 ? (int)(k - GDK_KEY_KP_0) : (int)(k - GDK_KEY_0);
        size_t n = strlen(ui.digits);
        if (n < 5) { ui.digits[n] = (char)('0' + d); ui.digits[n + 1] = 0; }
        app_flash(ui.digits);
        if (ui.digits_id) g_source_remove(ui.digits_id);
        ui.digits_id = g_timeout_add(1500, digits_cb, NULL);
        return TRUE;
    }
    if (ui.nav && !ui.digits_id && nav_key(k)) return TRUE;
    int ka = km_user(km_key_id(kv, code));
    if (ka >= 0 && !(ui.digits_id && k == GDK_KEY_Return)) { km_run(ka, FALSE); return TRUE; }
    switch (k) {
    case GDK_KEY_Left: case GDK_KEY_Page_Down: case GDK_KEY_KP_Subtract: zap(-1); return TRUE;
    case GDK_KEY_Right: case GDK_KEY_Page_Up: case GDK_KEY_KP_Add: zap(1); return TRUE;
    case GDK_KEY_Up: change_volume(5); return TRUE;
    case GDK_KEY_Down: change_volume(-5); return TRUE;
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: case GDK_KEY_OK_:
        if (ui.digits_id) { g_source_remove(ui.digits_id); ui.digits_id = 0; nav_close(); on_play_digits(); }
        else nav_open();
        return TRUE;
    case GDK_KEY_BackSpace: if (app.last >= 0) app_play(app.last); return TRUE;
    case GDK_KEY_F11: case GDK_KEY_f: toggle_fullscreen(); return TRUE;
    case GDK_KEY_Escape: case GDK_KEY_Back:
        if (gtk_window_is_fullscreen(app.win)) { gtk_window_unfullscreen(app.win); return TRUE; }
        if (ui.ui_hidden) { ui.ui_hidden = FALSE; apply_visibility(); return TRUE; }
        return FALSE;
    case GDK_KEY_h: act_hide_ui(NULL); return TRUE;
    case GDK_KEY_i: case GDK_KEY_Info_: show_hud_for(cfg.hud_secs > 0 ? cfg.hud_secs : 3); return TRUE;
    case GDK_KEY_space: case GDK_KEY_AudioPlay: case GDK_KEY_AudioPause: toggle_pause(); return TRUE;
    case GDK_KEY_d: ts_live(); return TRUE;
    case GDK_KEY_g: guide_window_show(); return TRUE;
    case GDK_KEY_Guide_: case GDK_KEY_Blue: toggle_guide(); return TRUE;
    case GDK_KEY_e: recordings_window_show(); return TRUE;
    case GDK_KEY_r: case GDK_KEY_AudioRecord: case GDK_KEY_Red: act_rec(NULL); return TRUE;
    case GDK_KEY_l: toggle_panel(); return TRUE;
    case GDK_KEY_AudioNext: case GDK_KEY_ChannelUp_: zap(1); return TRUE;
    case GDK_KEY_AudioPrev: case GDK_KEY_ChannelDown_: zap(-1); return TRUE;
    case GDK_KEY_v: case GDK_KEY_Yellow: case GDK_KEY_AudioCycleTrack: cycle_audio(); return TRUE;
    case GDK_KEY_u: case GDK_KEY_Subtitle: {
        char *s = tracks_cycle_spu(app_sound_player());
        app_flash(s ? s : T(S_trk_none));
        g_free(s);
        return TRUE;
    }
    case GDK_KEY_x: case GDK_KEY_Green: act_pip(NULL); return TRUE;
    case GDK_KEY_w: pip_swap(NULL); return TRUE;
    case GDK_KEY_j: side_toggle(NULL); return TRUE;
    case GDK_KEY_Tab: if (app.pip_idx >= 0) set_sound(!app.sound_on_pip); return TRUE;
    case GDK_KEY_m: toggle_mute(); return TRUE;
    case GDK_KEY_s: case GDK_KEY_AudioStop: stop_user(); return TRUE;
    case GDK_KEY_p: case GDK_KEY_F2: settings_window_show(); return TRUE;
    case GDK_KEY_b: set_thin(!cfg.thin); return TRUE;
    case GDK_KEY_t: apply_size(cfg.size_idx + 1); return TRUE;
    case GDK_KEY_question: case GDK_KEY_F1: app_show_keys(); return TRUE;
    default: return FALSE;
    }
}

/* ---- manette (pad.c) ----------------------------------------------------- */
static void win_key_free(gpointer p) { g_free(p); }
void app_win_key(GtkWidget *win, WinKeyFn fn, gpointer ud)
{
    WinKey *k = g_new(WinKey, 1);
    k->fn = fn;
    k->ud = ud;
    g_object_set_data_full(G_OBJECT(win), "hr-key", k, win_key_free);
}

/* Fenêtre active de l'appli, NULL si une autre appli est devant (la manette ne fait alors rien ici). */
static GtkWindow *active_window(void)
{
    GListModel *m = gtk_window_get_toplevels();
    GtkWindow *a = NULL;
    for (guint i = 0; i < g_list_model_get_n_items(m) && !a; i++) {
        GtkWindow *w = g_list_model_get_item(m, i);
        if (gtk_window_is_active(w)) a = w;
        g_object_unref(w);
    }
    if (!a && g_getenv("HR_PAD_BG")) a = guide_window_get() ? guide_window_get() : app.win;   /* essais */
    return a;
}

static guint pad_key(int b)
{
    switch (b) {
    case PAD_UP: return GDK_KEY_Up;
    case PAD_DOWN: return GDK_KEY_Down;
    case PAD_LEFT: return GDK_KEY_Left;
    case PAD_RIGHT: return GDK_KEY_Right;
    case PAD_LB: return GDK_KEY_Page_Up;
    case PAD_RB: return GDK_KEY_Page_Down;
    case PAD_A: return GDK_KEY_Return;
    case PAD_B: return GDK_KEY_Escape;
    default: return 0;
    }
}

/* Menu ou fenêtre ordinaire : la croix déplace le focus, A valide, B ferme. */
static void pad_focus(GtkWindow *w, GtkWidget *pop, int b)
{
    GtkWidget *in = pop ? pop : GTK_WIDGET(w), *f = gtk_window_get_focus(w);
    switch (b) {
    case PAD_UP: if (!gtk_widget_child_focus(in, GTK_DIR_UP)) gtk_widget_child_focus(in, GTK_DIR_TAB_BACKWARD); break;
    case PAD_DOWN: if (!gtk_widget_child_focus(in, GTK_DIR_DOWN)) gtk_widget_child_focus(in, GTK_DIR_TAB_FORWARD); break;
    case PAD_LEFT: gtk_widget_child_focus(in, GTK_DIR_LEFT); break;
    case PAD_RIGHT: gtk_widget_child_focus(in, GTK_DIR_RIGHT); break;
    case PAD_LB: gtk_widget_child_focus(in, GTK_DIR_TAB_BACKWARD); break;
    case PAD_RB: gtk_widget_child_focus(in, GTK_DIR_TAB_FORWARD); break;
    case PAD_A: if (f) gtk_widget_activate(f); break;
    case PAD_B: if (pop) gtk_popover_popdown(GTK_POPOVER(pop)); else gtk_window_close(w); break;
    }
}

/* Action choisie par l'utilisateur (⚙ Paramètres › Manette / télécommande). */
static void km_run(int act, gboolean rep)
{
    if (rep && !km_repeats(act)) return;
    if (ui.nav) switch (act) {                             /* choix d'une chaîne dans la liste */
        case KA_OK: nav_key(GDK_KEY_Return); return;
        case KA_CHUP: case KA_VOLUP: nav_key(GDK_KEY_Up); return;
        case KA_CHDOWN: case KA_VOLDOWN: nav_key(GDK_KEY_Down); return;
        case KA_BACK: nav_close(); return;
    }
    switch (act) {
    case KA_OK:
        if (ui.digits_id) { g_source_remove(ui.digits_id); ui.digits_id = 0; on_play_digits(); }
        else nav_open();
        break;
    case KA_CHUP: zap(1); break;
    case KA_CHDOWN: zap(-1); break;
    case KA_LAST: if (app.last >= 0) app_play(app.last); break;
    case KA_VOLUP: change_volume(5); break;
    case KA_VOLDOWN: change_volume(-5); break;
    case KA_MUTE: toggle_mute(); break;
    case KA_PAUSE: toggle_pause(); break;
    case KA_STOP: stop_user(); break;
    case KA_LIVE: ts_live(); break;
    case KA_GUIDE: toggle_guide(); break;
    case KA_RECS: recordings_window_show(); break;
    case KA_RECORD: act_rec(NULL); break;
    case KA_INFO: show_hud_for(cfg.hud_secs > 0 ? cfg.hud_secs : 3); break;
    case KA_PIP: act_pip(NULL); break;
    case KA_SWAP: pip_swap(NULL); break;
    case KA_SIDE: side_toggle(NULL); break;
    case KA_AUDIO: cycle_audio(); break;
    case KA_SUBS: {
        char *s = tracks_cycle_spu(app_sound_player());
        app_flash(s ? s : T(S_trk_none));
        g_free(s);
        break;
    }
    case KA_FULL: toggle_fullscreen(); break;
    case KA_BACK:
        if (gtk_window_is_fullscreen(app.win)) gtk_window_unfullscreen(app.win);
        else if (ui.ui_hidden) { ui.ui_hidden = FALSE; apply_visibility(); }
        break;
    case KA_LIST: toggle_panel(); break;
    case KA_SETTINGS: settings_window_show(); break;
    case KA_SIZE: apply_size(cfg.size_idx + 1); break;
    }
}

void app_pad(int b, gboolean rep)
{
    GtkWindow *w = active_window();
    if (!w) return;
    guint id = KM_PAD | (guint)g_bit_nth_lsf((gulong)b, -1);
    int ka = km_user(id);
    if (!rep && settings_km_input(w, id)) return;           /* essai ou affectation dans les Paramètres */
    if (hr_debug && !rep) g_message("manette : bouton %#x", b);
    GtkWidget *f = gtk_window_get_focus(w), *pop = f ? gtk_widget_get_ancestor(f, GTK_TYPE_POPOVER) : NULL;
    if (pop && gtk_widget_get_mapped(pop)) { pad_focus(w, pop, b); return; }
    if (w != app.win) {
        WinKey *k = g_object_get_data(G_OBJECT(w), "hr-key");
        gboolean guide = w == guide_window_get();
        if (guide && ((b == PAD_Y && ka < 0) || b == PAD_B || (ka == KA_GUIDE && !pad_key(b)))) { gtk_window_close(w); return; }
        guint kv = guide && b == PAD_X ? GDK_KEY_r : !guide && b == PAD_A ? GDK_KEY_space : pad_key(b);
        if (!kv && ka == KA_OK) kv = GDK_KEY_Return;
        if (!kv && ka == KA_BACK) kv = GDK_KEY_Escape;
        if (!k) pad_focus(w, NULL, b);
        else if (kv) k->fn(NULL, kv, 0, 0, k->ud);
        return;
    }
    if (!rep && (b == PAD_A || b == PAD_B) && sleep_key(b == PAD_A)) return;
    if (ui.nav) {
        guint kv = b == PAD_START ? GDK_KEY_Escape : pad_key(b);
        if (kv) { nav_key(kv); return; }
    }
    if (ka >= 0) { km_run(ka, rep); return; }         /* rôle choisi dans les Paramètres */
    if (rep && !(b & (PAD_UP | PAD_DOWN))) return;        /* bouton maintenu : le volume, pas le zapping */
    switch (b) {
    case PAD_UP: change_volume(5); break;
    case PAD_DOWN: change_volume(-5); break;
    case PAD_LEFT: case PAD_LB: zap(-1); break;
    case PAD_RIGHT: case PAD_RB: zap(1); break;
    case PAD_A: toggle_pause(); break;
    case PAD_B: if (gtk_window_is_fullscreen(app.win)) gtk_window_unfullscreen(app.win); break;
    case PAD_X: act_rec(NULL); break;
    case PAD_Y: toggle_guide(); break;
    case PAD_LT: act_pip(NULL); break;
    case PAD_RT: cycle_audio(); break;
    case PAD_START: nav_open(); break;
    case PAD_BACK: show_hud_for(cfg.hud_secs > 0 ? cfg.hud_secs : 3); break;
    case PAD_L3: toggle_mute(); break;
    case PAD_R3: toggle_fullscreen(); break;
    }
}

static void on_row_activated(GtkListBox *b, GtkListBoxRow *r, gpointer ud)
{
    (void)b; (void)ud;
    int k = gtk_list_box_row_get_index(r);
    if (!ui.selecting && k >= 0 && k < ui.nvis) app_play(ui.vis[k]);
}

static void on_group_changed(GObject *o, GParamSpec *ps, gpointer ud)
{
    (void)ps; (void)ud;
    if (ui.grp_lock) return;
    guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(o));
    if (sel == GTK_INVALID_LIST_POSITION) return;
    if (sel == 0 || (int)sel > ui.ngrp) cfg_set(&cfg.group, "*");
    else cfg_set(&cfg.group, strcmp(ui.grp[sel - 1], GRP_NONE) ? ui.grp[sel - 1] : ":none:");
    cfg_save();
    rebuild_visible();
    build_list();
    select_row(app.cur);
}

static GtkWidget *ctx_row;
static void ctx_play(gpointer p) { app_play(GPOINTER_TO_INT(p) - 1); }
static void ctx_rec(gpointer p) { rec_menu(ctx_row ? ctx_row : ui.list, GPOINTER_TO_INT(p) - 1); }
static void ctx_pip(gpointer p) { app_start_pip(GPOINTER_TO_INT(p) - 1); }
static void ctx_rename(gpointer p) { settings_channels_rename(GPOINTER_TO_INT(p) - 1); }
static void ctx_hide(gpointer p)
{
    app_channel_hide(GPOINTER_TO_INT(p) - 1, TRUE);
    settings_channels_refresh();
}
static void ctx_web(gpointer p)
{
    (void)p;
    cfg.show_web = !cfg.show_web;
    cfg_save();
    rebuild_groups();
    rebuild_visible();
    fill_group_dd();
    build_list();
    select_row(app.cur);
}

/* Clic droit sur une chaîne : Regarder, Enregistrer, Encart, liens web affichés ou non. */
static void on_list_click(GtkGestureClick *g, int n, double x, double y, gpointer ud)
{
    (void)n; (void)ud;
    GtkListBoxRow *r = gtk_list_box_get_row_at_y(GTK_LIST_BOX(ui.list), (int)y);
    int k = r ? gtk_list_box_row_get_index(r) : -1;
    gboolean web = FALSE;
    for (int i = 0; i < app.ch.n && !web; i++) web = app.ch.v[i].web;
    if ((k < 0 || k >= ui.nvis) && !web) return;
    gtk_gesture_set_state(GTK_GESTURE(g), GTK_EVENT_SEQUENCE_CLAIMED);
    ctx_row = r ? GTK_WIDGET(r) : NULL;
    GtkWidget *m = menu_new(ui.list);
    if (k >= 0 && k < ui.nvis) {
        gpointer d = GINT_TO_POINTER(ui.vis[k] + 1);
        menu_add(m, T(S_ctx_play), ctx_play, d, NULL);
        menu_add(m, T(S_ctx_rec), ctx_rec, d, NULL);
        menu_add(m, T(S_ctx_pip), ctx_pip, d, NULL);
        menu_add_separator(m);
        menu_add(m, T(S_ch_menu_rename), ctx_rename, d, NULL);
        menu_add(m, T(S_ch_menu_hide), ctx_hide, d, NULL);
    }
    if (web) {
        if (k >= 0 && k < ui.nvis) menu_add_separator(m);
        char *l = g_strdup_printf("%s%s", cfg.show_web ? "✓ " : "", T(S_show_web));
        menu_add(m, l, ctx_web, NULL, NULL);
        g_free(l);
    }
    menu_popup_at(m, x, y);
}

static void on_vol(GtkRange *r, gpointer ud)
{
    (void)ud;
    if (ui.selecting) return;
    cfg.volume = (int)gtk_range_get_value(r);
    ui.muted = FALSE;
    apply_volume();
}

/* Clic droit › Format d'image, Désentrelacement : appliqués tout de suite, comme dans ⚙ Paramètres. */
static double menu_x, menu_y;

static void act_aspect(gpointer p)
{
    cfg_set(&cfg.aspect, TV(A_aspect)[GPOINTER_TO_INT(p) - 1]);
    cfg_save();
    video_update_aspect(ui.vo);
    if (app.pip_idx >= 0) video_update_aspect(ui.pvo);
    fit_refresh();
    if (hr_debug) g_message("format d'image : « %s »", cfg.aspect);
}

static void act_deint(gpointer p)
{
    cfg_set(&cfg.deint, TV(A_deint)[GPOINTER_TO_INT(p) - 1]);
    cfg_save();
    if (app.mp) app_apply_deinterlace(app.mp);
    if (app.pip_idx >= 0) app_apply_deinterlace(app.pip);
}

static void act_settings(gpointer p) { (void)p; settings_window_show(); }
static void act_list(gpointer p) { (void)p; toggle_panel(); }

static void act_choice(gpointer p)
{
    int a = GPOINTER_TO_INT(p);
    const char *now = a == A_aspect ? cfg.aspect : cfg.deint;
    GtkWidget *m = menu_new(ui.overlay);
    for (int i = 0; TA(a)[i]; i++) {
        char *l = g_strdup_printf("%s%s", strcmp(TV(a)[i], now) ? "" : "✓ ", TA(a)[i]);
        menu_add(m, l, a == A_aspect ? act_aspect : act_deint, GINT_TO_POINTER(i + 1), NULL);
        g_free(l);
    }
    menu_popup_at(m, menu_x, menu_y);
}

static void act_hide_ui(gpointer p) { (void)p; ui.ui_hidden = !ui.ui_hidden; ui.peek = FALSE; apply_visibility(); fit_refresh(); }

void app_show_about(GtkWindow *parent)
{
    char *t0 = TF(S_about_text, "https://github.com/" UPD_REPO "/issues", "https://popov2026.github.io/VlcMaster-V2/");
    char *t = g_strdup_printf("%s\n\nCHANGELOG :\nhttps://github.com/" UPD_REPO "/blob/main/CHANGELOG%s.md", t0,
                              i18n_lang() == 0 ? ".fr" : "");
    g_free(t0);
    ui_links(parent, T(S_about_title), APP_NAME " " APP_VERSION, t);
    g_free(t);
}

static void act_about(gpointer p) { (void)p; app_show_about(app.win); }

static void act_pause(gpointer p) { (void)p; toggle_pause(); }
static void act_zap(gpointer p) { zap(GPOINTER_TO_INT(p)); }
static void act_mute(gpointer p) { (void)p; toggle_mute(); }
static void act_recs(gpointer p) { (void)p; recordings_window_show(); }
static void act_keys(gpointer p) { (void)p; app_show_keys(); }
static void act_quit(gpointer p) { (void)p; gtk_window_close(app.win); }
static void act_play_ch(gpointer p) { app_play(GPOINTER_TO_INT(p) - 1); }
static void act_channel(gpointer p) { (void)p; channel_chooser(ui.overlay, act_play_ch); }
static void act_volume(gpointer p) { change_volume(GPOINTER_TO_INT(p) - 1 - cfg.volume); }

static void act_volumes(gpointer p)
{
    (void)p;
    GtkWidget *m = menu_new(ui.overlay);
    for (int v = 150; v >= 0; v -= 25) {
        char *l = g_strdup_printf("%s%d %%", v == cfg.volume ? "✓ " : "", v);
        menu_add(m, l, act_volume, GINT_TO_POINTER(v + 1), NULL);
        g_free(l);
    }
    menu_popup_at(m, menu_x, menu_y);
}

static void act_sleep(gpointer p)
{
    (void)p;
    GtkWidget *m = menu_new(ui.overlay);
    sleep_menu_fill(m);
    menu_popup_at(m, menu_x, menu_y);
}

/* Libellé avec « … » (ouvre un autre menu) ou « ✓ » (en service). */
static void menu_add_fmt(GtkWidget *m, const char *fmt, const char *label, MenuFn fn)
{
    char *l = g_strdup_printf(fmt, label);
    menu_add(m, l, fn, NULL, NULL);
    g_free(l);
}

/* Clic droit sur l'image : tout ce que fait la barre de commandes, qui peut être masquée. */
static void video_menu(double x, double y)
{
    menu_x = x;
    menu_y = y;
    menu_point(ui.overlay, x, y);
    /* Pas de barre de commandes (réglage « Masquée » ou interface masquée) : le menu contient toutes ses fonctions ;
       sinon, le menu court. */
    gboolean all = cfg.bar_mode == 2 || ui.ui_hidden;
    if (hr_debug) g_message("clic droit sur l'image, barre %s, menu %s", gtk_widget_get_mapped(bar_sw) ? "affichée" : "masquée", all ? "complet" : "court");
    GtkWidget *m = menu_new(ui.overlay);
    char *sl = sleep_menu_label();
    if (all) {
        if (ui.nvis) menu_add_fmt(m, "%s…", T(S_pip_change), act_channel);
        menu_add(m, T(S_km_act_chdown), act_zap, GINT_TO_POINTER(-1), NULL);
        menu_add(m, T(S_km_act_chup), act_zap, GINT_TO_POINTER(1), NULL);
        menu_add_separator(m);
        if (app.cur >= 0) menu_add(m, T(S_km_act_pause), act_pause, NULL, NULL);
        if (ts_active() && (ts_paused() || ts_delay_ms() >= 1000)) menu_add(m, T(S_ts_back_live), act_live, NULL, NULL);
        if (app.cur >= 0 && ui.playing && !app.live_paused) menu_add(m, T(S_menu_stop), act_stop, NULL, NULL);
        menu_add_fmt(m, ui.muted ? "✓ %s" : "%s", T(S_km_act_mute), act_mute);
        char *vl = TF(S_volume_pct, cfg.volume);
        menu_add_fmt(m, "%s…", vl, act_volumes);
        g_free(vl);
        menu_add_separator(m);
        menu_add(m, T(S_btn_guide), act_guide, NULL, NULL);
        menu_add_fmt(m, "%s…", T(S_btn_lang), act_lang);
        if (app.cur >= 0) menu_add(m, T(S_ctx_rec), act_rec, NULL, NULL);
        menu_add(m, T(S_btn_recs), act_recs, NULL, NULL);
        menu_add(m, sl, act_sleep, NULL, NULL);
        menu_add_fmt(m, "%s…", T(S_km_act_pip), act_pip);
        menu_add(m, T(side_shown() ? S_side_off : S_side_on), side_toggle, NULL, NULL);
        menu_add(m, T(S_btn_full), act_full, NULL, NULL);
    } else {
        if (ts_active() && (ts_paused() || ts_delay_ms() >= 1000)) menu_add(m, T(S_ts_back_live), act_live, NULL, NULL);
        menu_add(m, T(S_btn_guide), act_guide, NULL, NULL);
        menu_add(m, T(S_btn_lang), act_lang, NULL, NULL);
        if (app.cur >= 0) menu_add(m, T(S_ctx_rec), act_rec, NULL, NULL);
        menu_add(m, sl, act_sleep, NULL, NULL);
        menu_add(m, T(S_btn_pip), act_pip, NULL, NULL);
        menu_add(m, T(side_shown() ? S_side_off : S_side_on), side_toggle, NULL, NULL);
        menu_add(m, T(S_btn_full), act_full, NULL, NULL);
        if (app.cur >= 0 && ui.playing && !app.live_paused) menu_add(m, T(S_menu_stop), act_stop, NULL, NULL);
    }
    g_free(sl);
    menu_add_separator(m);
    static const int ch[2][2] = { { S_set_aspect, A_aspect }, { S_set_deint, A_deint } };
    for (int i = 0; i < 2; i++) {
        char *l = g_strdup_printf("%s…", T(ch[i][0]));
        menu_add(m, l, act_choice, GINT_TO_POINTER(ch[i][1]), NULL);
        g_free(l);
    }
    menu_add_separator(m);
    char *hl = g_strdup_printf("%s%s", ui.ui_hidden ? "✓ " : "", T(S_menu_hide_ui));
    menu_add(m, hl, act_hide_ui, NULL, NULL);
    g_free(hl);
    menu_add(m, T(S_btn_list), act_list, NULL, NULL);
    menu_add(m, T(S_btn_settings), act_settings, NULL, NULL);
    menu_add(m, T(cfg.thin ? S_thin_off : S_menu_thin), act_thin, NULL, NULL);
    SizePreset ps[16];
    int n = parse_sizes(cfg.sizes, ps, 16);
    for (int i = 0; i < n; i++) {                       /* tailles prédéfinies de l'image (T) */
        char *l = g_strdup_printf("%s  %s  (%d×%d)", i == cfg.size_idx ? "✓" : "▣", ps[i].label, ps[i].w, ps[i].h);
        menu_add(m, l, act_size, GINT_TO_POINTER(i + 1), NULL);
        g_free(l);
    }
    menu_add_separator(m);
    if (all) menu_add(m, T(S_keys_title), act_keys, NULL, NULL);
    menu_add(m, T(S_about_title), act_about, NULL, NULL);
    if (all) menu_add(m, T(S_quit), act_quit, NULL, NULL);      /* fenêtre sans barre de titre */
    menu_popup_at(m, x, y);
}

static void on_video_click(GtkGestureClick *g, int n, double x, double y, gpointer ud)
{
    (void)ud;
    guint btn = gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(g));
    GtkWidget *w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g));
    graphene_point_t in = GRAPHENE_POINT_INIT((float)x, (float)y), out;
    if (gtk_widget_compute_point(w, ui.overlay, &in, &out)) { x = out.x; y = out.y; }
    if (btn == GDK_BUTTON_SECONDARY) { video_menu(x, y); return; }
    if (btn != GDK_BUTTON_PRIMARY) return;
    if (n == 2) toggle_fullscreen();
    else show_hud();
    if (n == 1 && w == ui.frame && side_shown() && app.sound_on_pip) set_sound(FALSE);   /* le son suit l'image cliquée */
    gtk_widget_grab_focus(ui.overlay);
}

static void on_pip_press(GtkGestureClick *g, int n, double x, double y, gpointer ud)
{
    (void)n; (void)x; (void)y; (void)ud;
    if (gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(g)) != GDK_BUTTON_SECONDARY) return;
    gtk_gesture_set_state(GTK_GESTURE(g), GTK_EVENT_SEQUENCE_CLAIMED);
    pip_menu(ui.pip_box);
}

/* Bouton relâché sans avoir tiré l'encart : le son. */
static void on_pip_click(GtkGestureClick *g, int n, double x, double y, gpointer ud)
{
    (void)n; (void)x; (void)y; (void)ud;
    if (gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(g)) != GDK_BUTTON_PRIMARY || pdrag.on) return;
    gtk_gesture_set_state(GTK_GESTURE(g), GTK_EVENT_SEQUENCE_CLAIMED);   /* ne pas transmettre à l'image principale */
    if (!side_shown()) set_sound(!app.sound_on_pip);
    else if (!app.sound_on_pip) set_sound(TRUE);
}

static gboolean on_scroll(GtkEventControllerScroll *c, double dx, double dy, gpointer ud)
{
    (void)c; (void)dx; (void)ud;
    if (dy < 0) change_volume(5);
    else if (dy > 0) change_volume(-5);
    return TRUE;
}

static void on_btn(GtkButton *b, gpointer ud)
{
    (void)b;
    switch (GPOINTER_TO_INT(ud)) {
    case 1: toggle_panel(); break;
    case 2: zap(-1); break;
    case 3: zap(1); break;
    case 4: guide_window_show(); break;
    case 5: act_lang(NULL); break;
    case 6: act_rec(NULL); break;
    case 7: act_pip(NULL); break;
    case 8: recordings_window_show(); break;
    case 9: toggle_mute(); break;
    case 10: toggle_fullscreen(); break;
    case 11: settings_window_show(); break;
    case 12: app_show_keys(); break;
    case 13: side_toggle(NULL); break;
    case 14: { GtkWidget *m = menu_new(ui.cbtn[14]); sleep_menu_fill(m); menu_popup(m); break; }
    }
}

static GtkWidget *bar_button(const char *label, int id, const char *tip)
{
    GtkWidget *b = gtk_button_new_with_label(label);
    gtk_widget_add_css_class(b, "flat");
    gtk_widget_set_focus_on_click(b, FALSE);
    if (tip) {
        const char *n = strchr(label, ' ');                /* « ⚙ Paramètres » → « Paramètres  (P) » */
        n = n && (guchar)label[0] >= 0x80 ? n + 1 : label;
        char *t = id == 12 || id == 14 || id == 2 || id == 3 || id == 9 ? g_strdup(tip) : g_strdup_printf("%s  (%s)", n, tip);
        gtk_widget_set_tooltip_text(b, t);
        g_free(t);
    }
    ui.cbtn[id] = b;
    g_signal_connect(b, "clicked", G_CALLBACK(on_btn), GINT_TO_POINTER(id));
    gtk_box_append(GTK_BOX(ui.bar), b);
    return b;
}

static const char *CSS =
    ".video { background: black; }\n"
    ".status { color: white; font-size: 15pt; background: rgba(0,0,0,0.55); border-radius: 10px; padding: 14px 22px; }\n"
    ".flash { color: white; font-size: 13pt; background: rgba(0,0,0,0.70); border-radius: 8px; padding: 8px 16px; }\n"
    ".hud { background: rgba(0,0,0,0.68); border-radius: 10px; padding: 10px 16px; color: white; }\n"
    ".hud .title { font-size: 17pt; font-weight: bold; }\n"
    ".hud .prog { font-size: 12pt; }\n"
    ".hud .next { font-size: 10pt; color: #c8c8c8; }\n"
    ".rec { color: white; background: #c62828; font-weight: bold; border-radius: 6px; padding: 4px 10px; }\n"
    "button.tsbadge { color: #fafafc; background: rgba(150,70,0,0.92); background-image: none; border: none; box-shadow: none;"
    " border-radius: 999px; padding: 5px 16px; font-weight: 600; }\n"
    "button.tsbadge.paused { background: rgba(16,17,22,0.92); }\n"
    ".pip { border: 2px solid rgba(255,255,255,0.35); background: black; }\n"
    ".pip.active { border-color: #ffb300; }\n"
    ".sideimg { border: 2px solid rgba(255,255,255,0.35); }\n"
    ".sideimg.active { border-color: #ffb300; }\n"
    ".pip .piplbl { color: white; background: rgba(0,0,0,0.6); padding: 2px 6px; font-size: 9pt; }\n"
    ".pipbar { background: rgba(16,17,22,0.88); }\n"
    ".pipbar button { color: #f5f5fa; background: none; border: none; box-shadow: none; border-radius: 0; min-height: 28px;"
    " min-width: 0; padding: 0 10px; font-size: 10pt; font-weight: normal; }\n"
    ".pipbar button:hover { background: rgba(255,255,255,0.18); }\n"
    ".chname { font-weight: bold; }\n"
    ".chprog { font-size: 9pt; opacity: 0.7; }\n"
    ".compact button { min-width: 0; padding-left: 8px; padding-right: 8px; }\n"
    ".chbar { min-height: 3px; }\n"
    ".chbar trough, .chbar progress { min-height: 3px; }\n"
    ".chbadge { color: white; font-size: 8pt; font-weight: bold; border-radius: 6px; padding: 1px 6px; }\n"
    ".chbadge.tvb { background: #006ecd; }\n"
    ".chbadge.pipb { background: #eb8214; }\n"
    ".chrow { padding: 3px 6px; }\n"
    ".controls { padding: 2px 4px; }\n"
    ".over { background: @theme_bg_color; }\n"
    ".chanlbl { font-weight: bold; margin: 0 8px; }\n"
    "button.recording { color: #e53935; }\n"
    ".banner { background: #1565c0; color: white; padding: 4px 10px; }\n"
    ".banner button { color: white; }\n"
    "button.menuitem { padding: 4px 12px; }\n"
    ".guide-status { padding: 6px 10px; }\n";

static GtkWidget *overlay_label(const char *css, GtkAlign h, GtkAlign v)
{
    GtkWidget *l = gtk_label_new("");
    gtk_widget_add_css_class(l, css);
    gtk_widget_set_halign(l, h);
    gtk_widget_set_valign(l, v);
    gtk_widget_set_can_target(l, FALSE);
    gtk_label_set_wrap(GTK_LABEL(l), TRUE);
    gtk_label_set_justify(GTK_LABEL(l), GTK_JUSTIFY_CENTER);
    gtk_widget_set_visible(l, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(ui.overlay), l);
    return l;
}

static void build_ui(void)
{
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css, CSS);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *top = gtk_overlay_new();          /* au-dessus de tout : animation de lancement */
    gtk_overlay_set_child(GTK_OVERLAY(top), root);
    gtk_window_set_child(app.win, top);
    splash_attach(GTK_OVERLAY(top));

    /* bandeau de mise à jour */
    ui.banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(ui.banner, "banner");
    gtk_widget_set_visible(ui.banner, FALSE);
    gtk_box_append(GTK_BOX(root), ui.banner);

    ui.paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_vexpand(ui.paned, TRUE);
    gtk_box_append(GTK_BOX(root), ui.paned);

    /* liste des chaînes */
    ui.side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_margin_start(hdr, 8);
    gtk_widget_set_margin_end(hdr, 8);
    gtk_widget_set_margin_top(hdr, 6);
    gtk_widget_set_margin_bottom(hdr, 6);
    GtkWidget *ht = gtk_label_new(T(S_channels));
    gtk_widget_add_css_class(ht, "heading");
    gtk_box_append(GTK_BOX(hdr), ht);
    ui.count_lbl = gtk_label_new("");
    gtk_widget_add_css_class(ui.count_lbl, "dim-label");
    gtk_widget_set_hexpand(ui.count_lbl, TRUE);
    gtk_label_set_xalign(GTK_LABEL(ui.count_lbl), 1);
    gtk_box_append(GTK_BOX(hdr), ui.count_lbl);
    gtk_box_append(GTK_BOX(ui.side), hdr);
    ui.pl_dd = gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(NULL)), NULL);
    gtk_widget_set_margin_start(ui.pl_dd, 8);
    gtk_widget_set_margin_end(ui.pl_dd, 8);
    gtk_widget_set_margin_bottom(ui.pl_dd, 6);
    gtk_widget_set_tooltip_text(ui.pl_dd, "Ctrl+1…5");
    g_signal_connect(ui.pl_dd, "notify::selected", G_CALLBACK(on_pl_changed), NULL);
    gtk_box_append(GTK_BOX(ui.side), ui.pl_dd);
    ui.grp_dd = gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(NULL)), NULL);
    gtk_widget_set_margin_start(ui.grp_dd, 8);
    gtk_widget_set_margin_end(ui.grp_dd, 8);
    gtk_widget_set_margin_bottom(ui.grp_dd, 6);
    gtk_widget_set_visible(ui.grp_dd, FALSE);
    g_signal_connect(ui.grp_dd, "notify::selected", G_CALLBACK(on_group_changed), NULL);
    gtk_box_append(GTK_BOX(ui.side), ui.grp_dd);
    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(sw, TRUE);
    ui.list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(ui.list), GTK_SELECTION_SINGLE);
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(ui.list), TRUE);
    gtk_widget_add_css_class(ui.list, "navigation-sidebar");
    g_signal_connect(ui.list, "row-activated", G_CALLBACK(on_row_activated), NULL);
    GtkGesture *lc = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(lc), GDK_BUTTON_SECONDARY);
    g_signal_connect(lc, "pressed", G_CALLBACK(on_list_click), NULL);
    gtk_widget_add_controller(ui.list, GTK_EVENT_CONTROLLER(lc));
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), ui.list);
    ui.list_sw = sw;
    GtkAdjustment *la = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
    g_signal_connect(la, "value-changed", G_CALLBACK(on_list_scrolled), NULL);
    g_signal_connect(la, "changed", G_CALLBACK(on_list_scrolled), NULL);
    gtk_box_append(GTK_BOX(ui.side), sw);
    gtk_widget_set_size_request(ui.side, 200, -1);
    gtk_paned_set_start_child(GTK_PANED(ui.paned), ui.side);
    gtk_paned_set_resize_start_child(GTK_PANED(ui.paned), FALSE);
    gtk_paned_set_shrink_start_child(GTK_PANED(ui.paned), FALSE);
    gtk_paned_set_position(GTK_PANED(ui.paned), 270);

    /* image */
    ui.overlay = gtk_overlay_new();
    gtk_widget_add_css_class(ui.overlay, "video");
    gtk_widget_set_hexpand(ui.overlay, TRUE);
    gtk_widget_set_focusable(ui.overlay, TRUE);
    ui.frame = gtk_aspect_frame_new(0.5f, 0.5f, 16.0f / 9, FALSE);
    ui.pic = gtk_picture_new();
    gtk_aspect_frame_set_child(GTK_ASPECT_FRAME(ui.frame), ui.pic);
    /* l'image est posée sur un fond vide : en côte à côte, on_side_position lui donne la moitié gauche */
    GtkWidget *base = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_overlay_set_child(GTK_OVERLAY(ui.overlay), base);
    gtk_overlay_add_overlay(GTK_OVERLAY(ui.overlay), ui.frame);
    g_signal_connect(ui.overlay, "get-child-position", G_CALLBACK(on_side_position), NULL);
    gtk_paned_set_end_child(GTK_PANED(ui.paned), ui.overlay);
    gtk_paned_set_shrink_end_child(GTK_PANED(ui.paned), FALSE);

    ui.status = overlay_label("status", GTK_ALIGN_CENTER, GTK_ALIGN_CENTER);
    ui.flash = overlay_label("flash", GTK_ALIGN_CENTER, GTK_ALIGN_END);
    gtk_widget_set_margin_bottom(ui.flash, 40);
    ui.ts_badge = gtk_button_new_with_label("");
    gtk_widget_add_css_class(ui.ts_badge, "tsbadge");
    gtk_widget_set_halign(ui.ts_badge, GTK_ALIGN_END);
    gtk_widget_set_valign(ui.ts_badge, GTK_ALIGN_START);
    gtk_widget_set_margin_top(ui.ts_badge, 14);
    gtk_widget_set_margin_end(ui.ts_badge, 14);
    gtk_widget_set_focusable(ui.ts_badge, FALSE);
    gtk_widget_set_cursor_from_name(ui.ts_badge, "pointer");
    gtk_widget_set_tooltip_text(ui.ts_badge, T(S_ts_back_live));
    gtk_widget_set_visible(ui.ts_badge, FALSE);
    g_signal_connect(ui.ts_badge, "clicked", G_CALLBACK(on_ts_badge), NULL);
    gtk_overlay_add_overlay(GTK_OVERLAY(ui.overlay), ui.ts_badge);
    ui.rec_ind = overlay_label("rec", GTK_ALIGN_END, GTK_ALIGN_START);
    gtk_widget_set_margin_top(ui.rec_ind, 14);
    gtk_widget_set_margin_end(ui.rec_ind, 14);

    ui.hud = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(ui.hud, "hud");
    gtk_widget_set_halign(ui.hud, GTK_ALIGN_START);
    gtk_widget_set_valign(ui.hud, GTK_ALIGN_START);
    gtk_widget_set_margin_start(ui.hud, 20);
    gtk_widget_set_margin_top(ui.hud, 20);
    gtk_widget_set_can_target(ui.hud, FALSE);
    gtk_widget_set_size_request(ui.hud, 360, -1);
    ui.hud_title = gtk_label_new("");
    gtk_widget_add_css_class(ui.hud_title, "title");
    ui.hud_prog = gtk_label_new("");
    gtk_widget_add_css_class(ui.hud_prog, "prog");
    ui.hud_bar = gtk_progress_bar_new();
    ui.hud_next = gtk_label_new("");
    gtk_widget_add_css_class(ui.hud_next, "next");
    GtkWidget *hl[] = { ui.hud_title, ui.hud_prog, ui.hud_next };
    for (int i = 0; i < 3; i++) {
        gtk_label_set_xalign(GTK_LABEL(hl[i]), 0);
        gtk_label_set_ellipsize(GTK_LABEL(hl[i]), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(hl[i]), 60);
    }
    gtk_box_append(GTK_BOX(ui.hud), ui.hud_title);
    gtk_box_append(GTK_BOX(ui.hud), ui.hud_prog);
    gtk_box_append(GTK_BOX(ui.hud), ui.hud_bar);
    gtk_box_append(GTK_BOX(ui.hud), ui.hud_next);
    gtk_widget_set_visible(ui.hud, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(ui.overlay), ui.hud);
    sleep_init(ui.overlay);

    /* encart PIP */
    ui.pip_box = gtk_overlay_new();
    gtk_widget_add_css_class(ui.pip_box, "pip");
    ui.pip_frame = gtk_aspect_frame_new(0.5f, 0.5f, 16.0f / 9, FALSE);
    ui.pip_pic = gtk_picture_new();
    gtk_aspect_frame_set_child(GTK_ASPECT_FRAME(ui.pip_frame), ui.pip_pic);
    /* l'image ne compte pas dans la taille de l'encart : sinon, dans une petite fenêtre, la taille de la vidéo l'emporte */
    gtk_overlay_set_child(GTK_OVERLAY(ui.pip_box), gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0));
    gtk_overlay_add_overlay(GTK_OVERLAY(ui.pip_box), ui.pip_frame);
    ui.pip_lbl = gtk_label_new("");
    gtk_widget_add_css_class(ui.pip_lbl, "piplbl");
    gtk_widget_set_halign(ui.pip_lbl, GTK_ALIGN_START);
    gtk_widget_set_valign(ui.pip_lbl, GTK_ALIGN_START);
    gtk_widget_set_can_target(ui.pip_lbl, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(ui.pip_box), ui.pip_lbl);
    ui.pip_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(ui.pip_bar, "pipbar");
    gtk_widget_set_valign(ui.pip_bar, GTK_ALIGN_END);
    GtkWidget *pb[3] = { gtk_button_new_with_label("◀"), gtk_button_new(), gtk_button_new_with_label("▶") };
    GtkWidget *nb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    ui.pip_name = gtk_label_new("");
    gtk_label_set_ellipsize(GTK_LABEL(ui.pip_name), PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand(ui.pip_name, TRUE);
    gtk_box_append(GTK_BOX(nb), ui.pip_name);
    gtk_box_append(GTK_BOX(nb), gtk_label_new("▾"));
    gtk_button_set_child(GTK_BUTTON(pb[1]), nb);
    gtk_widget_set_hexpand(pb[1], TRUE);
    for (int i = 0; i < 3; i++) {
        gtk_widget_set_focusable(pb[i], FALSE);            /* le clavier reste au zapping */
        gtk_widget_set_focus_on_click(pb[i], FALSE);
        gtk_box_append(GTK_BOX(ui.pip_bar), pb[i]);
    }
    gtk_widget_set_tooltip_text(pb[1], T(S_pip_change));
    g_signal_connect(pb[0], "clicked", G_CALLBACK(on_pip_step), GINT_TO_POINTER(-1));
    g_signal_connect(pb[1], "clicked", G_CALLBACK(on_pip_name), NULL);
    g_signal_connect(pb[2], "clicked", G_CALLBACK(on_pip_step), GINT_TO_POINTER(1));
    gtk_widget_set_visible(ui.pip_bar, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(ui.pip_box), ui.pip_bar);
    gtk_widget_set_visible(ui.pip_box, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(ui.overlay), ui.pip_box);
    gtk_widget_insert_after(ui.pip_box, ui.overlay, ui.frame);      /* sous les messages et les informations */
    place_pip();
    GtkGesture *pg = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(pg), 0);
    g_signal_connect(pg, "pressed", G_CALLBACK(on_pip_press), NULL);
    g_signal_connect(pg, "released", G_CALLBACK(on_pip_click), NULL);
    gtk_widget_add_controller(ui.pip_box, GTK_EVENT_CONTROLLER(pg));
    GtkGesture *pd = gtk_gesture_drag_new();               /* tirer l'encart d'un coin à l'autre */
    g_signal_connect(pd, "drag-begin", G_CALLBACK(on_pip_drag_begin), NULL);
    g_signal_connect(pd, "drag-update", G_CALLBACK(on_pip_drag_update), NULL);
    g_signal_connect(pd, "drag-end", G_CALLBACK(on_pip_drag_end), NULL);
    gtk_widget_add_controller(ui.pip_box, GTK_EVENT_CONTROLLER(pd));
    GtkEventController *pm = gtk_event_controller_motion_new();
    g_signal_connect(pm, "motion", G_CALLBACK(on_pip_motion), NULL);
    gtk_widget_add_controller(ui.pip_box, pm);

    GtkWidget *vw[2] = { ui.frame, base };                 /* l'image, et le noir autour des deux images */
    for (int i = 0; i < 2; i++) {
        GtkGesture *vg = gtk_gesture_click_new();
        gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(vg), 0);
        g_signal_connect(vg, "pressed", G_CALLBACK(on_video_click), NULL);
        gtk_widget_add_controller(vw[i], GTK_EVENT_CONTROLLER(vg));
    }
    GtkEventController *sc = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
    g_signal_connect(sc, "scroll", G_CALLBACK(on_scroll), NULL);
    gtk_widget_add_controller(ui.overlay, sc);
    GtkGesture *fg = gtk_gesture_drag_new();               /* coins et bords de l'image : redimensionner la fenêtre */
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(fg), GTK_PHASE_CAPTURE);
    g_signal_connect(fg, "drag-begin", G_CALLBACK(on_fit_begin), NULL);
    g_signal_connect(fg, "drag-update", G_CALLBACK(on_fit_update), NULL);
    g_signal_connect(fg, "drag-end", G_CALLBACK(on_fit_end), NULL);
    gtk_widget_add_controller(ui.overlay, GTK_EVENT_CONTROLLER(fg));
    GtkEventController *mo = gtk_event_controller_motion_new();
    g_signal_connect(mo, "motion", G_CALLBACK(on_motion), NULL);
    gtk_widget_add_controller(ui.overlay, mo);

    /* barre de commandes */
    ui.bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_widget_add_css_class(ui.bar, "controls");
    gtk_widget_add_css_class(ui.bar, "toolbar");
    bar_button(T(S_btn_list), 1, "L");
    bar_button(T(S_btn_prev), 2, "←");
    bar_button(T(S_btn_next), 3, "→");
    ui.chan_lbl = gtk_label_new("");
    gtk_widget_add_css_class(ui.chan_lbl, "chanlbl");
    gtk_label_set_ellipsize(GTK_LABEL(ui.chan_lbl), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(ui.chan_lbl), 0);
    gtk_widget_set_hexpand(ui.chan_lbl, TRUE);
    gtk_box_append(GTK_BOX(ui.bar), ui.chan_lbl);
    bar_button(T(S_btn_guide), 4, "G");
    ui.btn_lang = bar_button(T(S_btn_lang), 5, "V, U");
    ui.btn_rec = bar_button(T(S_btn_rec), 6, "R");
    ui.btn_pip = bar_button(T(S_btn_pip), 7, "X");
    bar_button(T(S_btn_side), 13, "J");
    bar_button(T(S_btn_recs), 8, "E");
    bar_button("☾", 14, T(S_sleep_tip));
    app_sleep_button();
    ui.btn_mute = bar_button(T(S_btn_sound), 9, "M");
    ui.vol = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 150, 1);
    gtk_scale_set_draw_value(GTK_SCALE(ui.vol), FALSE);
    gtk_widget_set_size_request(ui.vol, 110, -1);
    gtk_widget_set_focusable(ui.vol, FALSE);
    gtk_range_set_value(GTK_RANGE(ui.vol), cfg.volume);
    g_signal_connect(ui.vol, "value-changed", G_CALLBACK(on_vol), NULL);
    gtk_box_append(GTK_BOX(ui.bar), ui.vol);
    bar_button(T(S_btn_full), 10, "F11");
    bar_button(T(S_btn_settings), 11, "P");
    bar_button("?", 12, T(S_keys_title));
    /* La barre est dans une zone défilante horizontale : sa largeur (une douzaine de boutons, plus de
       1 000 px) n'impose plus de largeur minimale à la fenêtre.  Fenêtre étroite : la barre se fait
       défiler à la molette ou au pavé tactile. */
    bar_sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(bar_sw), GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(bar_sw), TRUE);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(bar_sw), TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(bar_sw), ui.bar);
    ui.bar_mo = gtk_event_controller_motion_new();
    gtk_widget_add_controller(bar_sw, ui.bar_mo);
    gtk_box_append(GTK_BOX(root), bar_sw);

    GtkGesture *eg = gtk_gesture_drag_new();               /* bordure fine : bords de la fenêtre */
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(eg), GTK_PHASE_CAPTURE);
    g_signal_connect(eg, "drag-begin", G_CALLBACK(on_edge_begin), NULL);
    gtk_widget_add_controller(GTK_WIDGET(app.win), GTK_EVENT_CONTROLLER(eg));
    GtkEventController *em = gtk_event_controller_motion_new();
    gtk_event_controller_set_propagation_phase(em, GTK_PHASE_CAPTURE);
    g_signal_connect(em, "motion", G_CALLBACK(on_edge_motion), NULL);
    gtk_widget_add_controller(GTK_WIDGET(app.win), em);

    GtkEventController *k = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(k, GTK_PHASE_CAPTURE);
    g_signal_connect(k, "key-pressed", G_CALLBACK(on_key), NULL);
    gtk_widget_add_controller(GTK_WIDGET(app.win), k);
    g_signal_connect(app.win, "notify::fullscreened", G_CALLBACK(on_fullscreen_changed), NULL);

    ui.vo = video_new(GTK_PICTURE(ui.pic), GTK_ASPECT_FRAME(ui.frame), 1080);
    ui.pvo = video_new(GTK_PICTURE(ui.pip_pic), GTK_ASPECT_FRAME(ui.pip_frame), 360);
    apply_visibility();
    g_timeout_add(300, pip_size_cb, NULL);
    pad_init();
}

/* ======================================================================= */
/* Démarrage / fin                                                          */
/* ======================================================================= */
static void really_quit(gpointer p)
{
    (void)p;
    rec_stop_all();
    g_application_quit(G_APPLICATION(app.gapp));   /* ferme aussi les autres fenêtres */
}

void app_quit(void)
{
    cfg_save();
    really_quit(NULL);
}

static gboolean on_close(GtkWindow *w, gpointer ud)
{
    (void)ud;
    if (!gtk_window_is_fullscreen(w) && !gtk_window_is_maximized(w)) {
        gtk_window_get_default_size(w, &cfg.win_w, &cfg.win_h);
    }
    cfg_save();
    if (rec_active_count() > 0) {
        ui_confirm(w, T(S_quit), T(S_quit_rec), T(S_quit), really_quit, NULL, NULL);
        return TRUE;
    }
    if (sched_count() > 0) {                     /* programmations en attente : rien ne se fera appli fermée */
        char *q = TF(S_sched_quit, sched_count());
        ui_confirm(w, T(S_quit), q, T(S_quit), really_quit, NULL, NULL);
        g_free(q);
        return TRUE;
    }
    g_application_quit(G_APPLICATION(app.gapp));
    return TRUE;
}

static void create_players(void)
{
    const char *args[] = { "--no-video-title-show", cfg.ac4 ? "--stats" : "--no-stats",   /* compteurs : sons perdus, pour le journal */
                           "--http-reconnect", "--audio-time-stretch",
                           "--no-xlib", "--no-snapshot-preview", "--quiet" };
    app.vlc = libvlc_new((int)G_N_ELEMENTS(args), args);
    if (!app.vlc) {
        g_warning("libvlc_new: %s", libvlc_errmsg() ? libvlc_errmsg() : "?");
        show_status(T(S_vlc_failed));
        return;
    }
    libvlc_set_user_agent(app.vlc, APP_NAME, net_user_agent());
    libvlc_set_app_id(app.vlc, APP_ID, APP_VERSION, APP_ID);
    app.mp = libvlc_media_player_new(app.vlc);
    app.pip = libvlc_media_player_new(app.vlc);
    if (!app.mp || !app.pip) {
        show_status(T(S_vlc_failed));
        return;
    }
    video_attach(ui.vo, app.mp);
    video_attach(ui.pvo, app.pip);
    attach_events(app.mp, 0);
    attach_events(app.pip, 1);
    libvlc_video_set_key_input(app.mp, 0);
    libvlc_video_set_mouse_input(app.mp, 0);
}

static void on_activate(GtkApplication *ga, gpointer ud)
{
    (void)ud;
    if (app.win) { gtk_window_present(app.win); return; }
    /* option son AC-4 active mais ffmpeg absent ou ancien (ffmpeg-ac4-1, sans filtres de conversion) : téléchargement */
    if (cfg.ac4 && !ac4_installed() && !ac4_busy_downloading()) {
        ac4_log("option active mais ffmpeg AC-4 absent : téléchargement automatique");
        ac4_download();
    }
    app.win = GTK_WINDOW(gtk_application_window_new(ga));
    gtk_window_set_title(app.win, APP_NAME);
    gtk_window_set_icon_name(app.win, APP_ID);
    gtk_window_set_default_size(app.win, MAX(cfg.win_w, 640), MAX(cfg.win_h, 400));
    gtk_window_set_decorated(app.win, !cfg.thin);
    g_signal_connect(app.win, "close-request", G_CALLBACK(on_close), NULL);
    build_ui();
    create_players();
    apply_volume();
    g_signal_connect(app.win, "notify::default-width", G_CALLBACK(on_win_size), NULL);
    g_signal_connect(app.win, "notify::default-height", G_CALLBACK(on_win_size), NULL);
    gtk_window_present(app.win);
    g_timeout_add(800, fit_start, NULL);
    gtk_widget_grab_focus(ui.overlay);
    if (app.vlc) app_reload_playlist();
    sched_init();
    update_init(ui.banner);
    if (cfg.check_updates) update_check(NULL, NULL);
    g_timeout_add_seconds(60, minute_tick, NULL);
}

static void on_shutdown(GApplication *ga, gpointer ud)
{
    (void)ga; (void)ud;
    rec_stop_all();
    ac4_shutdown();
    if (app.mp) { libvlc_media_player_stop(app.mp); libvlc_media_player_release(app.mp); app.mp = NULL; }
    if (app.pip) { libvlc_media_player_stop(app.pip); libvlc_media_player_release(app.pip); app.pip = NULL; }
    ts_shutdown();
    sched_shutdown();
    if (app.vlc) { libvlc_release(app.vlc); app.vlc = NULL; }
    cfg_save();
    sleep_power_off();
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--version")) {
            printf("%s %s (libVLC %s)\n", APP_NAME, APP_VERSION, libvlc_get_version());
            return 0;
        }
    }
    setlocale(LC_ALL, "");
    hr_debug = g_getenv("HR_DEBUG") && *g_getenv("HR_DEBUG") && strcmp(g_getenv("HR_DEBUG"), "0");
#ifdef __GLIBC__
    /* images de 8 Mo copiées à chaque trame : éviter un mmap/munmap à chaque fois */
    mallopt(M_MMAP_THRESHOLD, 64 * 1024 * 1024);
#endif
    net_init();
    cfg_load();
    ac4_init();
    i18n_init(cfg.lang);
    g_set_application_name(APP_NAME);
    app.gapp = gtk_application_new(APP_ID, G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app.gapp, "activate", G_CALLBACK(on_activate), NULL);
    g_signal_connect(app.gapp, "shutdown", G_CALLBACK(on_shutdown), NULL);
    int r = g_application_run(G_APPLICATION(app.gapp), 1, argv);   /* options déjà traitées */
    g_object_unref(app.gapp);
    playlist_free(&app.ch);
    guide_free(&app.guide);
    return r;
}
