/* Manette de jeu (Xbox, PlayStation, Nintendo et autres) comme télécommande.
   Lecture directe de /dev/input/event* (evdev) : aucune bibliothèque à installer, et le système donne l'accès
   aux manettes à l'utilisateur de la session.  Les claviers et les souris ne sont jamais lus ici. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glib-unix.h>
#include <linux/input.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "app.h"

#define BITS(n) (((n) + 8 * sizeof(long)) / (8 * sizeof(long)))
#define HAS(a, n) (((a)[(n) / (8 * sizeof(long))] >> ((n) % (8 * sizeof(long)))) & 1)

typedef struct {
    int fd;
    guint src;
    char *node, name[80];
    gboolean swap_xy;                 /* PlayStation, Nintendo : BTN_NORTH / BTN_WEST selon la position */
    int trig[2];                      /* axes des gâchettes, -1 si elles sont des boutons */
    struct input_absinfo ax[ABS_CNT];
    int btn, dir, stick, trg;         /* état : boutons, croix, manche, gâchettes */
} Pad;

static GPtrArray *pads;
static GHashTable *seen;              /* périphériques déjà examinés (nom → 1) */
static int held;                      /* bouton maintenu qui se répète */
static guint held_id;

static const struct { int code, b; } BTN[] = {
    { BTN_SOUTH, PAD_A }, { BTN_EAST, PAD_B }, { BTN_NORTH, PAD_X }, { BTN_WEST, PAD_Y },
    { BTN_TL, PAD_LB }, { BTN_TR, PAD_RB }, { BTN_TL2, PAD_LT }, { BTN_TR2, PAD_RT },
    { BTN_SELECT, PAD_BACK }, { BTN_START, PAD_START }, { BTN_THUMBL, PAD_L3 }, { BTN_THUMBR, PAD_R3 },
    { BTN_DPAD_UP, PAD_UP }, { BTN_DPAD_DOWN, PAD_DOWN }, { BTN_DPAD_LEFT, PAD_LEFT }, { BTN_DPAD_RIGHT, PAD_RIGHT },
    /* manettes sans pilote dédié (boutons numérotés), dans l'ordre de celles de PlayStation */
    { BTN_TRIGGER, PAD_X }, { BTN_THUMB, PAD_A }, { BTN_THUMB2, PAD_B }, { BTN_TOP, PAD_Y },
    { BTN_TOP2, PAD_LB }, { BTN_PINKIE, PAD_RB }, { BTN_BASE, PAD_LT }, { BTN_BASE2, PAD_RT },
    { BTN_BASE3, PAD_BACK }, { BTN_BASE4, PAD_START },
};

static int pad_state(const Pad *p) { return p->btn | p->dir | p->stick | p->trg; }

static gboolean repeat_cb(gpointer d)
{
    (void)d;
    int b = held;
    held_id = g_timeout_add(110, repeat_cb, NULL);
    app_pad(b, TRUE);
    return G_SOURCE_REMOVE;
}

static void repeat_stop(void)
{
    held = 0;
    if (held_id) { g_source_remove(held_id); held_id = 0; }
}

static void pad_emit(int before, int after)
{
    int down = after & ~before;
    if (held && !(after & held)) repeat_stop();
    for (int n = 0; n < 31; n++) if (down >> n & 1) {
        int b = 1 << n;
        if ((b & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_LB | PAD_RB)) || km_repeats(km_act(KM_PAD | (guint)n))) {
            repeat_stop();
            held = b;
            held_id = g_timeout_add(450, repeat_cb, NULL);
        }
        app_pad(b, FALSE);
    }
}

static double axis(const Pad *p, int code, int v)         /* -1…1 */
{
    const struct input_absinfo *a = &p->ax[code];
    double half = (a->maximum - a->minimum) / 2.0;
    return half > 0 ? (v - a->minimum - half) / half : 0;
}

static void pad_abs(Pad *p, int code, int v)
{
    if (code == ABS_HAT0X) p->dir = (p->dir & ~(PAD_LEFT | PAD_RIGHT)) | (v < 0 ? PAD_LEFT : v > 0 ? PAD_RIGHT : 0);
    else if (code == ABS_HAT0Y) p->dir = (p->dir & ~(PAD_UP | PAD_DOWN)) | (v < 0 ? PAD_UP : v > 0 ? PAD_DOWN : 0);
    else if (code == ABS_X || code == ABS_Y) {
        p->ax[code].value = v;
        double x = axis(p, ABS_X, p->ax[ABS_X].value), y = axis(p, ABS_Y, p->ax[ABS_Y].value);
        p->stick = ABS(x) > ABS(y) ? (x < -0.6 ? PAD_LEFT : x > 0.6 ? PAD_RIGHT : 0) : (y < -0.6 ? PAD_UP : y > 0.6 ? PAD_DOWN : 0);
    } else for (int i = 0; i < 2; i++) if (code == p->trig[i]) {
        int b = i ? PAD_RT : PAD_LT;
        if (axis(p, code, v) > -0.2) p->trg |= b; else p->trg &= ~b;
    }
}

static void pad_free(gpointer d)
{
    Pad *p = d;
    if (p->src) g_source_remove(p->src);
    close(p->fd);
    g_free(p->node);
    g_free(p);
}

