/*
 * test_spell.c -- the spell check library (Library/Spell) on its engine,
 * OpenSpellGEOS, with the product's German data (DE_DE.DCT, .HYP, .THS)
 * and English dictionary (EN_US.DCT), copied from the directory of the
 * argument into USERDATA\DICTS:
 *   - ICInit with [text] dictionary = DE_DE.DCT, English (the default);
 *   - words right and wrong, the punctuation around them (offsets), a
 *     word without letters, a word twice (SEF_DOUBLE_WORD_ERROR);
 *   - the alternates of a wrong word in its punctuation (ST_CORRECT);
 *   - words with a slash or hyphen checked in parts, a possessive;
 *   - words ignored and no more;
 *   - the user dictionary: a word added, listed, on disk at once
 *     (USERDATA\DICTS\OPENUSER.USR), removed;
 *   - a second ICBuff on the English dictionary;
 *   - wildcards: none (the engine has none);
 *   - the thesaurus of a language without one: ET_FILE_OPEN_ERROR;
 *   - Hyphenate (IH): Kin-der-gar-ten, Fens-ter;
 *   - the thesaurus (ET), ThesaurusGetMeanings and ThesaurusGetSynonyms:
 *     Auto, haus;
 *   - the spell check of a text object (Library/Text, tssMethodSpell) in
 *     the process geode textobj (steps 55 to 59): an unknown word in
 *     punctuation, a word twice, the end of the text, a selection of one
 *     word; the replies to a stand-in for the SpellControl; then its
 *     automatic hyphenation (step 60).
 */
#include "kernelC.h"
#include "ghal.h"
#include <localize.h>
#include <initfile.h>
#include <chunkarr.h>
#include <lmem.h>
#include <Internal/videoDr.h>
#include <driver.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char spell_geode[], ui_geode[], text_geode[],
			   styles_geode[], ruler_geode[], color_geode[],
			   textobj_geode[], berkeley_fnt[], vidmem_geode[];
extern const unsigned long spell_geode_size, ui_geode_size, text_geode_size,
			   styles_geode_size, ruler_geode_size,
			   color_geode_size, textobj_geode_size,
			   berkeley_fnt_size, vidmem_geode_size;

/* as textobj.goc's TOSpell (its entry 2) and TOState's start (entry 0) */
typedef struct {
    word	TOS_spellUnknown, TOS_spellDone, TOS_spellResult;
    dword	TOS_spellChars;
    char	TOS_spellWord[32];
    dword	TOS_spellSel[2];
    word	TOS_hyphLines, TOS_hyphBad, TOS_hyphSeen, TOS_hyphSecond;
} TOSpell;
typedef struct {
    GeodeHandle	TOS_process;
    word	TOS_attached;
    word	TOS_checks, TOS_fails, TOS_failLine;
} TOStateStart;

#define GEODE	0x2340

#define WAIT_FOR(cond) \
    do { int n_; for (n_ = 0; n_ < 500 && !(cond); n_++) TimerSleep(1); \
    } while (0)

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

