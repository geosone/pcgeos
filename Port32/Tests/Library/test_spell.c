/*
 * test_spell.c -- the spell check library (Library/Spell, ICS) on the
 * test's Hunspell dictionaries (../Gapi/spell: gx_UT in UTF-8, gx_LA in
 * ISO8859-1; Haus/S, grün, Straße, Geos), whose directory is the
 * argument:
 *   - ICInit with [text] dictionary = gx_UT, English (the default);
 *   - words right and wrong, the punctuation around them (offsets), a
 *     word without letters, a word twice (SEF_DOUBLE_WORD_ERROR);
 *   - the alternates of a wrong word in its punctuation (ST_CORRECT);
 *   - words with a slash or hyphen checked in parts, a possessive;
 *   - words ignored and no more;
 *   - the user dictionary: a word added, listed, written to
 *     PRIVDATA\DICTS\USERDICT.TXT, removed;
 *   - a second ICBuff on the ISO8859-1 dictionary (grün in Latin-1);
 *   - anagrams and wildcards: none (Hunspell has neither).
 * Without Hunspell in the build ICInit fails (IC_RET_NO_OPEN), which is
 * all that is checked then.
 */
#include "kernelC.h"
#include "ghal.h"
#include "gapi.h"
#include <localize.h>
#include <initfile.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char spell_geode[];
extern const unsigned long spell_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

/* spelllib.goh (a .goh, not for C) */
enum {
    IC_RET_OK = 0x0, IC_RET_ALTERNATE = 0x2, IC_RET_PRE_PROC = 0x4,
    IC_RET_ERR = 0x8, IC_RET_FOUND = 0xa, IC_RET_NOT_FOUND,
    IC_RET_NO_OPEN = 0x10, IC_RET_IGNORED = 0x14
};
enum { ST_VERIFY = 3, ST_CORRECT = 0x64 };
enum { UR_OK = 0, UR_ADD, UR_NFD, UR_FND, UR_CER, UR_WORD_ALREADY_ADDED };
#define SEF_DOUBLE_WORD_ERROR	0x8000
typedef struct {
    word UDLI_numEntries, UDLI_totalSize, UDLI_lastFoundIndex,
	 UDLI_lastFoundPtr;
} UserDictionaryListInfo;

static char top[260], sep = '/';
static GeodeHandle spl;

/* the routines by entry number (spell32.gp) */
#define E(n, t)	((t) ProcGetLibraryEntry(spl, (n)))
#define CheckWord   E(0, word (*)(MemHandle, char *))
#define TextOffsets E(1, void (*)(MemHandle, word *, word *))
#define ErrorFlags  E(2, void (*)(MemHandle, word *, word *))
#define ResetCheck  E(3, void (*)(MemHandle))
#define Init	    E(6, word (*)(MemHandle *))
#define Exit	    E(7, word (*)(MemHandle))
#define Spl	    E(8, word (*)(MemHandle, char *))
#define Alternate   E(9, void (*)(MemHandle, word, char *, char *))
#define Ignore	    E(10, void (*)(MemHandle, char *))
#define AddUser	    E(11, void (*)(MemHandle, char *, word *, word *))
#define DeleteUser  E(12, void (*)(MemHandle, char *, word *, word *))
#define UserList    E(13, MemHandle (*)(MemHandle))
#define UpdateUser  E(14, void (*)(MemHandle))
#define ResetIgnore E(15, void (*)(MemHandle))
#define NumAlts	    E(16, word (*)(MemHandle))
#define SetTask	    E(17, void (*)(MemHandle, word))
#define Wildcards   E(49, word (*)(MemHandle, char *))

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

static word Check(MemHandle b, const char *w)
{
    char buf[80];

    strcpy(buf, w);
    return CheckWord(b, buf);
}

/* grün in GEOS characters */
static char gruen[16], gruenComma[24];

