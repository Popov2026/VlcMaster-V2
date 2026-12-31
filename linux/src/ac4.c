/*
 * ac4.c — son des chaînes ATSC 3.0 (Dolby AC-4)                         (↔ ac4.h de la version Windows)
 *
 * VLC 3 ne décode pas l'AC-4 : l'image passe, le son reste muet.  Option « Son ATSC 3.0 »
 * (⚙ Paramètres › Lecture) :
 *  - le bouton télécharge ffmpeg-ac4-linux-x86_64.tar.gz (ffmpeg statique compilé depuis librempeg, qui contient
 *    un décodeur AC-4 ; workflow .github/workflows/ffmpeg-ac4-linux.yml), vérifie son SHA-256 et installe ffmpeg
 *    dans ~/.local/share/homerun-player/ffmpeg-ac4-3/ ;
 *  - une chaîne dont VLC ne trouve aucune piste son lisible (image présente) est notée dans
 *    ~/.config/homerun-player/ac4.ini puis relue par un relais : ffmpeg lit le flux du tuner, garde l'image telle
 *    quelle et convertit le son en AC-3 ; un petit serveur HTTP local (127.0.0.1) passe le résultat à libVLC ;
 *  - option désactivée ou ffmpeg absent : message expliquant comment avoir le son.
 * Un relais par image (rl) ; celui de l'encart ne démarre que si on lui donne le son.  ffmpeg reçoit SIGKILL si l'appli meurt (PR_SET_PDEATHSIG).
 * Journaux (⚙ Paramètres › Lecture › Journaux AC-4…), dans $XDG_RUNTIME_DIR (sinon le dossier temporaire),
 * bornés à 4 Mo (l'ancien gardé en .old) — comme ac4.h de Windows :
 *  - HomeRunPlayer-ac4.log : ce que fait l'appli, horodaté à la milliseconde (détection et pistes vues, adresse du
 *    relais, connexions de libVLC, ligne de commande et pid de ffmpeg, octets relayés, fin et code de sortie,
 *    événements de libVLC pendant le relais, téléchargement) ;
 *  - HomeRunPlayer-ffmpeg.log : la sortie de ffmpeg (-loglevel level+verbose, statistiques toutes les 10 s), en
 *    ajout, chaque lancement précédé d'un en-tête « === ».
 * Si la lecture par le relais échoue, l'image affiche la première erreur de ffmpeg (ac4_fail_text).
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

#include <glib/gstdio.h>

#include "app.h"
#include "json.h"
#include "tswatch.h"
#include "aclang.h"

#define AC4_PKG_URL "https://github.com/" UPD_REPO "/releases/download/ffmpeg-ac4-3/ffmpeg-ac4-linux-x86_64.tar.gz"
/* archive du workflow ffmpeg-ac4-linux.yml (empreinte du run indiqué dans le README) */
#define AC4_PKG_SHA "1f1286f0cc15901ab17b4928f95d265164b861224ad70f16668c40dec0292517"   /* run 53020420570 (fréquence du son par aasrc) */

static char *ac4_dir;                     /* dossier de ffmpeg */
static gboolean ac4_busy;                 /* téléchargement en cours */
static int lsn = -1, lsn_port;
static GMutex mu;                         /* src, proc, err */
typedef struct {                          /* relais d'une image */
    const char *path, *label;             /* « GET /<path>/<gen> » ; précision pour le journal */
    gboolean on;                          /* image lue par le relais */
    gint gen;                             /* génération : les vieilles connexions sont refusées */
    char *src;
    GSubprocess *proc;
    char *err;                            /* cause du dernier échec, pour l'écran */
    guint check_id;                       /* détection en attente */
    long ff_pos;                          /* journal de ffmpeg déjà examiné */
    gint64 why_at;                        /* dernière recherche de cause */
    guint lost_id; int lost;              /* sons jetés par libVLC */
    int track;                            /* piste son convertie, -1 = toutes */
} Relay;
static Relay rl[2] = { { .path = "ac4", .label = "" }, { .path = "ac4pip", .label = " de l'encart" } };

/* ---- état ---------------------------------------------------------------- */
static char *ffmpeg_path(void) { return g_build_filename(ac4_dir, "ffmpeg", NULL); }

gboolean ac4_installed(void)
{
    char *p = ffmpeg_path();
    gboolean ok = g_file_test(p, G_FILE_TEST_IS_EXECUTABLE) && !g_file_test(p, G_FILE_TEST_IS_DIR);
    g_free(p);
    return ok;
}

gboolean ac4_busy_downloading(void) { return ac4_busy; }

/* Chaînes repérées comme AC-4 (clé : empreinte de l'URL), dans ac4.ini. */
static char *chan_key(const char *url)
{
    char *h = g_compute_checksum_for_string(G_CHECKSUM_SHA1, url, -1);
    h[16] = 0;
    return h;
}

static gboolean known(const char *url)
{
    GKeyFile *k = g_key_file_new();
    char *path = cfg_path("ac4.ini"), *key = chan_key(url);
    g_key_file_load_from_file(k, path, G_KEY_FILE_NONE, NULL);
    gboolean r = g_key_file_get_boolean(k, "ac4", key, NULL);
    g_free(key);
    g_free(path);
    g_key_file_free(k);
    return r;
}

static void remember(const char *url)
{
    GKeyFile *k = g_key_file_new();
    char *path = cfg_path("ac4.ini"), *key = chan_key(url), *dir = g_path_get_dirname(path);
    g_key_file_load_from_file(k, path, G_KEY_FILE_KEEP_COMMENTS, NULL);
    g_key_file_set_boolean(k, "ac4", key, TRUE);
    g_mkdir_with_parents(dir, 0700);
    g_key_file_save_to_file(k, path, NULL);
    g_free(dir);
    g_free(key);
    g_free(path);
    g_key_file_free(k);
}

gboolean ac4_known(const char *url) { return url && known(url); }

