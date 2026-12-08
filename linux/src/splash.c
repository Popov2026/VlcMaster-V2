/*
 * splash.c — animation de lancement (2 s) au-dessus de toute la fenêtre, puis fondu.
 *
 * Même déroulé que sous Windows, macOS et Android (temps en secondes) :
 *   0    – 0,45 : le téléviseur apparaît en rebondissant (échelle 0,7 → 1) ;
 *   0,15 – 0,65 : les antennes oscillent (−12° → +6° → 0°) ;
 *   0,3  – 0,65 : l'écran s'allume comme un vieux téléviseur (point blanc → ligne → écran bleu) ;
 *   0,6  – 0,9  : le triangle « lecture » glisse en place ;
 *   0,8  – 1,05 : le point rouge d'enregistrement apparaît ;
 *   0,85 / 1,0  : le nom puis la version montent en fondu ;
 *   1,5  – 2    : tout disparaît en fondu et laisse voir l'appli.
 * Une GtkDrawingArea dans un GtkOverlay qui couvre la fenêtre ; ne prend pas le focus, un clic la ferme.
 * Coordonnées de l'icône : 0..108, comme ic_launcher.
 */
#include "app.h"

typedef struct { GtkOverlay *ov; GtkWidget *da; gint64 t0; guint tick; } Splash;

static double clamp01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static double seg(double t, double a, double d) { return clamp01((t - a) / d); }
static double ease_out(double x) { x = 1 - x; return 1 - x * x * x; }
static double ease_back(double x) { const double c1 = 1.70158 * 1.3, c3 = c1 + 1; x -= 1; return 1 + c3 * x * x * x + c1 * x * x; }

