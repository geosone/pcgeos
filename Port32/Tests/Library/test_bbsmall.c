/*
 * test_bbsmall.c -- the small Breadbox libraries, called through their
 * entries (ProcGetLibraryEntry, the order of the 32.gp files) in a
 * booted kernel:
 *   - n2txt: NumToText writes a number out in words;
 *   - impdoc: reads "[mimeDoc] fileTypes" from the ini file when it is
 *     attached, MimeDrvInfo returns the list of MIME types and
 *     extensions;
 *   - ps2pdf (runs a DOS batch file: only loaded), arabtool
 *     (a class: only loaded; sbarutil is looked at by app.sbarutil).
 */
#define XLAT		n2txt
#define XLAT_EXTRA_LIB	impdoc
#define XLAT_EXTRA_LIB2	ps2pdf
#define XLAT_EXTRA_LIB3	arabtool
#define XLAT_EXTRA_LIB4	text
#define XLAT_EXTRA_LIB5	styles
#define XLAT_EXTRA_LIB6	ruler
#define XLAT_EXTRA_LIB7	color
#define XLAT_TOP	"BBSMTOP"
#define XLAT_VM		"BBSMALL.VM"
#include "test_xlatbitmap.h"
#include <initfile.h>

typedef struct {
    word m0, m1, m2, m3, exp;
} Float80;

/* v (>= 0) as the 10 byte number of GEOS */
static Float80 F80(double v)
{
    Float80 f;
    int e;
    double fr;
    unsigned long long m;

    memset(&f, 0, sizeof(f));
    if (v == 0)
	return f;
    fr = __builtin_frexp(v, &e);			/* 0.5 <= fr < 1 */
    m = (unsigned long long) __builtin_ldexp(fr, 64);
    f.m0 = (word) m;
    f.m1 = (word) (m >> 16);
    f.m2 = (word) (m >> 32);
    f.m3 = (word) (m >> 48);
    f.exp = (word) (e - 1 + 16383);
    return f;
}

/* haystack contains needle, any case (strcasestr is not on every host) */
static int Has(const char *h, const char *n)
{
    size_t l = strlen(n), i, j;

    for (i = 0; h[i]; i++) {
	for (j = 0; j < l && h[i + j]; j++)
	    if ((h[i + j] | 0x20) != (n[j] | 0x20))
		break;
	if (j == l)
	    return 1;
    }
    return 0;
}

static GeodeHandle Use(const char *name)
{
    GeodeLoadError e;
    GeodeHandle lib;

    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary(name, 0, 0, &e);
    FileSetStandardPath(SP_TOP);
    CHECK(lib != 0);
    return lib;
}

static void TestN2Txt(void)
{
    GeodeHandle lib = Use("n2txt.geo");
    void (_pascal *num)(Float80, char *);
    char buf[200];
    static const struct { double v; const char *has; } t[] = {
	{ 5, "five" }, { 12, "twelve" }, { 123.45, "hundred" },
	{ 1000, "thousand" }
    };
    int i;

    if (!lib)
	return;
    num = ProcGetLibraryEntry(lib, 0);
    CHECK(num != 0);
    for (i = 0; num && i < 4; i++) {
	buf[0] = 0;
	num(F80(t[i].v), buf);
	printf("%g -> \"%s\"\n", t[i].v, buf);
	CHECK(strlen(buf) > 0 && Has(buf, t[i].has));
    }
    GeodeFreeLibrary(lib);
}

static void TestImpDoc(void)
{
    GeodeHandle lib;
    char *(_pascal *info)(char *);
    char buf[512], *p;
    int n = 0;

    InitFileWriteStringSection("mimeDoc", "fileTypes",
			"application/x-test tst GEOS,16431");
    lib = Use("impdoc.geo");
    if (!lib)
	return;
    info = ProcGetLibraryEntry(lib, 1);
    CHECK(info != 0 && ProcGetLibraryEntry(lib, 0) != 0 &&
	  ProcGetLibraryEntry(lib, 2) != 0);
    if (info) {
	memset(buf, 0xff, sizeof(buf));
	p = info(buf);
	CHECK(p != 0);
	if (p) {
	    printf("mime list: \"%s\" \"%s\"\n", p, p + strlen(p) + 1);
	    CHECK(strcmp(p, "application/x-test") == 0);
	    p += strlen(p) + 1;
	    CHECK(strcmp(p, "tst") == 0);
	    p += strlen(p) + 1;
	    CHECK(*p == 0);
	    n++;
	}
    }
    CHECK(n == 1);
    GeodeFreeLibrary(lib);
}

int main(int argc, char **argv)
{
    GeodeHandle lib;

    (void) argc;
    if (XlatBoot(argv))
	return 1;
    TestN2Txt();
    TestImpDoc();
    /* only loaded: ps2pdf (one entry), arabtool and sbarutil (classes) */
    lib = Use("ps2pdf.geo");
    if (lib) {
	CHECK(ProcGetLibraryEntry(lib, 0) != 0);
	GeodeFreeLibrary(lib);
    }
    lib = Use("arabtool.geo");
    if (lib)
	GeodeFreeLibrary(lib);
    return XlatDone();
}
