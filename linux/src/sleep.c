/*
 * sleep.c — arrêt auto : à l'heure choisie, éteint l'ordinateur, le met en veille ou ferme l'appli.   (↔ sleep.h, Windows)
 *
 * Réglé pour la séance (clic droit sur l'image, bouton ☾) : 15 à 90 minutes, ou la fin de l'émission.  Seule
 * l'action est mémorisée ; la minuterie est toujours désactivée au lancement.  Une minute avant, un message sur
 * l'image propose d'annuler (Échap) ou d'ajouter 15 minutes (Entrée).  Enregistrements en cours ou programmés :
 * l'image et le son s'arrêtent, et l'action attend qu'ils soient finis.
 * Extinction et veille passent par logind (systemd), qui peut les refuser : l'appli se ferme alors seulement.
 */
#include <string.h>

#include "app.h"

enum { SLA_OFF, SLA_SUSPEND, SLA_CLOSE };                  /* cfg.sleep_act */
enum { SEL_MORE = -1, SEL_PROG = 6 };                      /* rang dans le menu */
static const int MINS[5] = { 15, 30, 45, 60, 90 };
#define WARN 60                                            /* message affiché tant de secondes avant */

static gint64 sl_end, sl_last;                             /* heure de l'arrêt (0 : désactivé), dernier passage */
static int sl_sel, sl_idle;
static gboolean sl_wait, sl_power;                         /* attend les enregistrements ; extinction une fois l'appli fermée */
static guint sl_id;
static GtkWidget *sl_box, *sl_lbl;

static gboolean busy(void) { return rec_active_count() > 0 || sched_count() > 0; }

/* Méthode de logind ; renvoie NULL si elle échoue. */
static GVariant *logind(const char *method, GVariant *arg, const char *ret)
{
    GError *e = NULL;
    GDBusConnection *c = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, &e);
    GVariant *r = NULL;
    if (c) {
        r = g_dbus_connection_call_sync(c, "org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager",
                                        method, arg, ret ? G_VARIANT_TYPE(ret) : NULL, G_DBUS_CALL_FLAGS_NONE, 3000, NULL, &e);
        g_object_unref(c);
    } else if (arg) g_variant_unref(g_variant_ref_sink(arg));
    if (e) { g_message("arrêt auto : %s : %s", method, e->message); g_error_free(e); }
    return r;
}

/* L'action choisie est-elle permise sans mot de passe ? */
static gboolean allowed(void)
{
    if (cfg.sleep_act == SLA_CLOSE) return TRUE;
    GVariant *r = logind(cfg.sleep_act == SLA_OFF ? "CanPowerOff" : "CanSuspend", NULL, "(s)");
    const char *s = "";
    if (r) g_variant_get(r, "(&s)", &s);
    gboolean ok = !strcmp(s, "yes");
    if (r) g_variant_unref(r);
    return ok;
}

void sleep_off(void)
{
    if (sl_id) g_source_remove(sl_id);
    sl_id = 0;
    sl_end = 0;
    sl_sel = 0;
    sl_wait = FALSE;
    gtk_widget_set_visible(sl_box, FALSE);
    app_sleep_button();
}

static void cancel(void)
{
    if (!sl_end) return;
    sleep_off();
    g_message("arrêt auto : désactivé");
    app_flash(T(S_sleep_cancelled));
}

static gboolean tick(gpointer p);

static void set_at(gint64 t, int sel)
{
    sl_end = t;
    sl_sel = sel;
    sl_wait = FALSE;
    sl_last = now_s();
    gtk_widget_set_visible(sl_box, FALSE);
    if (!sl_id) sl_id = g_timeout_add_seconds(1, tick, NULL);
    char *h = hm(t), *s = busy() ? TF(S_sleep_at_rec, h) : TF(S_sleep_at, h);
    g_message("arrêt auto : dans %d s", (int)(t - sl_last));
    if (allowed()) app_flash(s);
    else {
        char *l = g_strdup_printf("%s\n%s", s, T(S_sleep_refused));
        app_flash_for(l, 8000);
        g_free(l);
    }
    g_free(s);
    g_free(h);
    app_sleep_button();
}

static void more(void) { set_at(MAX(sl_end, now_s()) + 15 * 60, SEL_MORE); }

/* Entrée (ok) ou Échap pendant le message ; TRUE si la touche est prise. */
gboolean sleep_key(gboolean ok)
{
    if (!sl_box || !gtk_widget_get_visible(sl_box)) return FALSE;
    if (ok) more(); else cancel();
    return TRUE;
}

/* Appelée quand l'appli a fini de se fermer. */
void sleep_power_off(void)
{
    if (!sl_power) return;
    GVariant *r = logind("PowerOff", g_variant_new("(b)", FALSE), NULL);
    g_message("arrêt auto : extinction %s", r ? "demandée" : "refusée");
    if (r) g_variant_unref(r);
}

static void act_now(void)
{
    sleep_off();
    if (cfg.sleep_act == SLA_SUSPEND) {
        GVariant *r = logind("Suspend", g_variant_new("(b)", FALSE), NULL);
        if (r) g_variant_unref(r);
        else app_flash_for(T(S_sleep_refused), 8000);
        return;
    }
    sl_power = cfg.sleep_act == SLA_OFF;
    g_message("arrêt auto : fermeture");
    app_quit();
}

static void warn_text(void)
{
    static const int msg[3] = { S_sleep_warn_off, S_sleep_warn_suspend, S_sleep_warn_close };
    char *t = TF(msg[cfg.sleep_act], (int)MAX(0, sl_end - now_s()));
    gtk_label_set_text(GTK_LABEL(sl_lbl), t);
    g_free(t);
}