/* ---- journaux ---------------------------------------------------------------
   HomeRunPlayer-ac4.log : ce que fait l'appli ; HomeRunPlayer-ffmpeg.log : la sortie de ffmpeg (en ajout, un
   en-tête par lancement).  Dans $XDG_RUNTIME_DIR, sinon le dossier temporaire ; au-delà de 4 Mo au démarrage,
   l'ancien est renommé en .old. */
static GMutex logmu;
static char *app_log, *ff_log;

static char *rt_path(const char *name)
{
    const char *d = g_getenv("XDG_RUNTIME_DIR");
    if (!d || !*d || !g_file_test(d, G_FILE_TEST_IS_DIR)) d = g_get_tmp_dir();
    return g_build_filename(d, name, NULL);
}

static void rotate(const char *p)
{
    GStatBuf st;
    if (!g_stat(p, &st) && st.st_size > (4 << 20)) {
        char *o = g_strconcat(p, ".old", NULL);
        g_rename(p, o);
        g_free(o);
    }
}

void ac4_log(const char *fmt, ...)
{
    if (!app_log) return;
    va_list ap;
    va_start(ap, fmt);
    char *m = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    GDateTime *t = g_date_time_new_now_local();
    char *ts = g_date_time_format(t, "%Y-%m-%d %H:%M:%S");
    g_mutex_lock(&logmu);
    FILE *f = fopen(app_log, "a");
    if (f) {
        fprintf(f, "%s.%03d  %s\n", ts, g_date_time_get_microsecond(t) / 1000, m);
        fclose(f);
    }
    g_mutex_unlock(&logmu);
    g_free(ts);
    g_date_time_unref(t);
    g_free(m);
}

static void set_err(Relay *r, char *s)    /* prend s */
{
    g_mutex_lock(&mu);
    g_free(r->err);
    r->err = s;
    g_mutex_unlock(&mu);
}

char *ac4_fail_text(gboolean pip)
{
    Relay *r = &rl[!!pip];
    g_mutex_lock(&mu);
    char *s = r->err && *r->err ? g_strdup(r->err) : NULL;
    g_mutex_unlock(&mu);
    return s;
}

/* Fin du journal de ffmpeg (64 Ko au plus), g_free. */
static char *ff_log_tail(void)
{
    FILE *f = ff_log ? fopen(ff_log, "rb") : NULL;
    if (!f) return NULL;
    long want = 65536;
    if (fseek(f, 0, SEEK_END) == 0) {
        long sz = ftell(f);
        if (sz < want) want = sz;
        fseek(f, sz - want, SEEK_SET);
    }
    char *b = g_malloc((gsize)want + 1);
    size_t n = fread(b, 1, (size_t)want, f);
    b[n] = 0;
    fclose(f);
    return b;
}

/* ---- relais ffmpeg --------------------------------------------------------- */
static void kill_proc(Relay *r)
{
    g_mutex_lock(&mu);
    GSubprocess *p = r->proc;
    r->proc = NULL;
    g_mutex_unlock(&mu);
    if (p) {
        g_subprocess_force_exit(p);
        g_subprocess_wait(p, NULL, NULL);
        g_object_unref(p);
    }
}

void ac4_stop(gboolean pip)
{
    Relay *r = &rl[!!pip];
    if (r->check_id) { g_source_remove(r->check_id); r->check_id = 0; }
    if (!r->on) return;
    ac4_log("relais%s arrêté (zapping vers une chaîne normale, arrêt ou fichier)", r->label);
    r->on = FALSE;
    g_atomic_int_inc(&r->gen);
    kill_proc(r);
}

static void child_setup(gpointer ud)
{
    (void)ud;
#ifdef __linux__
    prctl(PR_SET_PDEATHSIG, SIGKILL);   /* l'appli (ou le thread du relais) disparaît : ffmpeg aussi */
#endif
}

/* ---- langues : seule celle qu'on écoute est convertie (aclang.h) ---- */

/* Nom de la piste i, écrit comme ceux de VLC : « AC-4 - [English] », « AC-4 - [English 2] ». */
static void lang_raw(const AcLangs *l, int i, char *o, size_t cap)
{
    const char *n = AlName(l->code[i], NULL);
    int k = AlRank(l, i);
    if (k > 1) g_snprintf(o, cap, "AC-4 - [%s %d]", n ? n : l->code[i], k);
    else g_snprintf(o, cap, "AC-4 - [%s]", n ? n : l->code[i]);
}

/* Langues de la chaîne lue par le relais ; 0 si ffmpeg les convertit toutes, ou s'il n'y en a qu'une. */
int ac4_langs(gboolean pip, char names[][40], int cap, int *cur)
{
    Relay *r = &rl[!!pip];
    if (!r->on || r->track < 0) return 0;
    AcLangs l = { 0 };
    g_mutex_lock(&mu);
    const AcLangs *p = r->src ? AlGet(r->src) : NULL;
    if (p) l = *p;
    g_mutex_unlock(&mu);
    if (l.n < 2) return 0;
    int n = MIN(l.n, cap);
    for (int i = 0; i < n; i++) lang_raw(&l, i, names[i], 40);
    *cur = r->track;
    return n;
}

/* Piste à convertir : la langue mémorisée, sinon la première ; -1 = toutes (langue voulue, mais pistes encore inconnues). */
static int pick_track(const char *url)
{
    if (!cfg.audio_pref || !*cfg.audio_pref) return 0;
    AcLangs l = { 0 };
    g_mutex_lock(&mu);
    const AcLangs *p = AlGet(url);
    if (p) l = *p;
    g_mutex_unlock(&mu);
    if (!l.n) return -1;
    for (int i = 0; i < l.n; i++) {
        char raw[40], key[160];
        lang_raw(&l, i, raw, sizeof raw);
        track_key(raw, key, sizeof key);
        if (!strcmp(key, cfg.audio_pref)) return i;
    }
    return 0;
}