static void Words(MemHandle b)
{
    word first = 9, last = 9, ef = 0, efh = 0;

    CHECK(Check(b, "Haus") == IC_RET_FOUND);
    ResetCheck(b);
    CHECK(Check(b, "(Hauss),") == IC_RET_FOUND);
    TextOffsets(b, &first, &last);
    CHECK(first == 1 && last == 5);
    ResetCheck(b);
    CHECK(Check(b, gruen) == IC_RET_FOUND);
    CHECK(Check(b, "grun") == IC_RET_NOT_FOUND);
    CHECK(Check(b, "1234") == IC_RET_PRE_PROC);
    /* a word twice */
    ResetCheck(b);
    CHECK(Check(b, "Geos") == IC_RET_FOUND);
    CHECK(Check(b, "geos") == IC_RET_NOT_FOUND);
    ErrorFlags(b, &ef, &efh);
    CHECK(ef & SEF_DOUBLE_WORD_ERROR);
    ResetCheck(b);
    CHECK(Check(b, "Geos") == IC_RET_FOUND);
    ErrorFlags(b, &ef, &efh);
    CHECK(!(ef & SEF_DOUBLE_WORD_ERROR));
}

static void Alternates(MemHandle b)
{
    char empty[1] = "", alt[80], src[16];
    word n, i;
    int found = 0;

    ResetCheck(b);
    strcpy(src, "grun,");
    CHECK(CheckWord(b, src) == IC_RET_NOT_FOUND);
    SetTask(b, ST_CORRECT);
    while (Spl(b, empty) == IC_RET_FOUND)
	;
    n = NumAlts(b);
    CHECK(n >= 1);
    for (i = 0; i < n; i++) {
	Alternate(b, i, src, alt);
	found += !strcmp(alt, gruenComma);
    }
    CHECK(found == 1);
    alt[0] = 1;
    Alternate(b, n, src, alt);
    CHECK(alt[0] == 0);
    printf("%u alternates for \"grun\"\n", (unsigned) n);
}

/* right in parts: IC_RET_PRE_PROC (CheckPunctSubWords) */
static void Parts(MemHandle b)
{
    word r;

    ResetCheck(b);
    CHECK(Check(b, "Haus/Geos") == IC_RET_PRE_PROC);
    /* (Hunspell takes words with hyphens itself: FOUND) */
    r = Check(b, "Haus-Geos");
    CHECK(r == IC_RET_PRE_PROC || r == IC_RET_FOUND);
    CHECK(Check(b, "Haus/Gxos") == IC_RET_NOT_FOUND);
    ResetCheck(b);
    CHECK(Check(b, "Geos's") == IC_RET_FOUND);
    CHECK(Check(b, "Gxos's") == IC_RET_NOT_FOUND);
}

static void Ignored(MemHandle b)
{
    char w[] = "Xyzzy";

    ResetCheck(b);
    CHECK(Check(b, "Xyzzy") == IC_RET_NOT_FOUND);
    Ignore(b, w);
    CHECK(Check(b, "Xyzzy.") == IC_RET_IGNORED);
    ResetIgnore(b);
    ResetCheck(b);
    CHECK(Check(b, "Xyzzy") == IC_RET_NOT_FOUND);
}

