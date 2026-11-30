/*
 * gapi_spell.c -- gapi_spell (CInclude/gapi.h): the spelling
 * dictionaries of the host through Hunspell's C interface, the same on
 * every host that has Hunspell (linux; dos32 once Hunspell is built
 * with DJGPP).  Only where the dictionaries are differs.
 *
 * A dictionary is <lang>.aff with <lang>.dic in one of the directories.
 * Hunspell takes words in the dictionary's encoding (the .aff's SET);
 * GAPI's words are UTF-8, converted here for UTF-8, ISO8859-1 and
 * ISO8859-15 dictionaries.  A word with a character the dictionary's
 * encoding does not have is not in it.
 *
 * Without GAPI_HAVE_HUNSPELL every call is GHAL_ERR_UNSUPPORTED.
 */
#include "gapi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef GAPI_HAVE_HUNSPELL
#include <dirent.h>
#include <hunspell.h>
#endif

#ifdef __DJGPP__
#define PATH_SEP ';'
#else
#define PATH_SEP ':'
#endif

#define MAX_WORD 256

#ifdef GAPI_HAVE_HUNSPELL

typedef enum { ENC_UTF8, ENC_LATIN1, ENC_LATIN9 } Encoding;

struct gapi_speller {
    Hunhandle *h;
    Encoding enc;
};

static char *spellPath;		/* set by gapi_spell_set_path, or NULL */

/* the directories to look in, separated by PATH_SEP (static) */
static const char *SearchPath(void)
{
    static char def[1024];
    const char *env;

    if (spellPath)
        return spellPath;
    def[0] = 0;
    env = getenv("DICPATH");
    if (env && *env)
        snprintf(def, sizeof(def), "%s%c", env, PATH_SEP);
#ifdef __DJGPP__
    return def;
#else
    snprintf(def + strlen(def), sizeof(def) - strlen(def),
             "/usr/share/hunspell:/usr/share/myspell:"
             "/usr/share/myspell/dicts");
    return def;
#endif
}

/* the next directory of the path into dir; NULL at the end */
static const char *NextDir(const char *p, char *dir, size_t size)
{
    size_t n;
    const char *e;

    while (*p == PATH_SEP)
        p++;
    if (!*p)
        return NULL;
    e = strchr(p, PATH_SEP);
    n = e ? (size_t) (e - p) : strlen(p);
    if (n >= size)
        n = size - 1;
    memcpy(dir, p, n);
    dir[n] = 0;
    return p + n;
}

static int FileExists(const char *path)
{
    FILE *f = fopen(path, "rb");

    if (!f)
        return 0;
    fclose(f);
    return 1;
}

/* a language name is letters, digits, '_' and '-' only */
static int LangOk(const char *lang)
{
    const char *c;

    if (!lang || !*lang || strlen(lang) > 64)
        return 0;
    for (c = lang; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') ||
              (*c >= '0' && *c <= '9') || *c == '_' || *c == '-'))
            return 0;
    return 1;
}

/* the dictionary's two files, found in the path */
static int FindDict(const char *lang, char *aff, char *dic, size_t size)
{
    const char *p = SearchPath();
    char dir[512];

    while ((p = NextDir(p, dir, sizeof(dir))) != NULL) {
        snprintf(aff, size, "%s/%s.aff", dir, lang);
        snprintf(dic, size, "%s/%s.dic", dir, lang);
        if (FileExists(aff) && FileExists(dic))
            return 1;
    }
    return 0;
}

/* ISO8859-15's eight characters that differ from ISO8859-1 */
static const struct { unsigned char c; unsigned u; } latin9[] = {
    { 0xa4, 0x20ac }, { 0xa6, 0x0160 }, { 0xa8, 0x0161 },
    { 0xb4, 0x017d }, { 0xb8, 0x017e }, { 0xbc, 0x0152 },
    { 0xbd, 0x0153 }, { 0xbe, 0x0178 }
};

/* the next character of UTF-8 text; 0xfffd for a bad sequence */
static unsigned DecodeUtf8(const unsigned char **sp)
{
    const unsigned char *s = *sp;
    unsigned u, n, i;

    if (s[0] < 0x80) {
        *sp = s + 1;
        return s[0];
    }
    if ((s[0] & 0xe0) == 0xc0) {
        u = s[0] & 0x1f;
        n = 1;
    } else if ((s[0] & 0xf0) == 0xe0) {
        u = s[0] & 0x0f;
        n = 2;
    } else if ((s[0] & 0xf8) == 0xf0) {
        u = s[0] & 0x07;
        n = 3;
    } else {
        *sp = s + 1;
        return 0xfffd;
    }
    for (i = 1; i <= n; i++) {
        if ((s[i] & 0xc0) != 0x80) {
            *sp = s + i;
            return 0xfffd;
        }
        u = (u << 6) | (s[i] & 0x3f);
    }
    *sp = s + n + 1;
    return u;
}