/* Premiers octets reçus : langues de la chaîne, lues dans le journal de ffmpeg.  FALSE : la piste demandée n'existe plus. */
static gboolean learn_langs(Relay *r, const char *url)
{
    char *t = ff_log_tail();
    AcLangs l = { 0 };
    if (t) AlParse(t, url, &l);
    g_free(t);
    if (!l.n) return TRUE;
    g_mutex_lock(&mu);
    AlPut(url, &l);
    g_mutex_unlock(&mu);
    GString *s = g_string_new(NULL);
    for (int i = 0; i < l.n; i++) g_string_append_printf(s, "%s%s", i ? ", " : "", l.code[i]);
    int k = r->track;
    ac4_log("  langues : %s ; convertie : %s", s->str, k < 0 ? "toutes" : k < l.n ? l.code[k] : "piste absente, relance");
    g_string_free(s, TRUE);
    return k < l.n;
}

/* Lance ffmpeg sur url ; renvoie le processus (sortie MPEG-TS sur stdout), ou NULL (cause dans r->err ; r = NULL : enregistrement). */
static GSubprocess *spawn(const char *url, Relay *r)
{
    char *exe = ffmpeg_path(), map[16] = "0:a?";           /* enregistrement (r = NULL) : toutes les langues */
    if (r && r->track >= 0) g_snprintf(map, sizeof map, "0:a:%d?", r->track);
    const char *argv[] = { exe, "-hide_banner", "-nostdin", "-loglevel", "level+verbose", "-stats", "-stats_period", "10",
        "-fflags", "+genpts+discardcorrupt", "-probesize", "5000000", "-analyzeduration", "3000000", "-i", url,
        "-map", "0:v:0?", "-map", map, "-c:v", "copy", "-c:a", "ac3", "-b:a", "384k", "-f", "mpegts", "pipe:1", NULL };
    GString *cmd = g_string_new(NULL);
    for (int i = 0; argv[i]; i++) {
        char *q = g_shell_quote(argv[i]);
        g_string_append_printf(cmd, "%s%s", i ? " " : "", q);
        g_free(q);
    }
    GSubprocessLauncher *l = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE);
    int fd = ff_log ? g_open(ff_log, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600) : -1;
    if (fd >= 0) {                                         /* en-tête de ce lancement dans le journal de ffmpeg */
        GDateTime *t = g_date_time_new_now_local();
        char *ts = g_date_time_format(t, "%Y-%m-%d %H:%M:%S");
        char *h = g_strdup_printf("\n=== %s  HomeRun Player %s — %s\n", ts, APP_VERSION, cmd->str);
        if (write(fd, h, strlen(h)) < 0) { /* journal plein ou illisible : tant pis */ }
        g_free(h);
        g_free(ts);
        g_date_time_unref(t);
        g_subprocess_launcher_take_stderr_fd(l, fd);
    }
    g_subprocess_launcher_set_child_setup(l, child_setup, NULL, NULL);
    g_subprocess_launcher_set_cwd(l, ac4_dir);
    GError *e = NULL;
    GSubprocess *p = g_subprocess_launcher_spawnv(l, argv, &e);
    if (!p) {
        const char *why = e ? e->message : "?";
        g_warning("ffmpeg AC-4 : %s", why);
        ac4_log("ÉCHEC du lancement de ffmpeg (%s) : %s", why, cmd->str);
        if (r) set_err(r, TF(S_ac4_ff_nostart, why));
        if (e) g_error_free(e);
    } else {
        ac4_log("ffmpeg lancé, pid %s : %s", g_subprocess_get_identifier(p) ? g_subprocess_get_identifier(p) : "?", cmd->str);
        if (hr_debug) g_message("relais AC-4 : ffmpeg lancé sur %s (journal %s)", url, ff_log ? ff_log : "-");
    }
    g_object_unref(l);
    g_string_free(cmd, TRUE);
    g_free(exe);
    return p;
}

/* Enregistrement d'une chaîne AC-4 (rec.c) : ffmpeg lit le tuner, copie l'image et convertit le son en
   AC-3 ; l'appelant lit sa sortie et l'arrête lui-même (indépendant du relais de l'image). */
gboolean ac4_rec_convert(const char *url)
{
    return cfg.ac4 && url && ac4_installed() && known(url);
}

GSubprocess *ac4_spawn_rec(const char *url)
{
    return spawn(url, NULL);
}

static gboolean send_all(int s, const void *b, size_t n)
{
    const char *p = b;
    while (n) {
        ssize_t k = send(s, p, n, MSG_NOSIGNAL);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return FALSE;
        p += k;
        n -= (size_t)k;
    }
    return TRUE;
}

/* « ; N erreur(s) de ffmpeg, la dernière : … » depuis le dernier appel, sinon "" (à libérer). */
static char *ff_news(Relay *r)
{
    FILE *f = ff_log ? g_fopen(ff_log, "rb") : NULL;
    if (!f) return g_strdup("");
    fseek(f, 0, SEEK_END);
    long end = ftell(f);
    g_mutex_lock(&mu);
    long at = MIN(MAX(r->ff_pos, end - 65536), end);
    r->ff_pos = end;
    g_mutex_unlock(&mu);
    char *b = g_malloc0((gsize)(end - at) + 1), *last = NULL;
    fseek(f, at, SEEK_SET);
    b[fread(b, 1, (size_t)(end - at), f)] = 0;
    fclose(f);
    int n = 0;
    for (char *l = b; *l;) {
        size_t k = strcspn(l, "\r\n");
        gboolean more = l[k] != 0;
        l[k] = 0;
        if (strncmp(l, "===", 3) && (strstr(l, "[error]") || strstr(l, "[fatal]") || strstr(l, "corrupt"))) { n++; last = l; }
        l += k + more;
    }
    char *o = n ? g_strdup_printf(" ; %d erreur(s) de ffmpeg, la dernière : %.200s", n, last) : g_strdup("");
    g_free(b);
    return o;
}

