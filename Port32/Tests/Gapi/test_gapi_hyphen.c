/*
 * test_gapi_hyphen.c -- gapi_hyphen (CInclude/gapi.h, Gapi/Common/
 * gapi_hyphen.c) with the test's own patterns in hyphen/: hyph_gx_UT
 * in UTF-8, hyph_gx_LA the same in ISO8859-1, hyph_gx in UTF-8 with a
 * byte order mark (which libhyphen counts in bytes).  The patterns
 * break l-b, n-t, n-n and ü-n.  The directory is the argument.
 *
 * Without libhyphen in the build every call is GHAL_ERR_UNSUPPORTED,
 * which is all that is checked then.
 */
#include "gapi.h"

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

/* the places of word as "3,6,10" */
static const char *Points(gapi_hyphenator *hp, const char *word)
{
    static char s[128];
    uint16_t p[16];
    int n = -1, i;

    s[0] = 0;
    CHECK(gapi_hyphen_points(hp, word, p, 16, &n) == GHAL_OK);
    for (i = 0; i < n; i++)
        snprintf(s + strlen(s), sizeof(s) - strlen(s), "%s%u",
                 i ? "," : "", (unsigned) p[i]);
    return s;
}

static void Patterns(const char *lang)
{
    gapi_hyphenator *hp = NULL;
    uint16_t p[2];
    int n;

    CHECK(gapi_hyphen_open(lang, &hp) == GHAL_OK && hp);
    if (!hp)
        return;
    printf("%s: Silbentrennung %s, ", lang, Points(hp, "Silbentrennung"));
    printf("gr\xc3\xbcner %s\n", Points(hp, "gr\xc3\xbcner"));
    CHECK(!strcmp(Points(hp, "Silbentrennung"), "3,6,10"));
    CHECK(!strcmp(Points(hp, "SILBENTRENNUNG"), "3,6,10"));
    CHECK(!strcmp(Points(hp, "gr\xc3\xbcner"), "3"));	/* grüner */
    CHECK(!strcmp(Points(hp, "GR\xc3\x9cNER"), "3"));	/* GRÜNER */
    CHECK(!strcmp(Points(hp, "\xc3\xbc" "ber\xc3\xbc" "nen"), "5"));
    /* (libhyphen keeps two characters at either end) */
    CHECK(!strcmp(Points(hp, "\xc3\xbc" "ber\xc3\xbc" "n"), ""));
    CHECK(!strcmp(Points(hp, "Haus"), ""));
    CHECK(!strcmp(Points(hp, "nn"), ""));	/* not after the end */
    CHECK(!strcmp(Points(hp, ""), ""));
    /* only as many as fit */
    n = -1;
    CHECK(gapi_hyphen_points(hp, "Silbentrennung", p, 2, &n) == GHAL_OK &&
          n == 2 && p[0] == 3 && p[1] == 6);
    gapi_hyphen_close(hp);
}

int main(int argc, char **argv)
{
    gapi_hyphenator *hp = NULL;
    uint16_t p[4];
    int n = -1;

    if (argc < 2) {
        printf("usage: test_gapi_hyphen <pattern directory>\n");
        return 2;
    }
    if (gapi_hyphen_set_path(argv[1]) == GHAL_ERR_UNSUPPORTED) {
        CHECK(gapi_hyphen_open("gx_UT", &hp) == GHAL_ERR_UNSUPPORTED &&
              !hp);
        CHECK(gapi_hyphen_points(NULL, "a", p, 4, &n) ==
              GHAL_ERR_UNSUPPORTED && n == 0);
        printf("no libhyphen in the build\n");
        printf(fails ? "FAILED\n" : "ok\n");
        return fails ? 1 : 0;
    }
    Patterns("gx_UT");
    Patterns("gx_LA");
    Patterns("gx_BO");		/* hyph_gx.dic, the language alone */
    CHECK(gapi_hyphen_open("xx_YY", &hp) == GHAL_ERR_NOTFOUND && !hp);
    CHECK(gapi_hyphen_open("../gx", &hp) == GHAL_ERR_INVAL && !hp);
    CHECK(gapi_hyphen_points(NULL, "a", p, 4, &n) == GHAL_ERR_INVAL);
    CHECK(gapi_hyphen_set_path(NULL) == GHAL_OK);
    printf(fails ? "FAILED\n" : "ok\n");
    return fails ? 1 : 0;
}
