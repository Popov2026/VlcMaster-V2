/*
 * tswatch.h — surveillance d'un flux MPEG-TS relayé (son AC-4 converti)
 *
 * Note chaque coupure du son avec ce qui l'explique : trou dans les horodatages du son, son absent alors que
 * l'image continue, paquets perdus, attente sans aucune donnée.  Ne change rien au flux.
 * C standard, sans dépendance : le même fichier sert à Windows (src/) et à Linux (linux/src/), à garder
 * identiques ; testé par linux/tests/test_core.c.                    (↔ TsWatch.kt, TsWatch.swift)
 */
#ifndef TSWATCH_H
#define TSWATCH_H
#include <stdio.h>
#include <string.h>

#define TW_WAIT  700                 /* ms sans aucune donnée */
#define TW_MORE  28                  /* ms de plus que l'écart habituel entre deux paquets de son */
#define TW_LINES 12                  /* incidents détaillés par période */

typedef struct {
    int packets, sound;              /* que surveiller : paquets perdus, son */
    void (*log)(const char *line);
    int holes, lost, waits; long long holeMs;       /* depuis le début */
    unsigned char carry[188]; int carryN;
    unsigned char seen[8192], cc[8192];
    int aPid, away, hasA; long long aPts;
    int gap[9], gapN;                /* derniers écarts entre paquets de son (ms) */
    int lines, hidden;
    int started; long long pT, pMedia, pHoleMs; int pHoles, pLost, pWaits;      /* période du bilan */
} TsWatch;

static void TwInit(TsWatch *w, int packets, int sound, void (*log)(const char *))
{
    memset(w, 0, sizeof *w);
    w->packets = packets; w->sound = sound; w->log = log; w->aPid = -1;
}

static void TwSay(TsWatch *w, const char *s)
{
    if (w->lines >= TW_LINES) { w->hidden++; return; }
    w->lines++;
    if (w->log) w->log(s);
}

static long long TwDiff(long long a, long long b)
{
    const long long m = (1LL << 33) - 1;
    long long d = (a - b) & m;
    return d > m / 2 ? d - m - 1 : d;
}

/* Écart habituel entre deux paquets de son (médiane des derniers, 32 ms au moins) ; 0 = pas encore connu. */
static int TwUsual(const TsWatch *w)
{
    int s[9], n = w->gapN < 9 ? w->gapN : 9;
    if (n < 4) return 0;
    for (int i = 0; i < n; i++) { int j = i, v = w->gap[i]; while (j > 0 && s[j - 1] > v) { s[j] = s[j - 1]; j--; } s[j] = v; }
    return s[n / 2] > 32 ? s[n / 2] : 32;
}

static void TwPacket(TsWatch *w, const unsigned char *b)
{
    int pid = ((b[1] & 0x1f) << 8) | b[2], afc = (b[3] >> 4) & 3;
    char t[160];
    if (pid == 0x1fff) return;
    if (w->packets) {
        if (b[1] & 0x80) { w->lost++; return; }              /* paquet marqué abîmé par le tuner */
        if (afc & 1) {
            int c = b[3] & 15, p = w->cc[pid], disc = afc == 3 && b[4] > 0 && (b[5] & 0x80);
            if (w->seen[pid] && !disc && c != p && c != ((p + 1) & 15)) w->lost += (c - p - 1) & 15;
            w->cc[pid] = (unsigned char)c; w->seen[pid] = 1;
        }
    }
    if (!w->sound || !(b[1] & 0x40) || !(afc & 1)) return;
    int o = 4 + (afc == 3 ? b[4] + 1 : 0);
    if (o + 14 > 188) return;
    const unsigned char *p = b + o;
    if (p[0] || p[1] || p[2] != 1) return;
    int video = p[3] >= 0xe0 && p[3] <= 0xef;
    if (!video && p[3] != 0xbd && !(p[3] >= 0xc0 && p[3] <= 0xdf)) return;
    if (!(p[7] & 0x80)) return;
    long long pts = ((long long)((p[9] >> 1) & 7) << 30) | ((long long)p[10] << 22) | ((long long)(p[11] >> 1) << 15)
                  | ((long long)p[12] << 7) | (p[13] >> 1);
    if (video) {
        long long d = w->hasA ? TwDiff(pts, w->aPts) : 0;
        if (!w->away && d >= 3 * 90000LL && d <= 60 * 90000LL) { w->away = 1; TwSay(w, "SON ABSENT du flux alors que l'image continue"); }
        return;
    }
    if (w->aPid < 0) w->aPid = pid;
    if (pid != w->aPid) return;
    if (w->hasA) {
        long long d = TwDiff(pts, w->aPts);
        if (d < -45000 || d > 60 * 90000LL) { snprintf(t, sizeof t, "saut de l'horloge du flux : %lld ms", d / 90); TwSay(w, t); }
        else {
            w->pMedia += d / 90;
            int u = TwUsual(w);
            w->gap[w->gapN++ % 9] = (int)(d / 90);
            if (w->gapN >= 1 << 30) w->gapN = 9;
            if (u && d > (long long)(u + TW_MORE) * 90) {
                long long ms = d / 90 - u;
                w->holes++; w->holeMs += ms;
                snprintf(t, sizeof t, "COUPURE DU SON : %lld ms manquantes dans le flux", ms);
                TwSay(w, t);
            }
        }
    }
    w->aPts = pts; w->hasA = 1; w->away = 0;
}