/* Réception du tuner HDHomeRun qui lit cette chaîne (http://<tuner>:5004/auto/v<n°> → status.json), sinon "". */
static char *tuner_status(const char *src)
{
    char host[200], num[32];
    const char *v = src ? strstr(src, "/v") : NULL;
    if (!v || sscanf(src, "http://%199[^/:]", host) != 1 || sscanf(v, "/v%31[0-9.]", num) != 1 ||
        (!strstr(src, "/auto/v") && !strstr(src, "/tuner"))) return g_strdup("");
    char *url = g_strdup_printf("http://%s/status.json", host), *b = net_get(url, 3000, NULL);
    g_free(url);
    if (!b) return g_strdup("tuner muet");
    GString *o = g_string_new(NULL);
    JVal *j = json_parse(b);
    for (int pass = 0; j && j->t == J_ARR && pass < 2 && !o->len; pass++)     /* le tuner de cette chaîne, sinon tous ceux qui servent */
        for (int i = 0; i < j->cnt; i++) {
            const JVal *t = &j->v[i];
            const char *vn = json_str(t, "VctNumber"), *rs = json_str(t, "Resource");
            if (!vn || (!pass && strcmp(vn, num))) continue;
            g_string_append_printf(o, "%s%s (%s) : signal %.0f %%, qualité %.0f %%, symboles %.0f %%", o->len ? " ; " : "", rs ? rs : "tuner", vn,
                                   json_num(t, "SignalStrengthPercent", 0), json_num(t, "SignalQualityPercent", 0),
                                   json_num(t, "SymbolQualityPercent", 0));
        }
    json_free(j);
    g_free(b);
    return g_string_free(o, FALSE);
}

static gpointer why_thread(gpointer pv)
{
    Relay *r = pv;
    g_mutex_lock(&mu);
    char *src = g_strdup(r->src);
    g_mutex_unlock(&mu);
    char *a = tuner_status(src), *b = ff_news(r);
    if (*a || *b) ac4_log("    à ce moment-là : %s%s", a, *a || !*b ? b : b + 3);
    g_free(a);
    g_free(b);
    g_free(src);
    return NULL;
}

static void watch_say(const char *s) { ac4_log("  ! %s", s); }

/* Temps de processeur pris par ffmpeg (ms). */
static long long cpu_ms(GSubprocess *p)
{
    const char *id = g_subprocess_get_identifier(p);
    char *path = id ? g_strdup_printf("/proc/%s/stat", id) : NULL, *t = NULL;
    long long r = 0;
    if (path && g_file_get_contents(path, &t, NULL, NULL)) {
        const char *q = strrchr(t, ')');                    /* utime, stime : champs 14 et 15 */
        long long u = 0, s = 0;
        if (q && sscanf(q + 1, " %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %lld %lld", &u, &s) == 2) r = (u + s) * 1000 / sysconf(_SC_CLK_TCK);
    }
    g_free(t);
    g_free(path);
    return r;
}

/* Sons que libVLC a reçus trop tard et jetés : l'autre cause possible d'une coupure. */
static gboolean lost_tick(gpointer ud)
{
    (void)ud;
    if (!rl[0].on || !app.mp) { rl[0].lost_id = 0; return G_SOURCE_REMOVE; }
    libvlc_media_t *m = libvlc_media_player_get_media(app.mp);
    libvlc_media_stats_t s;
    memset(&s, 0, sizeof s);
    if (m && libvlc_media_get_stats(m, &s)) {
        if (s.i_lost_abuffers > rl[0].lost) ac4_log("  ! libVLC a jeté %d morceau(x) de son arrivé(s) trop tard", s.i_lost_abuffers - rl[0].lost);
        rl[0].lost = s.i_lost_abuffers;
    }
    if (m) libvlc_media_release(m);
    return G_SOURCE_CONTINUE;
}

