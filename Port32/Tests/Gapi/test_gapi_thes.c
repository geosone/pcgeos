/*
 * test_gapi_thes.c -- gapi_thes (CInclude/gapi.h, Gapi/Common/
 * gapi_thes.c) with the test's own thesauri in thes/: th_gx_UT_v2 in
 * UTF-8, th_gx in ISO8859-1 (the language alone).  The directory is the
 * argument.
 *
 * Without MyThes in the build every call is GHAL_ERR_UNSUPPORTED,
 * which is all that is checked then.
 */
#include "gapi.h"

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

/* the synonyms of a meaning as "a,b,c", with the part of speech first */
static const char *Synonyms(gapi_thesaurus *tp, int meaning)
{
    static char s[256];
    char w[64];
    gapi_thes_pos pos = GAPI_THES_OTHER;
    int n = -1, i;

    s[0] = 0;
    CHECK(gapi_thes_meaning(tp, meaning, &pos, &n) == GHAL_OK);
    snprintf(s, sizeof(s), "%d:", (int) pos);
    for (i = 0; i < n; i++) {
        CHECK(gapi_thes_synonym(tp, meaning, i, w, sizeof(w)) == GHAL_OK);
        snprintf(s + strlen(s), sizeof(s) - strlen(s), "%s%s",
                 i ? "," : "", w);
    }
    return s;
}

static int Meanings(gapi_thesaurus *tp, const char *word)
{
    int n = -1;

    CHECK(gapi_thes_lookup(tp, word, &n) == GHAL_OK);
    return n;
}

int main(int argc, char **argv)
{
    gapi_thesaurus *tp = NULL;
    gapi_thes_pos pos;
    char w[8];
    int n = -1;

    if (argc < 2) {
        printf("usage: test_gapi_thes <thesaurus directory>\n");
        return 2;
    }
    if (gapi_thes_set_path(argv[1]) == GHAL_ERR_UNSUPPORTED) {
        CHECK(gapi_thes_open("gx_UT", &tp) == GHAL_ERR_UNSUPPORTED && !tp);
        CHECK(gapi_thes_lookup(NULL, "a", &n) == GHAL_ERR_UNSUPPORTED &&
              n == 0);
        printf("no MyThes in the build\n");
        printf(fails ? "FAILED\n" : "ok\n");
        return fails ? 1 : 0;
    }
    CHECK(gapi_thes_open("gx_UT", &tp) == GHAL_OK && tp);
    if (tp) {
        /* glücklich: notes after a synonym go, "-" is no part of speech */
        CHECK(Meanings(tp, "gl\xc3\xbc" "cklich") == 2);
        printf("gl\xc3\xbc" "cklich: %s; ", Synonyms(tp, 0));
        printf("%s\n", Synonyms(tp, 1));
        CHECK(!strcmp(Synonyms(tp, 0),
                      "0:froh,heiter,fr\xc3\xb6hlich"));
        CHECK(!strcmp(Synonyms(tp, 1), "4:selig"));
        /* upper case: as it is, else in lower case */
        CHECK(Meanings(tp, "GL\xc3\x9c" "CKLICH") == 2);
        CHECK(Meanings(tp, "Haus") == 1);
        /* (a note before it stays) */
        CHECK(!strcmp(Synonyms(tp, 0),
                      "1:Geb\xc3\xa4ude,(eingeschossiges) Haus,Heim"));
        CHECK(Meanings(tp, "laufen") == 1);
        CHECK(!strcmp(Synonyms(tp, 0), "3:rennen,eilen"));
        CHECK(Meanings(tp, "schnell") == 1);
        CHECK(!strcmp(Synonyms(tp, 0), "2:rasch"));
        CHECK(Meanings(tp, "Geos") == 1);
        CHECK(Meanings(tp, "geos") == 0);	/* not the other way */
        CHECK(Meanings(tp, "Hauses") == 0);
        CHECK(Meanings(tp, "") == 0);
        /* none after a lookup that found nothing */
        CHECK(gapi_thes_meaning(tp, 0, &pos, &n) == GHAL_ERR_INVAL);
        CHECK(Meanings(tp, "laufen") == 1);
        CHECK(gapi_thes_meaning(tp, 1, &pos, &n) == GHAL_ERR_INVAL);
        CHECK(gapi_thes_synonym(tp, 0, 2, w, sizeof(w)) == GHAL_ERR_INVAL);
        CHECK(gapi_thes_synonym(tp, 0, 0, w, 4) == GHAL_ERR_NOMEM);
        gapi_thes_close(tp);
    }
    /* th_gx: in ISO8859-1, the language alone */
    tp = NULL;
    CHECK(gapi_thes_open("gx_LA", &tp) == GHAL_OK && tp);
    if (tp) {
        CHECK(Meanings(tp, "Gr\xc3\x9cN") == 1);	/* GrÜN */
        CHECK(!strcmp(Synonyms(tp, 0), "0:frisch,unreif"));
        CHECK(Meanings(tp, "\xe2\x82\xac") == 0);	/* not in Latin-1 */
        gapi_thes_close(tp);
    }
    tp = NULL;
    CHECK(gapi_thes_open("xx_YY", &tp) == GHAL_ERR_NOTFOUND && !tp);
    CHECK(gapi_thes_open("../gx", &tp) == GHAL_ERR_INVAL && !tp);
    CHECK(gapi_thes_lookup(NULL, "a", &n) == GHAL_ERR_INVAL);
    CHECK(gapi_thes_set_path(NULL) == GHAL_OK);
    printf(fails ? "FAILED\n" : "ok\n");
    return fails ? 1 : 0;
}
