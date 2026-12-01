/*
 * gapi_thes.c -- gapi_thes (CInclude/gapi.h): the host's thesauri
 * through MyThes, the same on every host that has MyThes.  Only where
 * the thesauri are differs.
 *
 * A language's thesaurus is an index and a data file
 * (th_<lang>_v2.idx and .dat; th_<lang> and thes_<lang> too, th_de_DE
 * the DOS 8.3 name) in one of the directories; the data file's first line names its encoding.  Each
 * meaning of a word is a line: its part of speech in parentheses
 * ("(adj)") or "-", then its synonyms, some with notes in parentheses
 * after them ("(similar term)", "(ugs.)").  MyThes itself is C++; it
 * is behind gapi_mythes.cpp.
 *
 * Without GAPI_HAVE_MYTHES every call is GHAL_ERR_UNSUPPORTED.
 */
#include "gapi.h"
#include "gapi_dict.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef GAPI_HAVE_MYTHES

#include "gapi_mythes.h"

#define MAX_WORD 256

struct gapi_thesaurus {
    void *mt;
    gapi_dict_enc enc;
    gapi_mythes_entry *m;	/* the meanings of the last lookup */
    int n;
};

static char *thesPath;		/* set by gapi_thes_set_path, or NULL */

/* the directories to look in, separated by GAPI_DICT_PATH_SEP */
static const char *SearchPath(void)
{
    static char def[1024];
    const char *env;

    if (thesPath)
        return thesPath;
    def[0] = 0;
    env = getenv("DICPATH");
    if (env && *env)
        snprintf(def, sizeof(def), "%s%c", env, GAPI_DICT_PATH_SEP);
#ifndef __DJGPP__
    snprintf(def + strlen(def), sizeof(def) - strlen(def),
             "/usr/share/mythes:/usr/share/myspell:"
             "/usr/share/myspell/dicts");
#endif
    return def;
}

/* the index and data file of a language, found in the path */
static int FindThesaurus(const char *lang, char *idx, char *dat,
                         size_t size)
{
    static const char *const names[] = { "th_%s_v2", "th_%s", "thes_%s" };
    const char *p = SearchPath();
    char dir[512], base[128];
    size_t i;

    while ((p = gapi_dict_next_dir(p, dir, sizeof(dir))) != NULL) {
        for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
            snprintf(base, sizeof(base), names[i], lang);
            if (!gapi_dict_name_fits(dir, base))
                continue;
            snprintf(idx, size, "%s/%s.idx", dir, base);
            snprintf(dat, size, "%s/%s.dat", dir, base);
            if (gapi_dict_file_exists(idx) && gapi_dict_file_exists(dat))
                return 1;
        }
    }
    return 0;
}

ghal_status gapi_thes_set_path(const char *dirs)
{
    free(thesPath);
    thesPath = NULL;
    if (dirs) {
        thesPath = malloc(strlen(dirs) + 1);
        if (!thesPath)
            return GHAL_ERR_NOMEM;
        strcpy(thesPath, dirs);
    }
    return GHAL_OK;
}

ghal_status gapi_thes_open(const char *lang, gapi_thesaurus **tp)
{
    char idx[600], dat[600], base[80];
    gapi_thesaurus *t;
    size_t n;

    if (!tp)
        return GHAL_ERR_INVAL;
    *tp = NULL;
    if (!gapi_dict_lang_ok(lang))
        return GHAL_ERR_INVAL;
    if (!FindThesaurus(lang, idx, dat, sizeof(idx))) {
        /* the language alone: "nl" for "nl_NL" */
        n = strcspn(lang, "_-");
        if (!lang[n] || n >= sizeof(base))
            return GHAL_ERR_NOTFOUND;
        memcpy(base, lang, n);
        base[n] = 0;
        if (!FindThesaurus(base, idx, dat, sizeof(idx)))
            return GHAL_ERR_NOTFOUND;
    }
    t = calloc(1, sizeof(*t));
    if (!t)
        return GHAL_ERR_NOMEM;
    t->mt = gapi_mythes_open(idx, dat);
    if (!t->mt) {
        free(t);
        return GHAL_ERR_NOMEM;
    }
    /* (no encoding: the files could not be read) */
    t->enc = gapi_mythes_encoding(t->mt) ?
        gapi_dict_encoding(gapi_mythes_encoding(t->mt)) : GAPI_ENC_UNKNOWN;
    if (t->enc == GAPI_ENC_UNKNOWN) {
        gapi_mythes_close(t->mt);
        free(t);
        return GHAL_ERR_FORMAT;
    }
    *tp = t;
    return GHAL_OK;
}

/* the meanings of the last lookup freed */
static void Forget(gapi_thesaurus *t)
{
    if (t->m)
        gapi_mythes_free(t->mt, &t->m, t->n);
    t->m = NULL;
    t->n = 0;
}