/* Une connexion de libVLC : « GET /ac4/<gen> » (ac4pip : encart), puis le flux converti jusqu'à la fin ou au zapping. */
static gpointer client_thread(gpointer pv)
{
    int s = GPOINTER_TO_INT(pv);
    char req[1024];
    int n = 0;
    ssize_t got;
    while (n < (int)sizeof req - 1 && (got = recv(s, req + n, sizeof req - 1 - (size_t)n, 0)) > 0) {
        n += (int)got;
        req[n] = 0;
        if (strstr(req, "\r\n\r\n")) break;
    }
    req[n] = 0;
    char l1[200];
    size_t k1 = strcspn(req, "\r\n");
    g_strlcpy(l1, req, MIN(k1 + 1, sizeof l1));
    int g = -1;
    Relay *r = &rl[g_str_has_prefix(req, "GET /ac4pip/")];
    ac4_log("connexion de libVLC : « %s » (génération attendue %d)", l1, g_atomic_int_get(&r->gen));
    if (sscanf(req, "GET /%*[a-z0-9]/%d", &g) != 1 || g != g_atomic_int_get(&r->gen)) {
        ac4_log("  → 404 (ancienne génération ou requête inconnue)");
        static const char nf[] = "HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n";
        send_all(s, nf, sizeof nf - 1);
        close(s);
        return NULL;
    }
    if (hr_debug) g_message("relais AC-4 : connexion de libVLC (/%s/%d)", r->path, g);
    g_mutex_lock(&mu);
    char *url = g_strdup(r->src);
    g_mutex_unlock(&mu);
    ac4_log("  source : %s", url ? url : "(aucune)");
    GStatBuf lst;
    if (ff_log && !g_stat(ff_log, &lst)) { g_mutex_lock(&mu); r->ff_pos = (long)lst.st_size; g_mutex_unlock(&mu); }
    GSubprocess *p = url ? spawn(url, r) : NULL;
    /* chaîne changée pendant le lancement : arrêté ici, sans toucher au ffmpeg de la nouvelle */
    GSubprocess *old = NULL;
    if (p) {
        g_mutex_lock(&mu);
        gboolean late = g != g_atomic_int_get(&r->gen);
        if (!late) { old = r->proc; r->proc = g_object_ref(p); }
        g_mutex_unlock(&mu);
        if (late) {
            ac4_log("  ffmpeg lancé trop tard (chaîne changée) : arrêté");
            g_subprocess_force_exit(p);
            g_subprocess_wait(p, NULL, NULL);
            g_clear_object(&p);
        }
    }
    if (!p) {
        ac4_log("  → 503 (ffmpeg non lancé)");
        static const char er[] = "HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n";
        send_all(s, er, sizeof er - 1);
        close(s);
        g_free(url);
        return NULL;
    }
    if (old) { g_subprocess_force_exit(old); g_subprocess_wait(old, NULL, NULL); g_object_unref(old); }

    static const char ok[] = "HTTP/1.0 200 OK\r\nContent-Type: video/mp2t\r\nCache-Control: no-cache\r\n\r\n";
    gint64 t0 = g_get_monotonic_time(), last = t0;
    guint64 total = 0;
    const char *why = "réponse 200 non envoyée à libVLC";
    if (send_all(s, ok, sizeof ok - 1)) {
        GInputStream *in = g_subprocess_get_stdout_pipe(p);
        char *buf = g_malloc(188 * 1024);
        TsWatch *w = g_new(TsWatch, 1);
        TwInit(w, 0, 1, watch_say);
        long long cpu = cpu_ms(p);
        why = "fin de la sortie de ffmpeg (ffmpeg arrêté)";
        for (;;) {
            if (g != g_atomic_int_get(&r->gen)) { why = "zapping (nouvelle génération)"; break; }
            gint64 r0 = g_get_monotonic_time() / 1000;
            gssize rd = g_input_stream_read(in, buf, 188 * 1024, NULL, NULL);
            if (rd <= 0) break;
            gint64 r1 = g_get_monotonic_time() / 1000;
            if (TwFeed(w, buf, (size_t)rd, r1, total ? r1 - r0 : 0) && (!r->why_at || r1 - r->why_at >= 10000)) {
                r->why_at = r1;                            /* cause : 10 s au moins entre deux recherches */
                g_thread_unref(g_thread_new("ac4-why", why_thread, r));
            }
            if (!total) {
                ac4_log("  premiers octets de ffmpeg après %lld ms", (long long)((g_get_monotonic_time() - t0) / 1000));
                if (!learn_langs(r, url)) { why = "piste son absente"; break; }      /* la chaîne a changé de pistes */
            }
            total += (guint64)rd;
            if (!send_all(s, buf, (size_t)rd)) { why = "libVLC a fermé la connexion"; break; }
            gint64 now = g_get_monotonic_time();
            if (now - last >= 30 * G_USEC_PER_SEC) {
                char sm[300], *fn = ff_news(r);
                long long c = cpu_ms(p);
                ac4_log("  …%s %llu Ko relayés en %lld s ; %s ; processeur pour la conversion : %lld %% d'un cœur%s", r->label,
                        (unsigned long long)(total / 1024), (long long)((now - t0) / G_USEC_PER_SEC), TwSummary(w, now / 1000, sm, sizeof sm),
                        (c - cpu) * 100000 / (long long)(now - last), fn);
                g_free(fn);
                last = now;
                cpu = c;
            }
        }
        g_free(buf);
        g_free(w);
    }
    g_free(url);
    gboolean mine = g == g_atomic_int_get(&r->gen);
    gboolean ended = !strncmp(why, "fin de la sortie", 16);
    if (!mine && ended) { why = "zapping (ffmpeg arrêté par l'appli)"; ended = FALSE; }
    /* ffmpeg s'est arrêté tout seul : on lui laisse 2 s pour finir, afin d'avoir son code de sortie */
    for (int i = 0; ended && i < 40 && g_subprocess_get_identifier(p); i++) g_usleep(50000);
    g_mutex_lock(&mu);
    if (r->proc == p) { g_object_unref(r->proc); r->proc = NULL; }
    g_mutex_unlock(&mu);
    g_subprocess_force_exit(p);
    g_subprocess_wait(p, NULL, NULL);
    int code = -1, sig = 0;
    if (g_subprocess_get_if_exited(p)) code = g_subprocess_get_exit_status(p);
    else if (g_subprocess_get_if_signaled(p)) sig = g_subprocess_get_term_sig(p);
    g_object_unref(p);
    char *how = code >= 0 ? g_strdup_printf("code de sortie de ffmpeg %d", code)
              : sig ? g_strdup_printf("ffmpeg arrêté par le signal %d", sig) : g_strdup("code de sortie de ffmpeg inconnu");
    ac4_log("  relais terminé : %s ; %llu Ko en %lld s ; %s", why, (unsigned long long)(total / 1024),
            (long long)((g_get_monotonic_time() - t0) / G_USEC_PER_SEC), how);
    g_free(how);
    if (mine && ended) {                                   /* cause pour l'écran, avant que libVLC ne voie la fin */
        char *tail = ff_log_tail(), e[300];
        ffmpeg_log_error(tail, e, sizeof e);
        g_free(tail);
        size_t el = strlen(e);
        if (!el) g_snprintf(e, sizeof e, code >= 0 ? "code %d" : "signal %d", code >= 0 ? code : sig);
        else if (code > 0) g_snprintf(e + el, sizeof e - el, " (code %d)", code);
        else if (code < 0 && sig) g_snprintf(e + el, sizeof e - el, " (signal %d)", sig);
        set_err(r, TF(S_ac4_ff_stopped, e));
        char *t = ac4_fail_text(r == &rl[1]);
        ac4_log("  erreur affichée : %s", t ? t : "");
        g_free(t);
    }
    close(s);
    if (hr_debug) g_message("relais AC-4 : connexion /%s/%d terminée", r->path, g);
    return NULL;
}

static gpointer server_thread(gpointer pv)
{
    int l = GPOINTER_TO_INT(pv);
    for (;;) {
        int c = accept(l, NULL, NULL);
        if (c < 0) {
            if (errno == EINTR || errno == ECONNABORTED) continue;
            break;
        }
        GThread *t = g_thread_try_new("ac4-client", client_thread, GINT_TO_POINTER(c), NULL);
        if (t) g_thread_unref(t); else close(c);
    }
    return NULL;
}

