/*
 * aclang.h — langues d'une chaîne AC-4 : seule celle qu'on écoute est convertie (chacune coûte autant de processeur)
 *
 * Les langues d'une chaîne sont lues dans le journal de ffmpeg à son premier passage, et gardées tant que l'appli
 * tourne.  C standard, sans dépendance : le même fichier sert à Windows (src/) et à Linux (linux/src/), à garder
 * identiques ; testé par linux/tests/test_core.c.                    (↔ Ac4.kt, Ac4.swift)
 */
#ifndef ACLANG_H
#define ACLANG_H
#include <stdio.h>
#include <string.h>

#define AL_MAX 8
typedef struct { int n; char code[AL_MAX][4]; } AcLangs;             /* « eng », « spa »… ; n = 0 : inconnues */

/* Pistes son du dernier flux ouvert à cette adresse ; 0 si ffmpeg n'a pas fini de l'analyser. */
static int AlParse(const char *log, const char *url, AcLangs *o)
{
    char key[1100];
    const char *a = NULL, *b, *p;
    o->n = 0;
    snprintf(key, sizeof key, "from '%s'", url);
    for (p = log; (p = strstr(p, key)); p++) a = p;
    if (!a || !(b = strstr(a, "Stream mapping"))) return 0;
    while (a < b && o->n < AL_MAX) {
        const char *e = a + strcspn(a, "\r\n"), *s = strstr(a, "Stream #0:"), *u = strstr(a, ": Audio:");
        if (s && u && s < u && u < e) {
            char *c = o->code[o->n++];
            strcpy(c, "und");
            if (u - s > 5 && u[-1] == ')' && u[-5] == '(') { memcpy(c, u - 4, 3); c[3] = 0; }
        }
        a = e + strspn(e, "\r\n");
        if (a == e) break;
    }
    return o->n;
}

/* Langue : code à deux lettres et nom anglais, tel que VLC l'écrit ; NULL si elle n'est pas dans la table. */
static const char *AlName(const char *code, const char **two)
{
    static const char *L[][3] = {
        { "eng", "en", "English" }, { "spa", "es", "Spanish" }, { "fra", "fr", "French" }, { "fre", "fr", "French" },
        { "por", "pt", "Portuguese" }, { "kor", "ko", "Korean" }, { "zho", "zh", "Chinese" }, { "chi", "zh", "Chinese" },
        { "vie", "vi", "Vietnamese" }, { "deu", "de", "German" }, { "ger", "de", "German" }, { "ita", "it", "Italian" },
        { "jpn", "ja", "Japanese" }, { "rus", "ru", "Russian" }, { "ara", "ar", "Arabic" }, { "hin", "hi", "Hindi" },
        { "pol", "pl", "Polish" },
    };
    for (size_t i = 0; i < sizeof L / sizeof L[0]; i++)
        if (!strcmp(L[i][0], code)) { if (two) *two = L[i][1]; return L[i][2]; }
    return NULL;
}

/* Rang de la piste i parmi celles de sa langue (1, 2…) : la même langue peut être là deux fois. */
static int AlRank(const AcLangs *l, int i)
{
    int r = 1;
    for (int k = 0; k < i; k++) r += !strcmp(l->code[k], l->code[i]);
    return r;
}

/* Langues des dernières chaînes vues.  L'appelant protège l'accès entre threads. */
static struct { char url[1024]; AcLangs l; } g_al[24];
static int g_alNext;
static AcLangs *AlGet(const char *url)
{
    for (int i = 0; i < 24; i++) if (g_al[i].url[0] && !strcmp(g_al[i].url, url)) return &g_al[i].l;
    return NULL;
}
static void AlPut(const char *url, const AcLangs *l)
{
    AcLangs *o = AlGet(url);
    if (!o) { snprintf(g_al[g_alNext].url, sizeof g_al[0].url, "%s", url); o = &g_al[g_alNext].l; g_alNext = (g_alNext + 1) % 24; }
    *o = *l;
}
#endif