/* Analyse n octets ; waited = attente (ms) avant leur arrivée.  1 si quelque chose d'anormal a été noté. */
static int TwFeed(TsWatch *w, const void *data, size_t n, long long now, long long waited)
{
    const unsigned char *b = (const unsigned char *)data;
    int h0 = w->holes, l0 = w->lost, ev = 0;
    size_t i = 0;
    char t[160];
    if (!w->started) { w->started = 1; w->pT = now; }
    else if (waited >= TW_WAIT) {
        w->waits++; ev = 1;
        snprintf(t, sizeof t, "aucune donnée reçue pendant %lld ms", waited); TwSay(w, t);
    }
    if (w->carryN) {
        size_t k = (size_t)(188 - w->carryN); if (k > n) k = n;
        memcpy(w->carry + w->carryN, b, k); w->carryN += (int)k; i = k;
        if (w->carryN < 188) return ev;
        w->carryN = 0; TwPacket(w, w->carry);
    }
    while (i < n) {
        if (b[i] != 0x47) { i++; continue; }
        if (n - i < 188) { w->carryN = (int)(n - i); memcpy(w->carry, b + i, n - i); break; }
        TwPacket(w, b + i); i += 188;
    }
    if (w->lost > l0) { snprintf(t, sizeof t, "%d paquet(s) perdu(s) ou abîmé(s) à la réception", w->lost - l0); TwSay(w, t); }
    return ev || w->holes > h0 || w->lost > l0;
}

/* Bilan depuis le précédent (toutes les 30 s environ). */
static const char *TwSummary(TsWatch *w, long long now, char *o, size_t cap)
{
    size_t n = 0;
#define TW_ADD(...) do { if (n < cap) { int k_ = snprintf(o + n, cap - n, __VA_ARGS__); if (k_ > 0) n += (size_t)k_; } } while (0)
    o[0] = 0;
    if (w->sound) {
        long long tn = (now - w->pT) / 100, md = w->pMedia / 100;
        if (w->holes == w->pHoles) TW_ADD("son sans coupure");
        else TW_ADD("%d coupure(s) du son, %lld ms", w->holes - w->pHoles, w->holeMs - w->pHoleMs);
        TW_ADD(" ; %lld.%lld s de son en %lld.%lld s", md / 10, md % 10, tn / 10, tn % 10);
    }
    if (w->packets) {
        if (w->lost == w->pLost) TW_ADD("%saucun paquet perdu", n ? " ; " : "");
        else TW_ADD("%s%d paquet(s) perdu(s)", n ? " ; " : "", w->lost - w->pLost);
    }
    if (w->waits > w->pWaits) TW_ADD(" ; %d attente(s) sans donnée", w->waits - w->pWaits);
    if (w->hidden) TW_ADD(" ; %d autre(s) incident(s) non détaillé(s)", w->hidden);
#undef TW_ADD
    w->pT = now; w->pMedia = 0; w->pHoles = w->holes; w->pHoleMs = w->holeMs; w->pLost = w->lost; w->pWaits = w->waits;
    w->lines = w->hidden = 0;
    return o;
}
#endif