/* Démarre le serveur local au premier besoin ; FALSE si impossible. */
static gboolean server_up(void)
{
    if (lsn >= 0) return TRUE;
    int l = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (l < 0) return FALSE;
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t al = sizeof a;
    if (bind(l, (struct sockaddr *)&a, sizeof a) || listen(l, 4) || getsockname(l, (struct sockaddr *)&a, &al)) {
        close(l);
        return FALSE;
    }
    lsn_port = ntohs(a.sin_port);
    lsn = l;
    GThread *t = g_thread_try_new("ac4-server", server_thread, GINT_TO_POINTER(l), NULL);
    if (t) g_thread_unref(t);
    return TRUE;
}

/* Cette chaîne passe-t-elle par le relais ?  Si oui, adresse locale à donner à libVLC (g_free). */
char *ac4_play_url(const char *url, gboolean pip)
{
    Relay *r = &rl[!!pip];
    if (r->check_id) { g_source_remove(r->check_id); r->check_id = 0; }
    if (!cfg.ac4 || !url || !ac4_installed() || !known(url) || !server_up()) { ac4_stop(pip); return NULL; }
    g_mutex_lock(&mu);
    g_free(r->src);
    r->src = g_strdup(url);
    g_mutex_unlock(&mu);
    r->track = pick_track(url);
    int g = g_atomic_int_add(&r->gen, 1) + 1;
    kill_proc(r);
    r->on = TRUE;
    set_err(r, NULL);
    int i = playlist_find_url(&app.ch, url);
    ac4_log("relais%s pour « %s » (%s) : génération %d, http://127.0.0.1:%d/%s/%d", r->label, i >= 0 ? app.ch.v[i].name : "?",
            url, g, lsn_port, r->path, g);
    return g_strdup_printf("http://127.0.0.1:%d/%s/%d", lsn_port, r->path, g);
}

gboolean ac4_active(gboolean pip) { return rl[!!pip].on; }

/* ---- détection : image sans aucune piste son que VLC sait décoder ------------ */
static gboolean audio_codec_ok(uint32_t f)
{
    static const char *ok[] = { "mp4a", "a52 ", "eac3", "mpga", "mp3 ", "mp2 ", "lpcm", "araw", "dts ", "opus",
                                "vorb", "flac", "alac", "mlp ", "trhd", "s16l", "s16b", "f32l", "ADTS", "LATM", "LOAS" };
    char s[4];
    memcpy(s, &f, 4);
    for (size_t i = 0; i < G_N_ELEMENTS(ok); i++)
        if (!memcmp(s, ok[i], 4)) return TRUE;
    return FALSE;
}

/* Le lecteur mp a une image et aucune piste son lisible : la chaîne idx est notée AC-4 (TRUE). */
static gboolean detect(libvlc_media_player_t *mp, int idx)
{
    libvlc_media_t *m = libvlc_media_player_get_media(mp);
    if (!m) return FALSE;
    libvlc_media_track_t **tr = NULL;
    unsigned n = libvlc_media_tracks_get(m, &tr);
    int video = 0, audio_ok = 0;
    GString *seen = g_string_new(NULL);
    for (unsigned i = 0; i < n; i++) {
        if (tr[i]->i_type == libvlc_track_video) video++;
        else if (tr[i]->i_type == libvlc_track_audio && audio_codec_ok(tr[i]->i_codec)) audio_ok++;
        char fc[5];
        memcpy(fc, &tr[i]->i_codec, 4);
        fc[4] = 0;
        for (int k = 0; k < 4; k++) if ((unsigned char)fc[k] < 32 || (unsigned char)fc[k] > 126) fc[k] = '?';
        g_string_append_printf(seen, "%s%s:%s%s%s", i ? ", " : "",
                               tr[i]->i_type == libvlc_track_audio ? "audio" : tr[i]->i_type == libvlc_track_video ? "vidéo" :
                               tr[i]->i_type == libvlc_track_text ? "texte" : "?", fc,
                               tr[i]->psz_language ? "/" : "", tr[i]->psz_language ? tr[i]->psz_language : "");
    }
    ac4_log("pistes de « %s » : %s → %s", app.ch.v[idx].name, n ? seen->str : "(aucune)",
            !video ? "pas d'image, rien à faire" : audio_ok ? "son lisible par VLC" : "AUCUN son lisible : chaîne notée AC-4");
    g_string_free(seen, TRUE);
    if (tr) libvlc_media_tracks_release(tr, n);
    libvlc_media_release(m);
    if (hr_debug) g_message("AC-4 ? %d piste(s) vidéo, %d piste(s) son lisible(s)", video, audio_ok);
    if (!video || audio_ok) return FALSE;
    const char *url = app.ch.v[idx].url;
    remember(url);
    if (hr_debug) g_message("AC-4 : chaîne « %s » notée (son illisible par VLC)", app.ch.v[idx].name);
    return TRUE;
}

static gboolean check_cb(gpointer p)
{
    int idx = GPOINTER_TO_INT(p);
    rl[0].check_id = 0;
    if (rl[0].on || idx != app.cur || idx < 0 || idx >= app.ch.n || !app.mp || app.live_paused ||
        libvlc_media_player_get_state(app.mp) != libvlc_Playing || !detect(app.mp, idx))
        return G_SOURCE_REMOVE;
    if (cfg.ac4 && ac4_installed()) {
        app_flash(T(S_ac4_converting));
        app_play_restart();
    } else {
        app_flash_for(T(S_ac4_unplayable_desk), 8000);
    }
    return G_SOURCE_REMOVE;
}

/* Appelée quand la lecture d'une chaîne commence (événement Playing de l'image principale). */
void ac4_on_playing(void)
{
    if (rl[0].on) {
        rl[0].lost = 0;
        if (!rl[0].lost_id) rl[0].lost_id = g_timeout_add_seconds(5, lost_tick, NULL);
    }
    if (rl[0].on || app.cur < 0) return;
    if (rl[0].check_id) g_source_remove(rl[0].check_id);
    rl[0].check_id = g_timeout_add_seconds(4, check_cb, GINT_TO_POINTER(app.cur));
}

