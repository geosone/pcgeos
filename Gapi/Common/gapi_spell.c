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
#include "gapi_dict.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef GAPI_HAVE_HUNSPELL
#include <dirent.h>
#include <hunspell.h>
#endif

#define MAX_WORD 256

#ifdef GAPI_HAVE_HUNSPELL

struct gapi_speller {
    Hunhandle *h;
    gapi_dict_enc enc;
};

static char *spellPath;		/* set by gapi_spell_set_path, or NULL */

/* the directories to look in, separated by GAPI_DICT_PATH_SEP (static) */
static const char *SearchPath(void)
{
    static char def[1024];
    const char *env;

    if (spellPath)
        return spellPath;
    def[0] = 0;
    env = getenv("DICPATH");
    if (env && *env)
        snprintf(def, sizeof(def), "%s%c", env, GAPI_DICT_PATH_SEP);
#ifdef __DJGPP__
    return def;
#else
    snprintf(def + strlen(def), sizeof(def) - strlen(def),
             "/usr/share/hunspell:/usr/share/myspell:"
             "/usr/share/myspell/dicts");
    return def;
#endif
}

/* the dictionary's two files, found in the path */
static int FindDict(const char *lang, char *aff, char *dic, size_t size)
{
    const char *p = SearchPath();
    char dir[512];

    while ((p = gapi_dict_next_dir(p, dir, sizeof(dir))) != NULL) {
        if (!gapi_dict_name_fits(dir, lang))
            continue;
        snprintf(aff, size, "%s/%s.aff", dir, lang);
        snprintf(dic, size, "%s/%s.dic", dir, lang);
        if (gapi_dict_file_exists(aff) && gapi_dict_file_exists(dic))
            return 1;
    }
    return 0;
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
    while ((p = gapi_dict_next_dir(p, dir, sizeof(dir))) != NULL) {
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
                !gapi_dict_same_name(e->d_name + len - 4, ".aff"))
                continue;
            memcpy(lang, e->d_name, len - 4);
            lang[len - 4] = 0;
            gapi_dict_name_case(dir, lang);
            if (!gapi_dict_lang_ok(lang))
                continue;
            snprintf(dic, sizeof(dic), "%s/%s.dic", dir, lang);
            if (!gapi_dict_file_exists(dic))
                continue;
            /* the first directory that has it wins */
            for (q = langs; *q; q += strlen(q) + 1)
                if (gapi_dict_same_name(q, lang))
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
    if (!sp)
        return GHAL_ERR_INVAL;
    *sp = NULL;
    if (!gapi_dict_lang_ok(lang))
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
    s->enc = gapi_dict_encoding(Hunspell_get_dic_encoding(s->h));
    if (s->enc == GAPI_ENC_UNKNOWN) {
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
    *correct = gapi_dict_to(sp->enc, word, w, sizeof(w)) &&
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
    if (!gapi_dict_to(sp->enc, word, w, sizeof(w)))
        return GHAL_OK;
    n = Hunspell_suggest(sp->h, &sl, w);
    for (i = 0; i < n; i++) {
        if (!gapi_dict_from(sp->enc, sl[i], u, sizeof(u)) ||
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
    if (!gapi_dict_to(sp->enc, word, w, sizeof(w)))
        return GHAL_ERR_FORMAT;
    return Hunspell_add(sp->h, w) == 0 ? GHAL_OK : GHAL_ERR_HOST;
}

ghal_status gapi_spell_remove(gapi_speller *sp, const char *word)
{
    char w[MAX_WORD];

    if (!sp || !word || !*word)
        return GHAL_ERR_INVAL;
    if (!gapi_dict_to(sp->enc, word, w, sizeof(w)))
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