static void UserDict(MemHandle b)
{
    char w[] = "Ensemble", path[300], line[40];
    word sr = 99, ur = 99;
    MemHandle list;
    FILE *f;

    ResetCheck(b);
    CHECK(Check(b, "Ensemble") == IC_RET_NOT_FOUND);
    AddUser(b, w, &sr, &ur);
    CHECK(sr == IC_RET_OK && ur == UR_ADD);
    AddUser(b, w, &sr, &ur);
    CHECK(sr == IC_RET_OK && ur == UR_WORD_ALREADY_ADDED);
    ResetCheck(b);
    CHECK(Check(b, "Ensemble") == IC_RET_FOUND);
    list = UserList(b);
    CHECK(list != 0);
    if (list) {
	UserDictionaryListInfo *h = MemLock(list);

	CHECK(h->UDLI_numEntries == 1 && h->UDLI_lastFoundIndex == 0 &&
	      h->UDLI_lastFoundPtr == sizeof(*h) &&
	      h->UDLI_totalSize == sizeof(*h) + 9 &&
	      !strcmp((char *) (h + 1), "Ensemble"));
	MemFree(list);
    }
    UpdateUser(b);
    sprintf(path, "%s%cPRIVDATA%cDICTS%cUSERDICT.TXT", top, sep, sep, sep);
    f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f) {
	memset(line, 0, sizeof(line));
	CHECK(fread(line, 1, sizeof(line) - 1, f) == 10);
	CHECK(!strcmp(line, "Ensemble\r\n"));
	fclose(f);
    }
    DeleteUser(b, w, &sr, &ur);
    CHECK(sr == IC_RET_OK && ur == UR_OK);
    DeleteUser(b, w, &sr, &ur);
    CHECK(sr != IC_RET_OK && ur == UR_NFD);
    ResetCheck(b);
    CHECK(Check(b, "Ensemble") == IC_RET_NOT_FOUND);
    list = UserList(b);
    if (list) {
	UserDictionaryListInfo *h = MemLock(list);

	CHECK(h->UDLI_numEntries == 0);
	MemFree(list);
    }
}

int main(int argc, char **argv)
{
    const char *ini = "[text]\r\ndictionary = gx_UT\r\n";
    char *slash, w[8];
    GeodeLoadError e;
    MemHandle b = 0, b2 = 0;
    gapi_speller *t = NULL;
    word r;

    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "GSPTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM/spell.geo", spell_geode, spell_geode_size);
    Put("geos.ini", ini, strlen(ini));
    {
	/* the user dictionary of an earlier run */
	char path[300];

	sprintf(path, "%s%cPRIVDATA%cDICTS%cUSERDICT.TXT", top, sep, sep, sep);
	remove(path);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    (void) gapi_spell_set_path(argc > 1 ? argv[1] : "spell");
    FileSetStandardPath(SP_SYSTEM);
    spl = GeodeUseLibrary("spell.geo", 0, 0, &e);
    CHECK(spl != 0);
    if (!spl) {
	printf("spell.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    sprintf(gruen, "gr%cn",
	    (char) LocalCodePageToGeosChar(0xfc, CODE_PAGE_LATIN_1, 0));
    sprintf(gruenComma, "%s,", gruen);

    r = Init(&b);
    if (gapi_spell_open("gx_UT", &t) == GHAL_ERR_UNSUPPORTED) {
	CHECK(r == IC_RET_NO_OPEN && !b);
	printf("no Hunspell in this build\n");
	GeodeFreeLibrary(spl);
	printf("%s\n", fails ? "FAILED" : "spell: ok");
	return fails != 0;
    }
    if (t)
	gapi_spell_close(t);
    CHECK(r == IC_RET_OK && b);
    if (!b)
	return 1;
    Words(b);
    Alternates(b);
    Parts(b);
    Ignored(b);
    UserDict(b);
    strcpy(w, "Hxus");
    CHECK(Wildcards(b, w) == IC_RET_NOT_FOUND && NumAlts(b) == 0);

    /* a second ICBuff on the ISO8859-1 dictionary */
    InitFileWriteString("text", "dictionary", "gx_LA");
    CHECK(Init(&b2) == IC_RET_OK && b2);
    if (b2) {
	CHECK(Check(b2, gruen) == IC_RET_FOUND);
	sprintf(w, "Stra%ce",
		(char) LocalCodePageToGeosChar(0xdf, CODE_PAGE_LATIN_1, 0));
	CHECK(Check(b2, w) == IC_RET_FOUND);
	CHECK(Check(b2, "grun") == IC_RET_NOT_FOUND);
	CHECK(Exit(b2) == IC_RET_OK);
    }
    CHECK(Exit(b) == IC_RET_OK);
    GeodeFreeLibrary(spl);
    printf("%s\n", fails ? "FAILED" : "spell: ok");
    return fails != 0;
}