/* Encart : quelques secondes après son image, et quand on lui donne le son.  Son AC-4 : relu par le relais ;
   pas écouté : rien à convertir. */
void ac4_pip_check(void)
{
    int idx = app.pip_idx;
    if (rl[1].check_id) { g_source_remove(rl[1].check_id); rl[1].check_id = 0; }
    if (rl[1].on || idx < 0 || idx >= app.ch.n || !app.pip ||
        libvlc_media_player_get_state(app.pip) != libvlc_Playing) return;
    if ((!known(app.ch.v[idx].url) && !detect(app.pip, idx)) || !app.sound_on_pip) return;
    if (cfg.ac4 && ac4_installed()) {
        app_flash(T(S_ac4_converting));
        app_start_pip(idx);
    } else {
        app_flash_for(T(S_ac4_unplayable_desk), 8000);
    }
}

static gboolean pip_check_cb(gpointer p)
{
    (void)p;
    rl[1].check_id = 0;
    ac4_pip_check();
    return G_SOURCE_REMOVE;
}

/* Appelée quand la lecture de l'encart commence. */
void ac4_on_pip_playing(void)
{
    if (rl[1].on) return;
    if (rl[1].check_id) g_source_remove(rl[1].check_id);
    rl[1].check_id = g_timeout_add_seconds(4, pip_check_cb, NULL);
}

/* ---- téléchargement de ffmpeg-ac4-linux-x86_64.tar.gz ------------------------- */
typedef struct { char *err; gint64 size; } Dl;

/* Contenu décompressé d'un .tar.gz (g_bytes) ou NULL. */
static GBytes *gunzip(const char *data, gsize len)
{
    GInputStream *mem = g_memory_input_stream_new_from_data(data, (gssize)len, NULL);
    GConverter *z = G_CONVERTER(g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP));
    GInputStream *in = g_converter_input_stream_new(mem, z);
    GByteArray *out = g_byte_array_new();
    char buf[65536];
    gssize r;
    gboolean ok = TRUE;
    while ((r = g_input_stream_read(in, buf, sizeof buf, NULL, NULL)) > 0) {
        g_byte_array_append(out, (guint8 *)buf, (guint)r);
        if (out->len > (256u << 20)) { ok = FALSE; break; }
    }
    if (r < 0) ok = FALSE;
    g_object_unref(in);
    g_object_unref(z);
    g_object_unref(mem);
    if (!ok) { g_byte_array_unref(out); return NULL; }
    return g_byte_array_free_to_bytes(out);
}

static void dl_work(gpointer p)
{
    Dl *d = p;
    gsize len = 0;
    ac4_log("téléchargement de ffmpeg AC-4 : %s", AC4_PKG_URL);
    char *e = NULL, *buf = net_get_bin(AC4_PKG_URL, 600000, &len, &e);
    ac4_log("  reçu %" G_GSIZE_FORMAT " octets%s%s", len, buf ? "" : ", erreur : ", buf ? "" : e ? e : "?");
    if (!buf) { d->err = e ? e : g_strdup("?"); return; }
    char *hex = g_compute_checksum_for_data(G_CHECKSUM_SHA256, (const guchar *)buf, len);
    ac4_log("  SHA-256 %s (attendu %s) : %s", hex, AC4_PKG_SHA, g_ascii_strcasecmp(hex, AC4_PKG_SHA) ? "DIFFÉRENT" : "conforme");
    if (g_ascii_strcasecmp(hex, AC4_PKG_SHA)) {
        d->err = g_strdup(T(S_ac4_bad_sha));
    } else {
        GBytes *tar = gunzip(buf, len);
        if (!tar) d->err = g_strdup(T(S_ac4_bad_sha));
        static const char *files[3] = { "ffmpeg", "LICENSE.txt", "SOURCE.txt" };
        g_mkdir_with_parents(ac4_dir, 0755);
        for (int i = 0; tar && i < 3 && !d->err; i++) {
            gsize tl = 0, n = 0;
            const guint8 *t = g_bytes_get_data(tar, &tl);
            const guint8 *f = tar_find(t, tl, files[i], &n);
            char *q = g_build_filename(ac4_dir, files[i], NULL), *part = g_strconcat(q, ".part", NULL);
            if (!f || !g_file_set_contents(part, (const char *)f, (gssize)n, NULL) ||
                g_chmod(part, i ? 0644 : 0755) || g_rename(part, q))
                d->err = TF(S_ac4_install_failed, files[i], ac4_dir);
            if (!i) d->size = (gint64)n;
            g_free(part);
            g_free(q);
        }
        if (tar) g_bytes_unref(tar);
    }
    ac4_log("  installation : %s", d->err ? d->err : "réussie");
    g_free(hex);
    g_free(buf);
}

static void dl_done(gpointer p)
{
    Dl *d = p;
    ac4_busy = FALSE;
    if (!d->err) {
        cfg.ac4 = TRUE;
        cfg_save();
        /* chaîne AC-4 en cours : elle reprend tout de suite avec le son */
        if (app.cur >= 0 && app.cur < app.ch.n && known(app.ch.v[app.cur].url) && !app.live_paused) app_play_restart();
        ac4_pip_check();
    } else {
        char *m = TF(S_ac4_dl_failed, d->err);
        ui_message(app.win, APP_NAME, m);
        g_free(m);
        g_free(d->err);
    }
    g_free(d);
    settings_ac4_refresh();
}

/* Bouton « Télécharger ffmpeg AC-4 et activer ». */
void ac4_download(void)
{
    if (ac4_busy) return;
    ac4_busy = TRUE;
    settings_ac4_refresh();
    bg_run(dl_work, dl_done, g_new0(Dl, 1));
}

