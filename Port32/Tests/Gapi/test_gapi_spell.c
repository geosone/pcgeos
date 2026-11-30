/*
 * test_gapi_spell.c -- gapi_spell (CInclude/gapi.h, Gapi/Common/
 * gapi_spell.c) with the test's own dictionaries in spell/: gx_UT in
 * UTF-8, gx_LA the same in ISO8859-1 (Haus with the suffix s, grün,
 * Straße, Geos).  The directory is the argument.
 *
 * Without Hunspell in the build every call is GHAL_ERR_UNSUPPORTED,
 * which is all that is checked then.
 */
#include "gapi.h"

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static int Correct(gapi_speller *sp, const char *word)
{
    int ok = -1;

    CHECK(gapi_spell_check(sp, word, &ok) == GHAL_OK);
    return ok;
}

/* is want one of the suggestions for word? */
static int Suggested(gapi_speller *sp, const char *word, const char *want,
                     int *count)
{
    char list[512];
    const char *p;

    *count = -1;
    CHECK(gapi_spell_suggest(sp, word, list, sizeof(list), count) ==
          GHAL_OK);
    for (p = list; *p; p += strlen(p) + 1)
        if (!strcmp(p, want))
            return 1;
    return 0;
}

static void Dictionary(const char *lang)
{
    gapi_speller *sp = NULL;
    int n;

    CHECK(gapi_spell_open(lang, &sp) == GHAL_OK && sp);
    if (!sp)
        return;
    CHECK(Correct(sp, "Haus") == 1);
    CHECK(Correct(sp, "Hauss") == 1);		/* the suffix */
    CHECK(Correct(sp, "gr\xc3\xbcn") == 1);	/* grün */
    CHECK(Correct(sp, "Stra\xc3\x9f" "e") == 1);	/* Straße */
    CHECK(Correct(sp, "grun") == 0);
    CHECK(Correct(sp, "gr\xe2\x82\xac" "n") == 0);	/* gr€n */
    CHECK(Suggested(sp, "grun", "gr\xc3\xbcn", &n) && n >= 1);
    printf("%s: %d suggestions for \"grun\"\n", lang, n);
    CHECK(Correct(sp, "Ensemble") == 0);
    CHECK(gapi_spell_add(sp, "Ensemble") == GHAL_OK);
    CHECK(Correct(sp, "Ensemble") == 1);
    CHECK(gapi_spell_remove(sp, "Ensemble") == GHAL_OK);
    CHECK(Correct(sp, "Ensemble") == 0);
    gapi_spell_close(sp);
}

int main(int argc, char **argv)
{
    char langs[256];
    const char *p;
    gapi_speller *sp;
    int count = -1, ut = 0, la = 0;
    ghal_status st;

    st = gapi_spell_set_path(argc > 1 ? argv[1] : "spell");
    if (st == GHAL_ERR_UNSUPPORTED) {
        CHECK(gapi_spell_open("gx_UT", &sp) == GHAL_ERR_UNSUPPORTED &&
              !sp);
        CHECK(gapi_spell_list(langs, sizeof(langs), &count) ==
              GHAL_ERR_UNSUPPORTED && !count);
        printf("no Hunspell in this build\n");
        printf(fails ? "%d FAILED\n" : "all passed\n", fails);
        return fails != 0;
    }
    CHECK(st == GHAL_OK);
    CHECK(gapi_spell_list(langs, sizeof(langs), &count) == GHAL_OK);
    for (p = langs; *p; p += strlen(p) + 1) {
        ut += !strcmp(p, "gx_UT");
        la += !strcmp(p, "gx_LA");
    }
    printf("dictionaries: %d\n", count);
    CHECK(count == 2 && ut == 1 && la == 1);
    CHECK(gapi_spell_list(langs, 4, &count) == GHAL_ERR_NOSPACE &&
          count == 2);
    CHECK(gapi_spell_open("xx_NONE", &sp) == GHAL_ERR_NOTFOUND && !sp);
    CHECK(gapi_spell_open("../gx_UT", &sp) == GHAL_ERR_INVAL && !sp);
    Dictionary("gx_UT");
    Dictionary("gx_LA");
    CHECK(gapi_spell_set_path(NULL) == GHAL_OK);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
