/*
 * gapi_hyphen.c -- gapi_hyphen (CInclude/gapi.h): the hyphenation
 * patterns of the host through libhyphen, the same on every host that
 * has libhyphen.  Only where the patterns are differs.
 *
 * A language's patterns are hyph_<lang>.dic in one of the directories;
 * its first line names their encoding.  libhyphen takes lower case
 * words in that encoding.  It counts the places in characters for the
 * patterns it takes as UTF-8, in bytes for the others (and for UTF-8
 * ones whose name has a byte order mark before it); here they are
 * characters.
 *
 * Without GAPI_HAVE_HYPHEN every call is GHAL_ERR_UNSUPPORTED.
 */
#include "gapi.h"
#include "gapi_dict.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef GAPI_HAVE_HYPHEN
#include <hyphen.h>
#endif

#define MAX_WORD 256

#ifdef GAPI_HAVE_HYPHEN

struct gapi_hyphenator {
    HyphenDict *d;
    gapi_dict_enc enc;
};

static char *hyphenPath;	/* set by gapi_hyphen_set_path, or NULL */

/* the directories to look in, separated by GAPI_DICT_PATH_SEP */
static const char *SearchPath(void)
{
    static char def[1024];
    const char *env;

    if (hyphenPath)
        return hyphenPath;
    def[0] = 0;
    env = getenv("DICPATH");
    if (env && *env)
        snprintf(def, sizeof(def), "%s%c", env, GAPI_DICT_PATH_SEP);
#ifndef __DJGPP__
    snprintf(def + strlen(def), sizeof(def) - strlen(def),
             "/usr/share/hyphen:/usr/share/myspell:"
             "/usr/share/myspell/dicts");
#endif
    return def;
}

/* hyph_<lang>.dic, found in the path */
static int FindPatterns(const char *lang, char *file, size_t size)
{
    const char *p = SearchPath();
    char dir[512];

    while ((p = gapi_dict_next_dir(p, dir, sizeof(dir))) != NULL) {
        snprintf(file, size, "%s/hyph_%s.dic", dir, lang);
        if (gapi_dict_file_exists(file))
            return 1;
    }
    return 0;
}

/* the lower case of a character (Latin-1, the letters of ISO8859-15
 * and Latin Extended-A, as the patterns have them) */
static unsigned Lower(unsigned u)
{
    if ((u >= 'A' && u <= 'Z') ||
        (u >= 0xc0 && u <= 0xde && u != 0xd7))
        return u + 0x20;
    if (u >= 0x100 && u <= 0x137 && !(u & 1))
        return u + 1;
    if (u >= 0x139 && u <= 0x148 && (u & 1))
        return u + 1;
    if (u >= 0x14a && u <= 0x177 && !(u & 1))
        return u + 1;
    if (u == 0x178)
        return 0xff;
    if (u == 0x179 || u == 0x17b || u == 0x17d)
        return u + 1;
    return u;
}

/* a UTF-8 word in lower case */
static int LowerUtf8(const char *word, char *out, size_t size)
{
    const unsigned char *s = (const unsigned char *) word;
    size_t n = 0;

    while (*s) {
        unsigned u = Lower(gapi_dict_decode_utf8(&s));

        if (u < 0x80) {
            if (n + 1 >= size)
                return 0;
            out[n++] = (char) u;
        } else if (u < 0x800) {
            if (n + 2 >= size)
                return 0;
            out[n++] = (char) (0xc0 | (u >> 6));
            out[n++] = (char) (0x80 | (u & 0x3f));
        } else if (u < 0x10000) {
            if (n + 3 >= size)
                return 0;
            out[n++] = (char) (0xe0 | (u >> 12));
            out[n++] = (char) (0x80 | ((u >> 6) & 0x3f));
            out[n++] = (char) (0x80 | (u & 0x3f));
        } else {
            if (n + 4 >= size)
                return 0;
            out[n++] = (char) (0xf0 | (u >> 18));
            out[n++] = (char) (0x80 | ((u >> 12) & 0x3f));
            out[n++] = (char) (0x80 | ((u >> 6) & 0x3f));
            out[n++] = (char) (0x80 | (u & 0x3f));
        }
    }
    out[n] = 0;
    return 1;
}

ghal_status gapi_hyphen_set_path(const char *dirs)
{
    free(hyphenPath);
    hyphenPath = NULL;
    if (dirs) {
        hyphenPath = malloc(strlen(dirs) + 1);
        if (!hyphenPath)
            return GHAL_ERR_NOMEM;
        strcpy(hyphenPath, dirs);
    }
    return GHAL_OK;
}