/* Option activée / désactivée dans ⚙ Paramètres : la chaîne AC-4 en cours change de lecture. */
void ac4_set_enabled(gboolean on)
{
    if (on && !ac4_installed()) { ac4_download(); return; }
    if (cfg.ac4 == on) return;
    cfg.ac4 = on;
    cfg_save();
    if (app.cur >= 0 && app.cur < app.ch.n && known(app.ch.v[app.cur].url) && !app.live_paused) app_play_restart();
    if (app.sound_on_pip && app.pip_idx >= 0 && app.pip_idx < app.ch.n && known(app.ch.v[app.pip_idx].url)) app_start_pip(app.pip_idx);
}

void ac4_init(void)
{
    const char *o = g_getenv("HR_AC4_DIR");   /* essais : autre dossier de ffmpeg */
    ac4_dir = o && *o ? g_strdup(o) : g_build_filename(g_get_user_data_dir(), "homerun-player", "ffmpeg-ac4-3", NULL);   /* -3 : conversion allégée */
    app_log = rt_path("HomeRunPlayer-ac4.log");
    ff_log = rt_path("HomeRunPlayer-ffmpeg.log");
    rotate(app_log);
    rotate(ff_log);
    char *exe = ffmpeg_path();
    GStatBuf st;
    gboolean has = !g_stat(exe, &st);
    ac4_log("=== HomeRun Player %s — option son AC-4 %s ; ffmpeg %s (%s, %lld octets)", APP_VERSION,
            cfg.ac4 ? "ACTIVÉE" : "désactivée", has && ac4_installed() ? "présent" : "ABSENT", exe, has ? (long long)st.st_size : 0LL);
    g_free(exe);
}

/* Bouton « Journaux AC-4… » : ouvre les deux journaux avec l'application par défaut. */
void ac4_open_logs(GtkWindow *parent)
{
    const char *f[2] = { app_log, ff_log };
    gboolean any = FALSE;
    for (int i = 0; i < 2; i++) {
        if (!f[i] || !g_file_test(f[i], G_FILE_TEST_IS_REGULAR)) continue;
        any = TRUE;
        char *uri = g_filename_to_uri(f[i], NULL, NULL);
        GError *e = NULL;
        if (uri && !g_app_info_launch_default_for_uri(uri, NULL, &e)) {
            char *m = g_strdup_printf("%s\n\n%s", f[i], e ? e->message : "?");
            ui_message(parent, APP_NAME, m);
            g_free(m);
        }
        if (e) g_error_free(e);
        g_free(uri);
    }
    if (!any) ui_message(parent, APP_NAME, T(S_ac4_no_logs));
}

#define LOG_MAIL "contact.popovradio@gmail.com"

/* Ajoute à « o » la fin (2 Mo) d'un journal, à partir d'un début de ligne ; TRUE s'il a du contenu. */
static gboolean log_append(GString *o, const char *path)
{
    char *b = NULL;
    gsize n = 0;
    const gsize cap = 2u << 20;
    if (!path || !g_file_get_contents(path, &b, &n, NULL) || !n) { g_free(b); return FALSE; }
    const char *s = b;
    gsize k = n;
    if (n > cap) {
        s = b + n - cap;
        const char *nl = memchr(s, '\n', cap);
        if (nl) s = nl + 1;
        k = (gsize)(b + n - s);
    }
    char *name = g_path_get_basename(path);
    g_string_append_printf(o, "\n##### %s (%lu Ko)%s\n", name, (unsigned long)(n / 1024), n > cap ? " — fin" : "");
    g_string_append_len(o, s, (gssize)k);
    g_free(name);
    g_free(b);
    return TRUE;
}

static void send_ok(gpointer data)
{
    const char *path = data;
    char *dir = g_path_get_dirname(path), *uri = g_filename_to_uri(dir, NULL, NULL);
    char *su = g_uri_escape_string("HomeRun Player " APP_VERSION " — AC-4 log — Linux", NULL, FALSE);
    char *bo = g_uri_escape_string(T(S_log_send_body), NULL, FALSE);
    char *m = g_strdup_printf("mailto:" LOG_MAIL "?subject=%s&body=%s", su, bo);
    if (uri) ui_open_uri(NULL, uri);
    ui_open_uri(NULL, m);
    g_free(m); g_free(bo); g_free(su); g_free(uri); g_free(dir);
}

/* Bouton « Envoyer au développeur… » : journaux réunis dans Téléchargements (une messagerie en bac à sable n'a pas
   accès à $XDG_RUNTIME_DIR), e-mail tout prêt et dossier ouvert pour joindre le fichier. */
void ac4_send_logs(GtkWindow *parent)
{
    const char *d = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
    if (!d || !g_file_test(d, G_FILE_TEST_IS_DIR)) d = g_get_home_dir();
    char *osn = g_get_os_info(G_OS_INFO_KEY_PRETTY_NAME);
    GString *o = g_string_new(NULL);
    g_string_append_printf(o, "HomeRun Player " APP_VERSION " — %s\n" LOG_MAIL "\n", osn ? osn : "Linux");
    gboolean any = log_append(o, app_log);
    any |= log_append(o, ff_log);
    char *path = g_build_filename(d, "HomeRunPlayer-log.txt", NULL);
    GError *e = NULL;
    if (!any) ui_message(parent, APP_NAME, T(S_ac4_no_logs));
    else if (!g_file_set_contents(path, o->str, (gssize)o->len, &e)) ui_message(parent, APP_NAME, e ? e->message : path);
    else {
        char *m = TF(S_log_send_ask, LOG_MAIL, path);
        ui_confirm(parent, APP_NAME, m, NULL, send_ok, g_strdup(path), g_free);
        g_free(m);
    }
    if (e) g_error_free(e);
    g_string_free(o, TRUE);
    g_free(osn);
    g_free(path);
}

const char *ac4_folder(void) { return ac4_dir; }

void ac4_shutdown(void)
{
    for (int i = 0; i < 2; i++) {
        if (rl[i].check_id) { g_source_remove(rl[i].check_id); rl[i].check_id = 0; }
        g_atomic_int_inc(&rl[i].gen);
        kill_proc(&rl[i]);
    }
    if (lsn >= 0) { shutdown(lsn, SHUT_RDWR); close(lsn); lsn = -1; }
}
