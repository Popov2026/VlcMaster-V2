/*
 * logos.c — logos des chaînes du guide TV                                (↔ src/logos.h, Logos.kt)
 *
 * Adresse donnée par le guide (ImageURL de SiliconDust, <icon> d'un guide XMLTV).  Un logo n'est demandé que
 * lorsque sa ligne est affichée (4 à la fois ; la grille se redessine à chaque arrivée et demande les suivants),
 * débarrassé de ses marges transparentes, réduit, et gardé 30 jours dans ~/.cache/homerun-player/logos/.
 */
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <glib/gstdio.h>
#include <string.h>

#include "app.h"

#define LOGO_BYTES (1024 * 1024)
#define LOGO_KEEP  (30 * 86400)
#define MINI_KEEP  (3 * 86400)            /* miniatures des émissions, dans ~/.cache/homerun-player/miniatures/ */

typedef struct { char *url, *key; gboolean mini; cairo_surface_t *img; void (*ready)(void); } Load;
static GHashTable *imgs;                  /* clé (« m: » ou « l: » + adresse : tailles différentes) → image (NULL : illisible, plus redemandée) */
static GHashTable *busy;                  /* clés en cours */

/* Image réduite (box au plus, deux fois la taille affichée pour les écrans denses), en surface cairo. */
static cairo_surface_t *decode(const char *d, gsize n, gboolean mini)
{
    GdkPixbufLoader *l = gdk_pixbuf_loader_new();
    gboolean ok = gdk_pixbuf_loader_write(l, (const guchar *)d, n, NULL);
    ok = gdk_pixbuf_loader_close(l, NULL) && ok;
    GdkPixbuf *p = ok ? gdk_pixbuf_loader_get_pixbuf(l) : NULL;
    cairo_surface_t *s = NULL;
    if (p) {
        int w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p), st = gdk_pixbuf_get_rowstride(p);
        int x0 = 0, y0 = 0, x1 = w - 1, y1 = h - 1;
        if (gdk_pixbuf_get_has_alpha(p)) {
            const guchar *px = gdk_pixbuf_read_pixels(p);
            x0 = w; y0 = h; x1 = y1 = -1;
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (px[(gsize)y * (gsize)st + (gsize)x * 4 + 3] > 16) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
        }
        if (x1 >= x0 && y1 >= y0) {
            int cw = x1 - x0 + 1, ch = y1 - y0 + 1;
            double k = MIN(1.0, MIN(2.0 * (mini ? MINI_W : LOGO_W) / cw, 2.0 * (mini ? MINI_H : LOGO_H) / ch));
            int tw = MAX(1, (int)(cw * k + .5)), th = MAX(1, (int)(ch * k + .5));
            GdkPixbuf *c = gdk_pixbuf_new_subpixbuf(p, x0, y0, cw, ch);
            GdkPixbuf *t = gdk_pixbuf_scale_simple(c, tw, th, GDK_INTERP_BILINEAR);
            if (t) {
                int nc = gdk_pixbuf_get_n_channels(t), ts = gdk_pixbuf_get_rowstride(t);
                const guchar *q = gdk_pixbuf_read_pixels(t);
                s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, tw, th);
                guchar *o = cairo_image_surface_get_data(s);
                int os = cairo_image_surface_get_stride(s);
                for (int y = 0; o && y < th; y++) {
                    guint32 *line = (guint32 *)(void *)(o + (gsize)y * (gsize)os);
                    for (int x = 0; x < tw; x++) {             /* cairo : alpha prémultiplié */
                        const guchar *v = q + (gsize)y * (gsize)ts + (gsize)x * (gsize)nc;
                        guint32 a = nc == 4 ? v[3] : 255;
                        line[x] = a << 24 | (v[0] * a / 255) << 16 | (v[1] * a / 255) << 8 | (v[2] * a / 255);
                    }
                }
                cairo_surface_mark_dirty(s);
                g_object_unref(t);
            }
            g_object_unref(c);
        }
    }
    g_object_unref(l);
    return s;
}