/* UTF-8 to the dictionary's encoding; 0 if a character is not in it */
static int ToDict(Encoding enc, const char *word, char *out, size_t size)
{
    const unsigned char *s = (const unsigned char *) word;
    size_t n = 0;

    if (enc == ENC_UTF8) {
        if (strlen(word) >= size)
            return 0;
        strcpy(out, word);
        return 1;
    }
    while (*s) {
        unsigned u = DecodeUtf8(&s), i;
        int c = -1;

        if (enc == ENC_LATIN9) {
            for (i = 0; i < sizeof(latin9) / sizeof(latin9[0]); i++) {
                if (latin9[i].u == u)
                    c = latin9[i].c;
                if (latin9[i].c == u)
                    u = 0x110000;	/* not in ISO8859-15 */
            }
        }
        if (c < 0 && u < 0x100)
            c = (int) u;
        if (c < 0 || n + 1 >= size)
            return 0;
        out[n++] = (char) c;
    }
    out[n] = 0;
    return 1;
}

/* the dictionary's encoding to UTF-8; 0 if it does not fit */
static int FromDict(Encoding enc, const char *word, char *out, size_t size)
{
    const unsigned char *s = (const unsigned char *) word;
    size_t n = 0;

    if (enc == ENC_UTF8) {
        if (strlen(word) >= size)
            return 0;
        strcpy(out, word);
        return 1;
    }
    for (; *s; s++) {
        unsigned u = *s, i;

        if (enc == ENC_LATIN9)
            for (i = 0; i < sizeof(latin9) / sizeof(latin9[0]); i++)
                if (latin9[i].c == *s)
                    u = latin9[i].u;
        if (u < 0x80) {
            if (n + 1 >= size)
                return 0;
            out[n++] = (char) u;
        } else if (u < 0x800) {
            if (n + 2 >= size)
                return 0;
            out[n++] = (char) (0xc0 | (u >> 6));
            out[n++] = (char) (0x80 | (u & 0x3f));
        } else {
            if (n + 3 >= size)
                return 0;
            out[n++] = (char) (0xe0 | (u >> 12));
            out[n++] = (char) (0x80 | ((u >> 6) & 0x3f));
            out[n++] = (char) (0x80 | (u & 0x3f));
        }
    }
    out[n] = 0;
    return 1;
}

static int SameName(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;

        if (x >= 'a' && x <= 'z')
            x = (char) (x - 'a' + 'A');
        if (y >= 'a' && y <= 'z')
            y = (char) (y - 'a' + 'A');
        if (x != y && !((x == '-' || x == '_') && (y == '-' || y == '_')))
            return 0;
    }
    return *a == *b;
}

ghal_status gapi_spell_set_path(const char *dirs)
{
    free(spellPath);
    spellPath = NULL;
    if (dirs) {
        spellPath = malloc(strlen(dirs) + 1);
        if (!spellPath)
            return GHAL_ERR_NOMEM;
        strcpy(spellPath, dirs);
    }
    return GHAL_OK;
}

ghal_status gapi_spell_list(char *langs, size_t size, int *count)
{
    const char *p = SearchPath();
    char dir[512], dic[600];
    size_t used = 0;
    int n = 0, fit = 1;

    if (!langs || size < 1 || !count)
        return GHAL_ERR_INVAL;
    langs[0] = 0;
    while ((p = NextDir(p, dir, sizeof(dir))) != NULL) {
        DIR *d = opendir(dir);
        struct dirent *e;

        if (!d)
            continue;
        while ((e = readdir(d)) != NULL) {
            size_t len = strlen(e->d_name);
            char lang[80];
            const char *q;
            int dup = 0;

            if (len < 5 || len - 4 >= sizeof(lang) ||
                !SameName(e->d_name + len - 4, ".aff"))
                continue;
            memcpy(lang, e->d_name, len - 4);
            lang[len - 4] = 0;
            if (!LangOk(lang))
                continue;
            snprintf(dic, sizeof(dic), "%s/%s.dic", dir, lang);
            if (!FileExists(dic))
                continue;
            /* the first directory that has it wins */
            for (q = langs; *q; q += strlen(q) + 1)
                if (SameName(q, lang))
                    dup = 1;
            if (dup)
                continue;
            n++;
            if (used + strlen(lang) + 2 > size) {
                fit = 0;
                continue;
            }
            strcpy(langs + used, lang);
            used += strlen(lang) + 1;
            langs[used] = 0;
        }
        closedir(d);
    }
    *count = n;
    return fit ? GHAL_OK : GHAL_ERR_NOSPACE;
}