static gboolean pad_io(gint fd, GIOCondition cond, gpointer d)
{
    Pad *p = d;
    struct input_event ev[32];
    ssize_t n = -1;
    if (cond & G_IO_IN) n = read(fd, ev, sizeof ev);
    if (n < 0 && (cond & G_IO_IN) && (errno == EAGAIN || errno == EINTR)) return G_SOURCE_CONTINUE;
    if (n <= 0) {                                         /* manette débranchée */
        if (hr_debug) g_message("manette retirée : %s", p->node);
        g_hash_table_remove(seen, p->node);
        p->src = 0;
        repeat_stop();
        g_ptr_array_remove(pads, p);
        settings_km_refresh();
        return G_SOURCE_REMOVE;
    }
    for (size_t i = 0; i < (size_t)n / sizeof *ev; i++) {
        int before = pad_state(p);
        if (ev[i].type == EV_ABS && ev[i].code < ABS_CNT) pad_abs(p, ev[i].code, ev[i].value);
        else if (ev[i].type == EV_KEY && ev[i].value != 2) {
            int b = 0;
            for (guint k = 0; k < G_N_ELEMENTS(BTN); k++) if (BTN[k].code == ev[i].code) b = BTN[k].b;
            if (ev[i].code == BTN_MODE) b = 1 << 16;      /* boutons en plus : sans rôle, à affecter */
            else if (ev[i].code >= BTN_TRIGGER_HAPPY1 && ev[i].code < BTN_TRIGGER_HAPPY1 + 12) b = 1 << (17 + ev[i].code - BTN_TRIGGER_HAPPY1);
            else if (ev[i].code == BTN_C) b = 1 << 29;
            else if (ev[i].code == BTN_Z) b = 1 << 30;
            if (p->swap_xy && (ev[i].code == BTN_NORTH || ev[i].code == BTN_WEST)) b = b == PAD_X ? PAD_Y : PAD_X;
            if (ev[i].value) p->btn |= b; else p->btn &= ~b;
        } else continue;
        pad_emit(before, pad_state(p));
    }
    return G_SOURCE_CONTINUE;
}

static void pad_try(const char *name)
{
    char *node = g_strdup_printf("/dev/input/%s", name);
    if (g_hash_table_contains(seen, node)) { g_free(node); return; }
    int fd = open(node, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) { g_free(node); return; }                 /* pas de droits (clavier, souris) ou pas encore : on réessaiera */
    g_hash_table_add(seen, g_strdup(node));
    unsigned long key[BITS(KEY_MAX)] = { 0 }, abs_[BITS(ABS_MAX)] = { 0 };
    struct input_id id = { 0 };
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof key), key) < 0 || (!HAS(key, BTN_SOUTH) && !HAS(key, BTN_TRIGGER))) {
        close(fd);
        g_free(node);
        return;
    }
    ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs_), abs_);
    ioctl(fd, EVIOCGID, &id);
    Pad *p = g_new0(Pad, 1);
    p->fd = fd;
    p->node = node;
    if (ioctl(fd, EVIOCGNAME(sizeof p->name - 1), p->name) < 0) g_strlcpy(p->name, "?", sizeof p->name);
    p->swap_xy = id.vendor == 0x054c || id.vendor == 0x057e;
    for (int i = 0; i < ABS_CNT; i++) if (HAS(abs_, i)) ioctl(fd, EVIOCGABS(i), &p->ax[i]);
    p->trig[0] = p->trig[1] = -1;
    if (!HAS(key, BTN_TL2)) {
        if (HAS(abs_, ABS_GAS) && HAS(abs_, ABS_BRAKE)) { p->trig[0] = ABS_BRAKE; p->trig[1] = ABS_GAS; }
        else if (HAS(abs_, ABS_RX)) { p->trig[0] = ABS_Z; p->trig[1] = ABS_RZ; }
    }
    p->src = g_unix_fd_add(fd, G_IO_IN | G_IO_HUP | G_IO_ERR, pad_io, p);
    g_ptr_array_add(pads, p);
    if (hr_debug) g_message("manette : %s (%04x:%04x)", node, id.vendor, id.product);
    settings_km_refresh();
}

const char *pad_name(void)
{
    return pads && pads->len ? ((Pad *)g_ptr_array_index(pads, pads->len - 1))->name : NULL;
}

/* Cherche les manettes branchées (au démarrage puis toutes les 3 s). */
static gboolean pad_scan(gpointer d)
{
    (void)d;
    DIR *dir = opendir("/dev/input");
    if (!dir) return G_SOURCE_CONTINUE;
    GHashTable *now = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (struct dirent *e; (e = readdir(dir)); )
        if (g_str_has_prefix(e->d_name, "event")) {
            g_hash_table_add(now, g_strdup_printf("/dev/input/%s", e->d_name));
            pad_try(e->d_name);
        }
    closedir(dir);
    GHashTableIter it;
    gpointer k;
    g_hash_table_iter_init(&it, seen);                    /* débranchés : à réexaminer s'ils reviennent */
    while (g_hash_table_iter_next(&it, &k, NULL)) if (!g_hash_table_contains(now, k)) g_hash_table_iter_remove(&it);
    g_hash_table_destroy(now);
    return G_SOURCE_CONTINUE;
}

void pad_init(void)
{
    if (pads) return;
    pads = g_ptr_array_new_with_free_func(pad_free);
    seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    pad_scan(NULL);
    g_timeout_add_seconds(3, pad_scan, NULL);
}