/* spelllib.goh (a .goh, not for C) */
enum {
    IC_RET_OK = 0x0, IC_RET_ALTERNATE = 0x2, IC_RET_INVALID,
    IC_RET_PRE_PROC,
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
typedef struct {
    MemHandle	MRP_meaningsBlock;
    ChunkHandle	MRP_meaningsChunk;
    ChunkHandle	MRP_grammarsChunk;
} MeaningsRetParams;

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
/* (SpellResult and UserResult are enums: int) */
#define AddUser	    E(11, void (*)(MemHandle, char *, int *, int *))
#define DeleteUser  E(12, void (*)(MemHandle, char *, int *, int *))
#define UserList    E(13, MemHandle (*)(MemHandle))
#define UpdateUser  E(14, void (*)(MemHandle))
#define ResetIgnore E(15, void (*)(MemHandle))
#define NumAlts	    E(16, word (*)(MemHandle))
#define SetTask	    E(17, void (*)(MemHandle, word))
#define Hyphenate   E(19, MemHandle (*)(char *, word))
#define GetMeanings E(24, word (*)(char *, MeaningsRetParams *))
#define GetSynonyms E(25, word (*)(char *, word, optr *))
#define Wildcards   E(49, word (*)(MemHandle, char *))

/* the data file name of the directory dir into USERDATA\DICTS */
static void CopyDict(const char *dir, const char *name)
{
    static char buf[32768];
    char src[300], dst[300];
    ghal_file *in = NULL, *out = NULL;
    size_t n = 0, done = 0;

    sprintf(src, "%s%c%s", dir, sep, name);
    sprintf(dst, "%s%cUSERDATA%cDICTS%c%s", top, sep, sep, sep, name);
    CHECK(ghal_fs_open(src, GHAL_FS_READ, &in) == GHAL_OK);
    CHECK(ghal_fs_open(dst, GHAL_FS_WRITE | GHAL_FS_CREATE |
			    GHAL_FS_TRUNCATE, &out) == GHAL_OK);
    if (!in || !out) {
	printf("%s: not copied\n", src);
	return;
    }
    while (ghal_fs_read(in, buf, sizeof(buf), &n) == GHAL_OK && n) {
	ghal_fs_write(out, buf, n, &done);
	CHECK(done == n);
    }
    ghal_fs_close(in);
    ghal_fs_close(out);
}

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
static char gruen[16];

static void Words(MemHandle b)
{
    word first = 9, last = 9, ef = 0, efh = 0;

    CHECK(Check(b, "Haus") == IC_RET_FOUND);
    ResetCheck(b);
    CHECK(Check(b, "(Hauses),") == IC_RET_FOUND);
    TextOffsets(b, &first, &last);
    CHECK(first == 1 && last == 6);
    ResetCheck(b);
    CHECK(Check(b, gruen) == IC_RET_FOUND);
    CHECK(Check(b, "grun") == IC_RET_NOT_FOUND);
    CHECK(Check(b, "1234") == IC_RET_PRE_PROC);
    /* a word twice (the second found, with SEF_DOUBLE_WORD_ERROR) */
    ResetCheck(b);
    CHECK(Check(b, "und") == IC_RET_FOUND);
    CHECK(Check(b, "und") == IC_RET_FOUND);
    ErrorFlags(b, &ef, &efh);
    CHECK(ef & SEF_DOUBLE_WORD_ERROR);
    ResetCheck(b);
    CHECK(Check(b, "und") == IC_RET_FOUND);
    ErrorFlags(b, &ef, &efh);
    CHECK(!(ef & SEF_DOUBLE_WORD_ERROR));
}

static void Alternates(MemHandle b)
{
    char empty[1] = "", alt[80], src[16];
    word n, i;
    int found = 0;

    ResetCheck(b);
    strcpy(src, "Hxus,");
    CHECK(CheckWord(b, src) == IC_RET_NOT_FOUND);
    SetTask(b, ST_CORRECT);
    while (Spl(b, empty) == IC_RET_FOUND)
	;
    n = NumAlts(b);
    CHECK(n >= 1);
    for (i = 0; i < n; i++) {
	Alternate(b, i, src, alt);
	found += !strcmp(alt, "Haus");
	if (!i)
	    CHECK(!strcmp(alt, "Haus"));	/* the best first */
    }
    CHECK(found == 1);
    alt[0] = 1;
    Alternate(b, n, src, alt);
    CHECK(alt[0] == 0);
    printf("%u alternates for \"Hxus\"\n", (unsigned) n);
}

/* right in parts: IC_RET_PRE_PROC (CheckPunctSubWords) */
static void Parts(MemHandle b)
{
    ResetCheck(b);
    CHECK(Check(b, "Haus/Geos") == IC_RET_PRE_PROC);
    CHECK(Check(b, "Haus-Geos") == IC_RET_PRE_PROC);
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
    char w[] = "Geoworks", path[300], line[40];
    int sr = 99, ur = 99;
    MemHandle list;
    FILE *f;

    ResetCheck(b);
    CHECK(Check(b, "Geoworks") == IC_RET_NOT_FOUND);
    AddUser(b, w, &sr, &ur);
    CHECK(sr == IC_RET_OK && ur == UR_ADD);
    /* (there already: IC_RET_ERR, as the engine has it) */
    AddUser(b, w, &sr, &ur);
    CHECK(sr == IC_RET_ERR && ur == UR_WORD_ALREADY_ADDED);
    ResetCheck(b);
    CHECK(Check(b, "Geoworks") == IC_RET_FOUND);
    list = UserList(b);
    CHECK(list != 0);
    if (list) {
	UserDictionaryListInfo *h = MemLock(list);

	CHECK(h->UDLI_numEntries == 1 && h->UDLI_lastFoundIndex == 0 &&
	      h->UDLI_lastFoundPtr == sizeof(*h) &&
	      h->UDLI_totalSize == sizeof(*h) + 9 &&
	      !strcmp((char *) (h + 1), "Geoworks"));
	MemFree(list);
    }
    /* on disk at once: "OSU1", the bytes of the words, their number,
     * the words */
    UpdateUser(b);
    sprintf(path, "%s%cUSERDATA%cDICTS%cOPENUSER.USR", top, sep, sep, sep);
    f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f) {
	memset(line, 0, sizeof(line));
	CHECK(fread(line, 1, sizeof(line) - 1, f) == 17);
	CHECK(!memcmp(line, "OSU1\x09\x00\x01\x00Geoworks\0", 17));
	fclose(f);
    }
    DeleteUser(b, w, &sr, &ur);
    CHECK(sr == IC_RET_OK && ur == UR_OK);
    DeleteUser(b, w, &sr, &ur);
    CHECK(sr != IC_RET_OK && ur == UR_NFD);
    ResetCheck(b);
    CHECK(Check(b, "Geoworks") == IC_RET_NOT_FOUND);
    list = UserList(b);
    if (list) {
	UserDictionaryListInfo *h = MemLock(list);

	CHECK(h->UDLI_numEntries == 0);
	MemFree(list);
    }
}