static cairo_surface_t *from_file(const char *f, gboolean mini)
{
    char *d = NULL;
    gsize n = 0;
    cairo_surface_t *s = g_file_get_contents(f, &d, &n, NULL) ? decode(d, n, mini) : NULL;
    g_free(d);
    return s;
}

/* Miniatures périmées : effacées, une fois par lancement (il en passe des centaines par jour). */
static void mini_purge(const char *dir)
{
    static int done;
    if (!g_atomic_int_compare_and_exchange(&done, 0, 1)) return;
    GDir *d = g_dir_open(dir, 0, NULL);
    for (const char *n; d && (n = g_dir_read_name(d));) {
        char *f = g_build_filename(dir, n, NULL);
        GStatBuf st;
        if (!g_stat(f, &st) && now_s() - (gint64)st.st_mtime >= MINI_KEEP) g_unlink(f);
        g_free(f);
    }
    if (d) g_dir_close(d);
}

static void load_work(gpointer ud)
{
    Load *j = ud;
    char *h = g_compute_checksum_for_string(G_CHECKSUM_SHA1, j->url, -1);
    char *dir = g_build_filename(g_get_user_cache_dir(), "homerun-player", j->mini ? "miniatures" : "logos", NULL), *f = g_build_filename(dir, h, NULL);
    if (j->mini) mini_purge(dir);
    GStatBuf st;
    gboolean have = !g_stat(f, &st), fresh = have && now_s() - (gint64)st.st_mtime < (j->mini ? MINI_KEEP : LOGO_KEEP);
    if (fresh) j->img = from_file(f, j->mini);
    if (!j->img) {
        gsize n = 0;
        char *d = net_get_bin(j->url, 8000, &n, NULL);
        if (d && n <= LOGO_BYTES && (j->img = decode(d, n, j->mini))) {
            g_mkdir_with_parents(dir, 0700);
            g_file_set_contents(f, d, (gssize)n, NULL);
        }
        g_free(d);
    }
    if (!j->img && have && !fresh) j->img = from_file(f, j->mini);          /* hors ligne : l'ancien */
    g_free(f);
    g_free(dir);
    g_free(h);
}

static void load_done(gpointer ud)
{
    Load *j = ud;
    g_hash_table_remove(busy, j->key);
    g_hash_table_insert(imgs, j->key, j->img);
    g_free(j->url);
    if (hr_debug)
        g_message("%s : %dx%d", j->mini ? "miniature" : "logo", j->img ? cairo_image_surface_get_width(j->img) : 0, j->img ? cairo_image_surface_get_height(j->img) : 0);
    j->ready();
    g_free(j);
}

static cairo_surface_t *img_get(const char *url, gboolean mini, void (*ready)(void))
{
    if (!url || (!g_str_has_prefix(url, "http://") && !g_str_has_prefix(url, "https://"))) return NULL;
    if (!imgs) {
        imgs = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
        busy = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    }
    gpointer v = NULL;
    char *key = g_strconcat(mini ? "m:" : "l:", url, NULL);
    gboolean have = g_hash_table_lookup_extended(imgs, key, NULL, &v);
    if (have || g_hash_table_size(busy) >= 4 || g_hash_table_contains(busy, key)) { g_free(key); return v; }
    g_hash_table_add(busy, g_strdup(key));
    Load *j = g_new0(Load, 1);
    j->key = key;
    j->url = g_strdup(url);
    j->ready = ready;
    j->mini = mini;
    bg_run(load_work, load_done, j);
    return NULL;
}

/* Image prête, sinon NULL : elle est demandée, et ready est appelée (thread GTK) quand elle arrive. */
cairo_surface_t *logo_get(const char *url, void (*ready)(void)) { return img_get(url, FALSE, ready); }
cairo_surface_t *mini_get(const char *url, void (*ready)(void)) { return img_get(url, TRUE, ready); }