void gapi_thes_close(gapi_thesaurus *tp)
{
    if (!tp)
        return;
    Forget(tp);
    gapi_mythes_close(tp->mt);
    free(tp);
}

/* the meanings of a UTF-8 word, if it is in the thesaurus' encoding */
static int Lookup(gapi_thesaurus *t, const char *word)
{
    char w[MAX_WORD];

    if (!gapi_dict_to(t->enc, word, w, sizeof(w)) || !w[0])
        return 0;
    t->n = gapi_mythes_lookup(t->mt, w, &t->m);
    if (!t->n)
        Forget(t);
    return t->n;
}

ghal_status gapi_thes_lookup(gapi_thesaurus *tp, const char *word,
                             int *meanings)
{
    char low[MAX_WORD];

    if (!tp || !word || !meanings)
        return GHAL_ERR_INVAL;
    Forget(tp);
    /* the index has words as they are written, most in lower case */
    if (!Lookup(tp, word) && gapi_dict_lower_utf8(word, low, sizeof(low)) &&
        strcmp(low, word))
        (void) Lookup(tp, low);
    *meanings = tp->n;
    return GHAL_OK;
}

ghal_status gapi_thes_meaning(gapi_thesaurus *tp, int meaning,
                              gapi_thes_pos *pos, int *synonyms)
{
    static const struct {
        const char *name;
        gapi_thes_pos pos;
    } parts[] = {
        { "(adj)", GAPI_THES_ADJECTIVE }, { "(noun)", GAPI_THES_NOUN },
        { "(adv)", GAPI_THES_ADVERB }, { "(verb)", GAPI_THES_VERB }
    };
    const char *d;
    size_t i, n;

    if (!tp || meaning < 0 || meaning >= tp->n || !pos || !synonyms)
        return GHAL_ERR_INVAL;
    d = tp->m[meaning].defn ? tp->m[meaning].defn : "";
    while (*d == ' ')
        d++;
    *pos = GAPI_THES_OTHER;
    for (i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
        n = strlen(parts[i].name);
        if (!strncmp(d, parts[i].name, n) && (!d[n] || d[n] == ' ')) {
            *pos = parts[i].pos;
            break;
        }
    }
    *synonyms = tp->m[meaning].count;
    return GHAL_OK;
}

ghal_status gapi_thes_synonym(gapi_thesaurus *tp, int meaning, int synonym,
                              char *buf, size_t size)
{
    char s[MAX_WORD];
    size_t n;
    int depth;

    if (!tp || meaning < 0 || meaning >= tp->n || synonym < 0 ||
        synonym >= tp->m[meaning].count || !buf || !size)
        return GHAL_ERR_INVAL;
    n = strlen(tp->m[meaning].psyns[synonym]);
    if (n >= sizeof(s))
        return GHAL_ERR_NOMEM;
    memcpy(s, tp->m[meaning].psyns[synonym], n + 1);
    /* the notes after it: " (...)" at the end, as long as a word stays */
    for (;;) {
        while (n && s[n - 1] == ' ')
            s[--n] = 0;
        if (!n || s[n - 1] != ')')
            break;
        depth = 0;
        while (n) {
            n--;
            if (s[n] == ')')
                depth++;
            else if (s[n] == '(' && !--depth)
                break;
        }
        if (depth || !n || s[n - 1] != ' ') {
            /* "(eingeschossiges) Haus" or unbalanced: as it is */
            n = strlen(s);
            break;
        }
        s[n] = 0;
    }
    if (!n)
        n = strlen(s);
    if (!gapi_dict_from(tp->enc, s, buf, size))
        return GHAL_ERR_NOMEM;
    return GHAL_OK;
}

#else /* !GAPI_HAVE_MYTHES */

struct gapi_thesaurus {
    int unused;
};

ghal_status gapi_thes_set_path(const char *dirs)
{
    (void) dirs;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_thes_open(const char *lang, gapi_thesaurus **tp)
{
    (void) lang;
    if (tp)
        *tp = NULL;
    return GHAL_ERR_UNSUPPORTED;
}

void gapi_thes_close(gapi_thesaurus *tp)
{
    (void) tp;
}

ghal_status gapi_thes_lookup(gapi_thesaurus *tp, const char *word,
                             int *meanings)
{
    (void) tp;
    (void) word;
    if (meanings)
        *meanings = 0;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_thes_meaning(gapi_thesaurus *tp, int meaning,
                              gapi_thes_pos *pos, int *synonyms)
{
    (void) tp;
    (void) meaning;
    (void) pos;
    if (synonyms)
        *synonyms = 0;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_thes_synonym(gapi_thesaurus *tp, int meaning, int synonym,
                              char *buf, size_t size)
{
    (void) tp;
    (void) meaning;
    (void) synonym;
    if (buf && size)
        buf[0] = 0;
    return GHAL_ERR_UNSUPPORTED;
}

#endif /* GAPI_HAVE_MYTHES */