/* vTextC.def */
typedef struct {
    word	HP_wordLen;
    byte	HP_array[1];
} HyphenationPoints;


/* Hyphenate's points of s as "3,6,10" (its word length in *len); NULL
 * for no block */
static const char *Points(const char *s, word shortest, word *len)
{
    static char out[64];
    char w[80];
    MemHandle mh;
    HyphenationPoints *hp;
    int i;

    strcpy(w, s);
    mh = Hyphenate(w, shortest);
    if (!mh)
	return NULL;
    hp = MemLock(mh);
    *len = hp->HP_wordLen;
    out[0] = 0;
    for (i = 0; hp->HP_array[i]; i++)
	sprintf(out + strlen(out), "%s%u", i ? "," : "", hp->HP_array[i]);
    MemFree(mh);
    return out;
}

/* Hyphenate (IH) with DE_DE.HYP (a list of words with their points):
 * the first word of the string, not one shorter than asked (3 at least) */
static void Hyphenation(void)
{
    const char *p;
    word len = 0;

    p = Points("Kindergarten", 0, &len);
    printf("hyphenation: Kindergarten %s\n", p ? p : "(none)");
    CHECK(p && !strcmp(p, "3,6,9") && len == 12);	/* Kin-der-gar-ten */
    p = Points("Kindergarten, und", 5, &len);
    CHECK(p && !strcmp(p, "3,6,9") && len == 12);
    p = Points("Fenster", 0, &len);
    CHECK(p && !strcmp(p, "4") && len == 7);		/* Fens-ter */
    p = Points("Haus", 0, &len);
    CHECK(p && !*p && len == 4);
    CHECK(Points("Haus", 5, &len) == NULL);	/* too short */
    CHECK(Points("nn", 0, &len) == NULL);		/* shorter than 3 */
}

/* the spell check of a text object: textobj's steps 55 to 59 */
static void TextSpellCheck(void)
{
    GeodeHandle app;
    GeodeLoadError e;
    TOSpell *st;
    TOStateStart *ts;
    void (*step)(word);
    word n;

    FileSetStandardPath(SP_TOP);
    app = GeodeLoad("textobj", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("textobj: GeodeLoadError %d\n", (int) e);
	return;
    }
    ts = ProcGetLibraryEntry(app, 0);
    st = ProcGetLibraryEntry(app, 2);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(ts->TOS_attached);
    /* the first unknown word: in parentheses, only it selected */
    step(55);
    WAIT_FOR(st->TOS_spellUnknown == 1);
    CHECK(st->TOS_spellUnknown == 1 && !strcmp(st->TOS_spellWord, "Gxos"));
    CHECK(st->TOS_spellSel[0] == 6 && st->TOS_spellSel[1] == 10);
    /* on from there: a word twice, both selected */
    step(56);
    WAIT_FOR(st->TOS_spellUnknown == 2);
    CHECK(st->TOS_spellUnknown == 2 &&
	  !strcmp(st->TOS_spellWord, "Geos Geos."));
    CHECK(st->TOS_spellSel[0] == 13 && st->TOS_spellSel[1] == 23);
    /* the rest: right (the period reset the double word check) */
    step(57);
    WAIT_FOR(st->TOS_spellDone == 1);
    CHECK(st->TOS_spellDone == 1 && st->TOS_spellUnknown == 2 &&
	  st->TOS_spellResult == 2);		/* SCR_DOCUMENT_CHECKED */
    /* the selection only: one word */
    step(58);
    WAIT_FOR(st->TOS_spellDone == 2);
    CHECK(st->TOS_spellDone == 2 && st->TOS_spellUnknown == 2 &&
	  st->TOS_spellResult == 0);		/* SCR_ONE_WORD_CHECKED */
    step(59);
    /* the automatic hyphenation of a text object */
    step(60);
    printf("text hyphenation: %u widths hyphenated (%u wrong, points "
	   "seen %#x, %u with a second line hyphenated)\n",
	   (unsigned) st->TOS_hyphLines, (unsigned) st->TOS_hyphBad,
	   (unsigned) st->TOS_hyphSeen, (unsigned) st->TOS_hyphSecond);
    CHECK(st->TOS_hyphLines && !st->TOS_hyphBad && st->TOS_hyphSeen == 7);
    n = ts->TOS_fails;
    if (n)
	printf("textobj: %u checks failed, first at line %u\n",
	       (unsigned) n, (unsigned) ts->TOS_failLine);
    CHECK(!n);
    printf("text spell check: \"%s\" last, %u unknown, %u done\n",
	   st->TOS_spellWord, (unsigned) st->TOS_spellUnknown,
	   (unsigned) st->TOS_spellDone);
}