static gboolean tick(gpointer p)
{
    (void)p;
    gint64 now = now_s(), gap = now - sl_last;
    sl_last = now;
    if (sl_wait) {
        if (app_is_playing()) { sl_id = 0; cancel(); return G_SOURCE_REMOVE; }     /* lecture relancée : quelqu'un est là */
        if (busy()) sl_idle = 0;
        else if (++sl_idle >= 3) { sl_id = 0; act_now(); return G_SOURCE_REMOVE; }
        return G_SOURCE_CONTINUE;
    }
    if (now >= sl_end && gap > 90) { sl_id = 0; cancel(); return G_SOURCE_REMOVE; }  /* l'ordinateur dormait à l'heure dite */
    app_sleep_button();
    if (now >= sl_end) {
        gtk_widget_set_visible(sl_box, FALSE);
        app_stop_all();
        if (busy()) { g_message("arrêt auto : attend les enregistrements"); app_flash_for(T(S_sleep_wait), 8000); }
        sl_wait = TRUE;
        sl_idle = 0;
        app_sleep_button();
    } else if (sl_end - now <= WARN) {
        warn_text();
        if (!gtk_widget_get_visible(sl_box)) { g_message("arrêt auto : message affiché"); gtk_widget_set_visible(sl_box, TRUE); }
    }
    return G_SOURCE_CONTINUE;
}

/* ---- menu ---- */
static const Prog *prog(void) { return app.cur >= 0 ? app_prog_at(app.cur, now_s()) : NULL; }

static void on_sel(gpointer d)
{
    int i = GPOINTER_TO_INT(d);
    const Prog *p = prog();
    if (!i) cancel();
    else if (i < SEL_PROG) set_at(now_s() + MINS[i - 1] * 60, i);
    else if (p) set_at(p->end, i);
}

static void on_act(gpointer d)
{
    cfg.sleep_act = GPOINTER_TO_INT(d);
    cfg_save();
    if (sl_end && !sl_wait && !allowed()) app_flash_for(T(S_sleep_refused), 8000);
}

static void item(GtkWidget *m, gboolean on, const char *t, const char *right, MenuFn fn, int v)
{
    char *l = g_strdup_printf("%s%s%s%s", on ? "✓ " : "", t, right ? "  " : "", right ? right : "");
    menu_add(m, l, fn, GINT_TO_POINTER(v), NULL);
    g_free(l);
}

void sleep_menu_fill(GtkWidget *m)
{
    static const int act[3] = { S_sleep_act_off, S_sleep_act_suspend, S_sleep_act_close };
    item(m, !sl_end, T(S_sleep_none), NULL, on_sel, 0);
    for (int i = 0; i < 5; i++) {
        char *t = TF(S_sleep_in, MINS[i]);
        item(m, sl_end && sl_sel == i + 1, t, NULL, on_sel, i + 1);
        g_free(t);
    }
    const Prog *p = prog();
    char *h = p ? hm(p->end) : NULL;
    item(m, sl_end && sl_sel == SEL_PROG, T(S_sleep_prog), h, p ? on_sel : NULL, SEL_PROG);
    g_free(h);
    menu_add_separator(m);
    for (int i = 0; i < 3; i++) item(m, cfg.sleep_act == i, T(act[i]), NULL, on_act, i);
}

/* Libellé du clic droit : « ✓ Arrêt auto  22:45… » (g_free) */
char *sleep_menu_label(void)
{
    char *h = sl_end ? hm(sl_end) : NULL;
    char *l = g_strdup_printf("%s%s%s%s…", h ? "✓ " : "", T(S_sleep_title), h ? "  " : "", h ? h : "");
    g_free(h);
    return l;
}

/* Bouton de la barre : ☾, et les minutes restantes (g_free) */
char *sleep_button_label(gboolean compact)
{
    if (sl_wait) return g_strdup("☾ ●");
    if (sl_end) return g_strdup_printf(compact ? "☾ %d" : "☾ %d min", (int)((MAX(0, sl_end - now_s()) + 59) / 60));
    return compact ? g_strdup("☾") : g_strdup_printf("☾ %s", T(S_sleep_title));
}

static void on_more(GtkButton *b, gpointer ud) { (void)b; (void)ud; more(); }
static void on_cancel(GtkButton *b, gpointer ud) { (void)b; (void)ud; cancel(); }

/* Message « arrêt dans 42 s », en bas de l'image. */
void sleep_init(GtkWidget *overlay)
{
    sl_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(sl_box, "hud");
    gtk_widget_set_halign(sl_box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(sl_box, GTK_ALIGN_END);
    gtk_widget_set_margin_bottom(sl_box, 150);
    sl_lbl = gtk_label_new("");
    gtk_widget_add_css_class(sl_lbl, "prog");
    gtk_box_append(GTK_BOX(sl_box), sl_lbl);
    GtkWidget *h = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_set_homogeneous(GTK_BOX(h), TRUE);
    for (int i = 0; i < 2; i++) {
        GtkWidget *b = gtk_button_new_with_label(T(i ? S_sleep_btn_cancel : S_sleep_btn_more));
        gtk_widget_set_focusable(b, FALSE);
        g_signal_connect(b, "clicked", i ? G_CALLBACK(on_cancel) : G_CALLBACK(on_more), NULL);
        gtk_box_append(GTK_BOX(h), b);
    }
    gtk_box_append(GTK_BOX(sl_box), h);
    gtk_widget_set_visible(sl_box, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), sl_box);
}