ghal_status gapi_hyphen_open(const char *lang, gapi_hyphenator **hp)
{
    char file[600], base[80];
    gapi_hyphenator *h;
    size_t n;

    if (!hp)
        return GHAL_ERR_INVAL;
    *hp = NULL;
    if (!gapi_dict_lang_ok(lang))
        return GHAL_ERR_INVAL;
    if (!FindPatterns(lang, file, sizeof(file))) {
        /* the language alone: "nl" for "nl_NL" */
        n = strcspn(lang, "_-");
        if (!lang[n] || n >= sizeof(base))
            return GHAL_ERR_NOTFOUND;
        memcpy(base, lang, n);
        base[n] = 0;
        if (!FindPatterns(base, file, sizeof(file)))
            return GHAL_ERR_NOTFOUND;
    }
    h = calloc(1, sizeof(*h));
    if (!h)
        return GHAL_ERR_NOMEM;
    h->d = hnj_hyphen_load(file);
    if (!h->d) {
        free(h);
        return GHAL_ERR_FORMAT;
    }
    h->enc = h->d->utf8 ? GAPI_ENC_UTF8 : gapi_dict_encoding(h->d->cset);
    if (h->enc == GAPI_ENC_UNKNOWN) {
        hnj_hyphen_free(h->d);
        free(h);
        return GHAL_ERR_FORMAT;
    }
    *hp = h;
    return GHAL_OK;
}

void gapi_hyphen_close(gapi_hyphenator *hp)
{
    if (!hp)
        return;
    hnj_hyphen_free(hp->d);
    free(hp);
}

ghal_status gapi_hyphen_points(gapi_hyphenator *hp, const char *word,
                               uint16_t *points, size_t size, int *count)
{
    char low[MAX_WORD], w[MAX_WORD], hyphens[MAX_WORD + 5];
    char **rep = NULL;
    int *pos = NULL, *cut = NULL;
    int len, i, chars, nchars;

    if (!hp || !word || !points || !count)
        return GHAL_ERR_INVAL;
    *count = 0;
    if (!LowerUtf8(word, low, sizeof(low)) ||
        !gapi_dict_to(hp->enc, low, w, sizeof(w)))
        return GHAL_OK;
    len = (int) strlen(w);
    if (!len)
        return GHAL_OK;
    memset(hyphens, 0, sizeof(hyphens));
    if (hnj_hyphen_hyphenate2(hp->d, w, len, hyphens, NULL, &rep, &pos,
                              &cut)) {
        /* (nothing to free when it fails) */
        return GHAL_OK;
    }
    if (rep) {
        for (i = 0; i < len; i++)
            free(rep[i]);
        free(rep);
    }
    free(pos);
    free(cut);
    if (hp->d->utf8) {
        /* counted in characters already */
        nchars = 0;
        for (i = 0; i < len; i++)
            if (((unsigned char) w[i] & 0xc0) != 0x80)
                nchars++;
        for (i = 0; i < nchars - 1; i++)
            if ((hyphens[i] & 1) && (size_t) *count < size)
                points[(*count)++] = (uint16_t) (i + 1);
        return GHAL_OK;
    }
    /* counted in bytes: only after the last byte of a character */
    chars = 0;
    for (i = 0; i < len - 1; i++) {
        if (hp->enc == GAPI_ENC_UTF8 &&
            ((unsigned char) w[i + 1] & 0xc0) == 0x80)
            continue;
        chars++;
        if ((hyphens[i] & 1) && (size_t) *count < size)
            points[(*count)++] = (uint16_t) chars;
    }
    return GHAL_OK;
}

#else /* !GAPI_HAVE_HYPHEN */

struct gapi_hyphenator {
    int unused;
};

ghal_status gapi_hyphen_set_path(const char *dirs)
{
    (void) dirs;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_hyphen_open(const char *lang, gapi_hyphenator **hp)
{
    (void) lang;
    if (hp)
        *hp = NULL;
    return GHAL_ERR_UNSUPPORTED;
}

void gapi_hyphen_close(gapi_hyphenator *hp)
{
    (void) hp;
}

ghal_status gapi_hyphen_points(gapi_hyphenator *hp, const char *word,
                               uint16_t *points, size_t size, int *count)
{
    (void) hp;
    (void) word;
    (void) points;
    (void) size;
    if (count)
        *count = 0;
    return GHAL_ERR_UNSUPPORTED;
}

#endif /* GAPI_HAVE_HYPHEN */