/* GEOS text of Latin-1 */
static void Geos(char *s)
{
    for (; *s; s++)
	if ((byte) *s >= 0x80)
	    *s = (char) LocalCodePageToGeosChar((byte) *s, CODE_PAGE_LATIN_1,
						0);
}

/* element i of a chunk array is s (Latin-1) */
static Boolean Element(optr a, word i, const char *s)
{
    char g[64];
    word size = 0;
    const char *e;

    strncpy(g, s, sizeof(g) - 1);
    g[sizeof(g) - 1] = 0;
    Geos(g);
    e = ChunkArrayElementToPtr(a, i, &size);
    if (size != strlen(g) + 1 || memcmp(e, g, size)) {
	printf("element %u: \"%.*s\", not \"%s\"\n", (unsigned) i,
	       (int) size, e, s);
	return FALSE;
    }
    return TRUE;
}

/* the thesaurus (ET) with DE_DE.THS: a meaning's text is its label
 * (et's "Sense: " taken off), its part of speech 4 (the data tell
 * none) */
static void Thesaurus(void)
{
    char w[16];
    MeaningsRetParams r;
    optr syn = 0;
    word *g;

    strcpy(w, "Auto");
    memset(&r, 0, sizeof(r));
    CHECK(GetMeanings(w, &r) == 1 && r.MRP_meaningsBlock);
    if (r.MRP_meaningsBlock) {
	optr a = ConstructOptr(r.MRP_meaningsBlock, r.MRP_meaningsChunk);

	MemLock(r.MRP_meaningsBlock);
	CHECK(ChunkArrayGetCount(a) == 1);
	CHECK(Element(a, 0, "Automobil / Auto / Kraftwagen"));
	g = LMemDerefHandles(r.MRP_meaningsBlock, r.MRP_grammarsChunk);
	CHECK(g[0] == 4);
	MemFree(r.MRP_meaningsBlock);
    }
    CHECK(GetSynonyms(w, 1, &syn) == 2 && syn);
    if (syn) {
	MemLock(OptrToHandle(syn));
	CHECK(ChunkArrayGetCount(syn) == 2);
	CHECK(Element(syn, 0, "Automobil") && Element(syn, 1, "Kraftwagen"));
	MemFree(OptrToHandle(syn));
    }
    /* no second meaning: none */
    syn = 0;
    CHECK(GetSynonyms(w, 2, &syn) == 0);
    if (syn)
	MemFree(OptrToHandle(syn));
    /* in lower case, two meanings */
    memset(&r, 0, sizeof(r));
    CHECK(GetMeanings("haus", &r) == 2 && r.MRP_meaningsBlock);
    if (r.MRP_meaningsBlock) {
	optr a = ConstructOptr(r.MRP_meaningsBlock, r.MRP_meaningsChunk);

	MemLock(r.MRP_meaningsBlock);
	CHECK(Element(a, 0, "Geb\xe4ude / Haus") &&
	      Element(a, 1, "Haus / Geb\xe4ude"));
	MemFree(r.MRP_meaningsBlock);
    }
    /* not there: no meanings, an empty block */
    memset(&r, 0, sizeof(r));
    CHECK(GetMeanings("Hauses", &r) == 0 && r.MRP_meaningsBlock);
    if (r.MRP_meaningsBlock) {
	MemLock(r.MRP_meaningsBlock);
	CHECK(ChunkArrayGetCount(ConstructOptr(r.MRP_meaningsBlock,
					       r.MRP_meaningsChunk)) == 0);
	MemFree(r.MRP_meaningsBlock);
    }
    printf("thesaurus: %s\n", fails ? "failed" : "ok");
}