ghal_status gapi_spell_open(const char *lang, gapi_speller **sp)
{
    char aff[600], dic[600];
    gapi_speller *s;
    const char *enc;

    if (!sp)
        return GHAL_ERR_INVAL;
    *sp = NULL;
    if (!LangOk(lang))
        return GHAL_ERR_INVAL;
    if (!FindDict(lang, aff, dic, sizeof(aff)))
        return GHAL_ERR_NOTFOUND;
    s = calloc(1, sizeof(*s));
    if (!s)
        return GHAL_ERR_NOMEM;
    s->h = Hunspell_create(aff, dic);
    if (!s->h) {
        free(s);
        return GHAL_ERR_FORMAT;
    }
    enc = Hunspell_get_dic_encoding(s->h);
    if (!enc || SameName(enc, "UTF-8"))
        s->enc = ENC_UTF8;
    else if (SameName(enc, "ISO8859-1") || SameName(enc, "ISO-8859-1"))
        s->enc = ENC_LATIN1;
    else if (SameName(enc, "ISO8859-15") || SameName(enc, "ISO-8859-15"))
        s->enc = ENC_LATIN9;
    else {
        Hunspell_destroy(s->h);
        free(s);
        return GHAL_ERR_FORMAT;
    }
    *sp = s;
    return GHAL_OK;
}

void gapi_spell_close(gapi_speller *sp)
{
    if (!sp)
        return;
    Hunspell_destroy(sp->h);
    free(sp);
}

ghal_status gapi_spell_check(gapi_speller *sp, const char *word,
                             int *correct)
{
    char w[MAX_WORD];

    if (!sp || !word || !correct)
        return GHAL_ERR_INVAL;
    *correct = ToDict(sp->enc, word, w, sizeof(w)) &&
               Hunspell_spell(sp->h, w) != 0;
    return GHAL_OK;
}

ghal_status gapi_spell_suggest(gapi_speller *sp, const char *word,
                               char *list, size_t size, int *count)
{
    char w[MAX_WORD], u[MAX_WORD * 3];
    char **sl = NULL;
    size_t used = 0;
    int n, i;

    if (!sp || !word || !list || size < 1 || !count)
        return GHAL_ERR_INVAL;
    list[0] = 0;
    *count = 0;
    if (!ToDict(sp->enc, word, w, sizeof(w)))
        return GHAL_OK;
    n = Hunspell_suggest(sp->h, &sl, w);
    for (i = 0; i < n; i++) {
        if (!FromDict(sp->enc, sl[i], u, sizeof(u)) ||
            used + strlen(u) + 2 > size)
            continue;
        strcpy(list + used, u);
        used += strlen(u) + 1;
        list[used] = 0;
        (*count)++;
    }
    if (sl)
        Hunspell_free_list(sp->h, &sl, n);
    return GHAL_OK;
}

ghal_status gapi_spell_add(gapi_speller *sp, const char *word)
{
    char w[MAX_WORD];

    if (!sp || !word || !*word)
        return GHAL_ERR_INVAL;
    if (!ToDict(sp->enc, word, w, sizeof(w)))
        return GHAL_ERR_FORMAT;
    return Hunspell_add(sp->h, w) == 0 ? GHAL_OK : GHAL_ERR_HOST;
}

ghal_status gapi_spell_remove(gapi_speller *sp, const char *word)
{
    char w[MAX_WORD];

    if (!sp || !word || !*word)
        return GHAL_ERR_INVAL;
    if (!ToDict(sp->enc, word, w, sizeof(w)))
        return GHAL_ERR_FORMAT;
    return Hunspell_remove(sp->h, w) == 0 ? GHAL_OK : GHAL_ERR_HOST;
}

#else /* !GAPI_HAVE_HUNSPELL */

struct gapi_speller {
    int unused;
};

ghal_status gapi_spell_set_path(const char *dirs)
{
    (void) dirs;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_spell_list(char *langs, size_t size, int *count)
{
    if (langs && size)
        langs[0] = 0;
    if (count)
        *count = 0;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_spell_open(const char *lang, gapi_speller **sp)
{
    (void) lang;
    if (sp)
        *sp = NULL;
    return GHAL_ERR_UNSUPPORTED;
}

void gapi_spell_close(gapi_speller *sp)
{
    (void) sp;
}

ghal_status gapi_spell_check(gapi_speller *sp, const char *word,
                             int *correct)
{
    (void) sp;
    (void) word;
    if (correct)
        *correct = 0;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_spell_suggest(gapi_speller *sp, const char *word,
                               char *list, size_t size, int *count)
{
    (void) sp;
    (void) word;
    if (list && size)
        list[0] = 0;
    if (count)
        *count = 0;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_spell_add(gapi_speller *sp, const char *word)
{
    (void) sp;
    (void) word;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status gapi_spell_remove(gapi_speller *sp, const char *word)
{
    (void) sp;
    (void) word;
    return GHAL_ERR_UNSUPPORTED;
}

#endif /* GAPI_HAVE_HUNSPELL */