static void rgba(cairo_t *cr, unsigned c, double a)
{
    cairo_set_source_rgba(cr, ((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0, a);
}

static void rrect(cairo_t *cr, double x, double y, double w, double h, double r)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

static double splash_time(Splash *s)
{
    GdkFrameClock *fc = gtk_widget_get_frame_clock(s->da);
    gint64 now = fc ? gdk_frame_clock_get_frame_time(fc) : g_get_monotonic_time();
    if (!s->t0) s->t0 = now;
    return (now - s->t0) / 1e6;
}

static void draw_icon(cairo_t *cr, double t)
{
    double p = seg(t, 0, .45), k = .7 + .3 * ease_back(p), op = ease_out(p);
    cairo_translate(cr, 54, 54);
    cairo_scale(cr, k, k);
    cairo_translate(cr, -54, -54);
    cairo_push_group(cr);

    rgba(cr, 0x1E88E5, 1);
    rrect(cr, 14, 14, 80, 80, 18);
    cairo_fill(cr);

    /* antennes */
    double e = ease_out(seg(t, .15, .5)), rot, ao;
    if (e < .6) { rot = -12 + 18 * e / .6; ao = e / .6; } else { rot = 6 - 6 * (e - .6) / .4; ao = 1; }
    if (ao > 0) {
        cairo_save(cr);
        cairo_translate(cr, 54, 38);
        cairo_rotate(cr, rot * G_PI / 180);
        cairo_translate(cr, -54, -38);
        rgba(cr, 0xFFFFFF, ao);
        cairo_set_line_width(cr, 3);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(cr, 46, 36); cairo_line_to(cr, 38, 26);
        cairo_move_to(cr, 62, 36); cairo_line_to(cr, 70, 26);
        cairo_stroke(cr);
        cairo_arc(cr, 38, 26, 3, 0, 2 * G_PI); cairo_fill(cr);
        cairo_arc(cr, 70, 26, 3, 0, 2 * G_PI); cairo_fill(cr);
        cairo_restore(cr);
    }

    /* cadre blanc */
    rgba(cr, 0xFFFFFF, 1);
    rrect(cr, 26, 38, 56, 36, 4);
    cairo_fill(cr);

    /* écran qui s'allume : point blanc → ligne → écran bleu */
    e = ease_out(seg(t, .3, .35));
    double sx, sy, mix;
    if (e < .5) { sx = .05 + .95 * e / .5; sy = .02 + .02 * e / .5; mix = 0; }
    else { sx = 1; sy = .04 + .96 * (e - .5) / .5; mix = (e - .5) / .5; }
    cairo_save(cr);
    cairo_translate(cr, 54, 55);
    cairo_scale(cr, sx, sy);
    cairo_translate(cr, -54, -55);
    cairo_set_source_rgb(cr, 1 + (0x1E / 255.0 - 1) * mix, 1 + (0x88 / 255.0 - 1) * mix, 1 + (0xE5 / 255.0 - 1) * mix);
    cairo_rectangle(cr, 33, 42, 42, 26);
    cairo_fill(cr);
    cairo_restore(cr);

    /* triangle « lecture » */
    e = ease_out(seg(t, .6, .3));
    if (e > 0) {
        rgba(cr, 0x64B5F6, e);
        cairo_move_to(cr, 48 - 8 * (1 - e), 47);
        cairo_line_to(cr, 62 - 8 * (1 - e), 55);
        cairo_line_to(cr, 48 - 8 * (1 - e), 63);
        cairo_close_path(cr);
        cairo_fill(cr);
    }

    /* point rouge */
    e = ease_out(seg(t, .8, .25));
    if (e > 0) {
        double sc = e < .7 ? 1.5 * e / .7 : 1.5 - .5 * (e - .7) / .3, o = e < .7 ? e / .7 : 1;
        rgba(cr, 0xE53935, o);
        cairo_arc(cr, 72, 46, 2.6 * sc, 0, 2 * G_PI);
        cairo_fill(cr);
    }

    cairo_pop_group_to_source(cr);
    cairo_paint_with_alpha(cr, op);
}

static void draw_text(cairo_t *cr, const char *s, double size, gboolean bold, unsigned color, double p, double cx, double y)
{
    double e = ease_out(p);
    if (e <= 0) return;
    PangoLayout *l = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_new();
    pango_font_description_set_family(fd, "sans-serif");
    pango_font_description_set_absolute_size(fd, size * PANGO_SCALE);
    if (bold) pango_font_description_set_weight(fd, PANGO_WEIGHT_SEMIBOLD);
    pango_layout_set_font_description(l, fd);
    pango_layout_set_text(l, s, -1);
    int w, h;
    pango_layout_get_pixel_size(l, &w, &h);
    rgba(cr, color, e);
    cairo_move_to(cr, cx - w / 2.0, y + 8 * (1 - e));
    pango_cairo_show_layout(cr, l);
    pango_font_description_free(fd);
    g_object_unref(l);
}

static void on_draw(GtkDrawingArea *da, cairo_t *cr, int W, int H, gpointer ud)
{
    (void)da;
    Splash *s = ud;
    double t = splash_time(s);
    rgba(cr, 0x14181C, 1);
    cairo_paint(cr);
    double B = 150, th = 24, vh = 13;
    double total = B + 10 + th * 4 / 3 + 2 + vh * 4 / 3;
    double ix = (W - B) / 2, iy = (H - total) / 2;
    cairo_save(cr);
    cairo_translate(cr, ix, iy);
    cairo_scale(cr, B / 108, B / 108);
    draw_icon(cr, t);
    cairo_restore(cr);
    double y = iy + B + 10;
    draw_text(cr, APP_NAME, th, TRUE, 0xFFFFFF, seg(t, .85, .35), W / 2.0, y);
    draw_text(cr, "v" APP_VERSION, vh, FALSE, 0x8A96A3, seg(t, 1.0, .35), W / 2.0, y + th * 4 / 3 + 2);
}

static void splash_end(Splash *s)
{
    if (!s->da) return;
    if (s->tick) gtk_widget_remove_tick_callback(s->da, s->tick);
    s->tick = 0;
    gtk_overlay_remove_overlay(s->ov, s->da);
    s->da = NULL;
    g_free(s);
}

static gboolean on_tick(GtkWidget *w, GdkFrameClock *fc, gpointer ud)
{
    (void)fc;
    Splash *s = ud;
    double t = splash_time(s);
    if (t >= 2.0) { s->tick = 0; g_idle_add_once((GSourceOnceFunc)splash_end, s); return G_SOURCE_REMOVE; }
    gtk_widget_set_opacity(w, t < 1.5 ? 1 : 1 - (t - 1.5) / .5);
    gtk_widget_queue_draw(w);
    return G_SOURCE_CONTINUE;
}

static void on_click(GtkGestureClick *g, int n, double x, double y, gpointer ud)
{
    (void)g; (void)n; (void)x; (void)y;
    Splash *s = ud;
    if (s->tick) splash_end(s);          /* sinon : fin déjà programmée */
}

void splash_attach(GtkOverlay *ov)
{
    if (g_getenv("HR_NO_SPLASH")) return;
    Splash *s = g_new0(Splash, 1);
    s->ov = ov;
    s->da = gtk_drawing_area_new();
    gtk_widget_set_hexpand(s->da, TRUE);
    gtk_widget_set_vexpand(s->da, TRUE);
    gtk_widget_set_focusable(s->da, FALSE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(s->da), on_draw, s, NULL);
    GtkGesture *g = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(g), 0);
    g_signal_connect(g, "pressed", G_CALLBACK(on_click), s);
    gtk_widget_add_controller(s->da, GTK_EVENT_CONTROLLER(g));
    gtk_overlay_add_overlay(ov, s->da);
    s->tick = gtk_widget_add_tick_callback(s->da, on_tick, s, NULL);
}