int main(int argc, char **argv)
{
    const char *ini = "[text]\r\ndictionary = DE_DE.DCT\r\n";
    static const char *const dicts[] = {
	"DE_DE.DCT", "DE_DE.HYP", "DE_DE.THS", "EN_US.DCT"
    };
    const char *dir = argc > 1 ? argv[1] : "dicts";
    int i;
    char *slash, w[8];
    GeodeLoadError e;
    MemHandle b = 0, b2 = 0;
    word r;
    MeaningsRetParams mr;
    optr syn;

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
    {
        char clip[300];

        /* no clipboard file of an earlier run: the runs share the
         * top, and what one leaves in it must not reach the next */
        snprintf(clip, sizeof(clip), "%s%cPRIVDATA%cClipboard", top, sep,
                 sep);
        (void) ghal_fs_delete(clip);
    }
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/DICTS", NULL, 0);
    for (i = 0; i < (int) (sizeof(dicts) / sizeof(dicts[0])); i++)
	CopyDict(dir, dicts[i]);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/spell.geo", spell_geode, spell_geode_size);
    Put("geos.ini", ini, strlen(ini));
    {
	/* the user dictionary of an earlier run */
	static const char *const user[] = { "USR", "BAK", "TMP" };
	char path[300];

	for (i = 0; i < 3; i++) {
	    sprintf(path, "%s%cUSERDATA%cDICTS%cOPENUSER.%s", top, sep, sep,
		    sep, user[i]);
	    (void) ghal_fs_delete(path);
	}
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    kernelCurrentGeode = GEODE;
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("ruler", ruler_geode, ruler_geode_size);
    GeodeRegisterImage("color", color_geode, color_geode_size);
    GeodeRegisterImage("styles", styles_geode, styles_geode_size);
    GeodeRegisterImage("text", text_geode, text_geode_size);
    GeodeRegisterImage("textobj", textobj_geode, textobj_geode_size);
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    {
	GeodeHandle mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
					  VIDEO_PROTO_MINOR, &e);

	CHECK(mdrv != 0);
	GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    }
    FileSetStandardPath(SP_SYSTEM);
    spl = GeodeUseLibrary("spell.geo", 0, 0, &e);
    CHECK(spl != 0);
    if (!spl) {
	printf("spell.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    sprintf(gruen, "gr%cn",
	    (char) LocalCodePageToGeosChar(0xfc, CODE_PAGE_LATIN_1, 0));

    r = Init(&b);
    CHECK(r == IC_RET_OK && b);
    if (!b)
	return 1;
    Words(b);
    Alternates(b);
    Parts(b);
    Ignored(b);
    UserDict(b);
    strcpy(w, "Hxus");
    /* (the engine has no wildcards: IC_RET_INVALID) */
    CHECK(Wildcards(b, w) == IC_RET_INVALID && NumAlts(b) == 0);

    /* a second ICBuff on the English dictionary (the first keeps the
     * German one) */
    InitFileWriteString("text", "dictionary", "EN_US.DCT");
    CHECK(Init(&b2) == IC_RET_OK && b2);
    if (b2) {
	CHECK(Check(b2, "house") == IC_RET_FOUND);
	CHECK(Check(b2, gruen) == IC_RET_NOT_FOUND);
	ResetCheck(b);
	CHECK(Check(b, gruen) == IC_RET_FOUND);
	CHECK(Exit(b2) == IC_RET_OK);
    }
    CHECK(Exit(b) == IC_RET_OK);
    /* no thesaurus of the language (EN_US.THS is not there):
     * ET_FILE_OPEN_ERROR, no block; the thesaurus not opened, so the
     * next call tries again */
    mr.MRP_meaningsBlock = 1;
    CHECK(GetMeanings("house", &mr) == (word) -2 && !mr.MRP_meaningsBlock);
    syn = 1;
    CHECK(GetSynonyms("house", 1, &syn) == (word) -2 && !syn);
    InitFileWriteString("text", "dictionary", "DE_DE.DCT");
    Hyphenation();
    Thesaurus();
    TextSpellCheck();
    GeodeFreeLibrary(spl);
    printf("%s\n", fails ? "FAILED" : "spell: ok");
    return fails != 0;
}
