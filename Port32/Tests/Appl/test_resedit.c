/*
 * test_resedit.c -- ResEdit (Appl/Tools/Localize, resedit.app), started as the
 * UI starts an application: booted with the Motif specific UI on the host
 * video driver, "[ui] execOnStartup = resedit".  The test driver restest
 * (Geode/restest.goc), a process of its own, sends ResEdit's objects what the
 * user would (Port32/ABI.md 13et): File > New with the 16-bit banner.geo and
 * its localization file banner.vm (made by loc) in DOCUMENT/src, the geode
 * built from the translation file as it is (the file written is the original,
 * byte for byte), a string changed and the geode built again (the file
 * differs, it has the new string, the original strings are still there).
 *
 * RESEDIT_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of RESEDIT_SHOT_AT (several separated by commas, "all": every step that
 * has a shot).
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define RE_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(bitmap) X(resedit) X(restest) \
    X(compress)
#define RE_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
RE_EMBEDDED(RE_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char banner16_geo[], banner16_vm[];
extern const unsigned long banner16_geo_size, banner16_vm_size;
/* a 16-bit geode with objects that have keyboard shortcuts (the TEdit of
 * the 16-bit build) and its localization file */
extern const unsigned char scrapbk16_geo[], scrapbk16_vm[];
extern const unsigned long scrapbk16_geo_size, scrapbk16_vm_size;
#define KS_CTRL_ 0x2000
#define KS_SHIFT_ 0x1000

/* as tetest.goc */
typedef struct {
    GeodeHandle	RETS_process;
    word	RETS_attached;
    word	RETS_checks, RETS_fails, RETS_failLine;
    word	RETS_failLines[32];
    word	RETS_vals[16];
    char	RETS_text[6][96];
} RETState;
/* memmem is not in every libc (djgpp has none) */
static unsigned char *FindBytes(unsigned char *h, unsigned long hn, const char *n, unsigned long nn)
{
    unsigned long i;

    for (i = 0; i + nn <= hn; i++)
	if (memcmp(h + i, n, nn) == 0)
	    return h + i;
    return NULL;
}

static int fails;

static void Check(int ok, int line, const char *what)
{
    if (!ok) {
	fails++;
	printf("FAIL line %d: %s\n", line, what);
    }
}
#define CHECK(c) Check(!!(c), __LINE__, #c)

#define WAIT_FOR(cond) \
    do { int n_; for (n_ = 0; n_ < 500 && !(cond); n_++) TimerSleep(1); \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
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

/* the files of an earlier run gone from a directory of the top (the
 * runs share it): the documents, the state files */
static void ClearDir(const char *dirName)
{
    char path[300], name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, dirName);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	if (name[0] == '.')
	    continue;
	snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	(void) ghal_fs_delete(file);
    }
    ghal_fs_closedir(dir);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static int ShotAt(const char *at, int step)
{
    if (!strcmp(at, "all"))
	return 1;
    while (*at) {
	if (atoi(at) == step)
	    return 1;
	while (*at && *at != ',')
	    at++;
	if (*at)
	    at++;
    }
    return 0;
}

static void Shot(int step)
{
    const char *f = getenv("RESEDIT_SHOT"), *at = getenv("RESEDIT_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f || (at && !ShotAt(at, step)))
	return;
    TimerSleep(30);
    snprintf(name, sizeof(name), f, step);
    o = fopen(name, "wb");
    if (!o)
	return;
    fprintf(o, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
	    unsigned long p = ghal_display_read_back(x, y);

	    fputc((int) (p >> 16) & 0xff, o);
	    fputc((int) (p >> 8) & 0xff, o);
	    fputc((int) p & 0xff, o);
	}
    fclose(o);
}

/* a file of the top read back (at most size bytes): its length */
static long Get(const char *rel, unsigned char *buf, size_t size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return -1;
    ghal_fs_read(f, buf, size, &done);
    ghal_fs_close(f);
    return (long) done;
}

/* the file of a path of the top whose names are matched without regard
 * to case (the host keeps the names GEOS gave): its length, 0 if it is
 * not there; the bytes are in buf (at most size) */
static long GetNoCase(const char *rel, unsigned char *buf, size_t size)
{
    char path[400], part[64], name[260];
    const char *p = rel;
    int found;

    snprintf(path, sizeof(path), "%s", top);
    while (*p) {
	ghal_dir *dir;
	ghal_fs_info info;
	size_t n = 0;

	while (*p && *p != '/' && n < sizeof(part) - 1)
	    part[n++] = *p++;
	part[n] = 0;
	if (*p == '/')
	    p++;
	found = 0;
	if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	    return -1;
	while (!found &&
	       ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	    if (!strcasecmp(name, part)) {
		size_t l = strlen(path);

		snprintf(path + l, sizeof(path) - l, "%c%s", sep, name);
		found = 1;
	    }
	}
	ghal_fs_closedir(dir);
	if (!found)
	    return -1;
    }
    {
	ghal_file *f;
	size_t done = 0;

	if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	    return -1;
	ghal_fs_read(f, buf, size, &done);
	ghal_fs_close(f);
	return (long) done;
    }
}

static unsigned char built[16384];

/* ---- the patch file: the kernel's way of applying it (Library/Kernel/
 * Geodes/geodesPatchResource.asm), on the files read back ---- */
static unsigned W(const unsigned char *p) { return p[0] | (p[1] << 8); }

typedef struct {
    const unsigned char *f;
    unsigned n;
    const unsigned char *data, *reloc;
    unsigned size, relocSize;
} GeoRes;

/* (the file starts with the 256 bytes of the GEOS file header) */
static int GeoResource(const unsigned char *file, unsigned id, GeoRes *r)
{
    const unsigned char *f = file + 256;
    unsigned nres = W(f + 8), nimp = W(f + 10), nexp = W(f + 12);
    unsigned long base = 88 + nimp * 14 + nexp * 4, pos;

    if (id >= nres)
	return 0;
    r->size = W(f + base + 2 * id);
    pos = W(f + base + 2 * nres + 4 * id) | ((unsigned long) W(f + base + 2 * nres + 4 * id + 2) << 16);
    r->relocSize = W(f + base + 6 * nres + 2 * id);
    r->data = f + pos;
    r->reloc = f + pos + ((r->size + 15) & ~15u);
    return 1;
}

/* ApplyElements: elements from p for len bytes to the segment of seg bytes */
static int ApplyElements(unsigned char *buf, unsigned seg, const unsigned char *p,
			 unsigned len)
{
    const unsigned char *end = p + len;

    while (p < end) {
	unsigned pos = W(p), flags = W(p + 2), type = flags >> 14, size = flags & 0xfff;

	p += 4;
	if (type == 1) {			/* delete */
	    if (pos + size > seg)
		return 0;
	    memmove(buf + pos, buf + pos + size, seg - pos - size);
	} else {
	    if (type >= 2) {		/* insert */
		if (pos + size > seg)
		    return 0;
		memmove(buf + pos + size, buf + pos, seg - pos - size);
	    }
	    if (pos + size > seg)
		return 0;
	    if (type == 3)
		memset(buf + pos, 0, size);
	    else {
		memcpy(buf + pos, p, size);
		p += size;
	    }
	}
    }
    return p == end;
}

/* VerifyPatch: the patch file banner.P?? of the destination directory
 * applied to the resources of the old geode must give those of the new one */
static void VerifyPatch(const char *what, const unsigned char *oldGeo,
			unsigned long oldLen, const unsigned char *newGeo,
			unsigned long newLen)
{
    static unsigned char patch[200000];
    static unsigned char seg[70000];
    char name[64];
    long pl = 0;
    unsigned i, n, ok = 0, differing = 0, id;
    long ol = (long) oldLen, nl = (long) newLen;

    name[0] = 0;
    for (i = 0; i < 100 && pl <= 0; i++) {
	snprintf(name, sizeof(name), "DOCUMENT/DOCUMENT/src/banner.P%02u", i);
	pl = GetNoCase(name, patch, sizeof(patch));
    }
    printf("%s: patch file %s: %ld bytes (old geode %ld, new %ld)\n", what,
	   name, pl, ol, nl);
    CHECK(ol > 0 && nl > 0 && pl >= 64 && !memcmp(patch, "PATC", 4));
    if (ol <= 0 || nl <= 0 || pl < 64)
	return;
    n = W(patch + 48);
    printf("%s: patch: %u resources, %u new\n", what, n, W(patch + 50));
    for (id = 1; id < W(newGeo + 256 + 8); id++) {
	GeoRes o, nw;

	if (GeoResource(oldGeo, id, &o) && GeoResource(newGeo, id, &nw) &&
	    (o.size != nw.size || memcmp(o.data, nw.data, o.size) ||
	     o.relocSize != nw.relocSize ||
	     memcmp(o.reloc, nw.reloc, o.relocSize)))
	    differing++;
    }
    printf("%s: differing resources of the files: %u\n", what, differing);
    CHECK(n == differing && n > 0);
    for (i = 0; i < n; i++) {
	const unsigned char *e = patch + 64 + 18 * i;
	unsigned pid = W(e), size = W(e + 2), relocSize = W(e + 8);
	unsigned long pos = W(e + 4) | ((unsigned long) W(e + 6) << 16);
	unsigned maxRes = W(e + 12), maxReloc = W(e + 14);
	GeoRes o, nw;
	int good = 0;

	if (pid && GeoResource(oldGeo, pid, &o) && GeoResource(newGeo, pid, &nw) &&
	    maxRes <= sizeof(seg) && maxReloc <= sizeof(seg) &&
	    pos + size + relocSize <= (unsigned long) pl) {
	    memset(seg, 0, sizeof(seg));
	    memcpy(seg, o.data, o.size);
	    good = ApplyElements(seg, maxRes ? maxRes : 1, patch + pos, size) &&
		!memcmp(seg, nw.data, nw.size);
	    memset(seg, 0, sizeof(seg));
	    memcpy(seg, o.reloc, o.relocSize);
	    good = good && ApplyElements(seg, maxReloc ? maxReloc : 1,
					 patch + pos + size, relocSize) &&
		!memcmp(seg, nw.reloc, nw.relocSize);
	}
	printf("  resource %u: %u bytes of patches, %u of relocation patches, "
	       "max %u/%u: %s\n", pid, size, relocSize, maxRes, maxReloc,
	       good ? "makes the new resource" : "WRONG");
	ok += good;
    }
    CHECK(ok == n);
}

/* the objects of a geode have keyboard shortcuts, which the ATF carries:
 * export, change the shortcut of the first object chunk in the ATF, import
 * into a new document, the shortcut (and its text, the translation of an
 * object) is the new one */
static void ObjectChunks(RETState *st, void (*step)(word))
{
    static unsigned char atf[200000], edited[200000];
    unsigned objs, idx, sc, k;
    long len;
    char *p, *s, *eol;
    int i;

    step(54);
    printf("chunk types: %u with a type, %u not editable, %u text, %u moniker, "
	   "%u object, %u other\n", st->RETS_vals[1], st->RETS_vals[3],
	   st->RETS_vals[4], st->RETS_vals[5], st->RETS_vals[6], st->RETS_vals[7]);
    step(55);
    objs = st->RETS_vals[0];
    idx = st->RETS_vals[1];
    sc = st->RETS_vals[2];
    printf("objects: %u object chunks, the first is exportable chunk %u, "
	   "its shortcut 0x%04x\n", objs, idx, sc);
    CHECK(objs > 0);
    if (!objs)
	return;
    step(11);
    len = GetNoCase("DOCUMENT/banner.atf", atf, sizeof(atf) - 1);
    CHECK(len > 100);
    if (len <= 100)
	return;
    atf[len] = 0;
    p = (char *) atf;
    for (k = 0; k <= idx; k++) {
	p = strstr(p, "[chunk     ] ");
	CHECK(p != NULL);
	if (!p)
	    return;
	p += 5;
    }
    s = strstr(p, "[shortcut  ] ");
    CHECK(s != NULL);
    if (!s)
	return;
    eol = strstr(s, "\r\n");
    CHECK(eol != NULL);
    if (!eol)
	return;
    /* Ctrl+Shift+k */
    memcpy(edited, atf, s - (char *) atf);
    k = (unsigned) (s - (char *) atf);
    memcpy(edited + k, "[shortcut  ] CS,k", 17);
    k += 17;
    strcpy((char *) edited + k, eol);
    Put("DOCUMENT/src/banner.atf", edited, strlen((char *) edited));
    step(12);
    for (i = 0; i < 200 && !st->RETS_vals[0]; i++) {
	TimerSleep(5);
	step(13);
    }
    step(14);
    step(15);
    step(16);
    for (i = 0; i < 200 && st->RETS_vals[0] < 2; i++) {
	TimerSleep(5);
	step(17);
    }
    CHECK(st->RETS_vals[0] >= 2 && st->RETS_vals[1] == 0);
    step(56);
    printf("objects imported: %u object chunks, the first one's shortcut "
	   "0x%04x\n", st->RETS_vals[0], st->RETS_vals[2]);
    CHECK(st->RETS_vals[0] == objs);
    CHECK(st->RETS_vals[1] == idx);
    CHECK(st->RETS_vals[2] == (KS_CTRL_ | KS_SHIFT_ | 'k'));
}

static void __attribute__((constructor)) LineBuffered(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = resedit\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"docControlOptions = 0\r\nlaunchOptions = 32768\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = true\r\n"
	"taskBarPosition = 2\r\ntaskBarAutoHide = false\r\n"
	"taskBarMovable = false\r\nbuttonInvertDelay = 6\r\n"
	"activetitlebarcolor = 8\r\nclickSounds = false\r\n"
	"rightClickHelp = true\r\ngadgetRepeatDelay = 18\r\n"
	"scrollArrowSize = 12\r\nhelpbgColor = 254\r\nselectColor = 135\r\n"
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    RETState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    long n, i2;
    size_t k;
    int i;

    int objMode = argc > 1 && !strcmp(argv[1], "objects");

    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "RETOP");
    } else
	strcpy(top, "RETOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    Put("DOCUMENT/src", NULL, 0);
    ClearDir("DOCUMENT/src");
    Put("DOCUMENT/DOCUMENT", NULL, 0);
    Put("DOCUMENT/DOCUMENT/src", NULL, 0);
    ClearDir("DOCUMENT/DOCUMENT/src");
    if (objMode) {
	Put("DOCUMENT/src/scrapbk.geo", scrapbk16_geo, scrapbk16_geo_size);
	Put("DOCUMENT/src/scrapbk.vm", scrapbk16_vm, scrapbk16_vm_size);
    } else {
	Put("DOCUMENT/src/banner.geo", banner16_geo, banner16_geo_size);
	Put("DOCUMENT/src/banner.vm", banner16_vm, banner16_vm_size);
    }
    Put("geos.ini", ini, sizeof(ini) - 1);
#define RE_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    RE_EMBEDDED(RE_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("resedit "));
    app = Find("resedit ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("restest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->RETS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->RETS_vals[i])

    POLL(1, V(0));
    printf("up: primary %u, documents %u\n", V(0), V(1));
    CHECK(V(0));
    Shot(1);

    if (objMode) {
	strcpy(st->RETS_text[5], "scrapbk");
	step(57);
    }
    /* File > New: the dialog asks for the geode */
    step(2);
    printf("top \"%s\", source \"%s\"\n", st->RETS_text[0], st->RETS_text[1]);
    POLL(3, V(0));
    printf("new: dialog %u\n", V(0));
    CHECK(V(0));
    Shot(3);
    step(4);
    printf("path set: error %u\n", V(0));
    POLL(41, V(0));
    printf("selected \"%s\"\n", st->RETS_text[0]);
    CHECK(V(0));
    step(42);
    POLL(5, V(0) && V(1) != 0);
    printf("document: %u, resources %u\n", V(0), V(1));
    CHECK(V(0) && (objMode || V(1) == 9));
    Shot(5);
    if (objMode) {
	ObjectChunks(st, step);
	goto quit;
    }

    /* the geode built from the unchanged translation file */
    step(6);
    printf("built: %u\n", V(0));
    CHECK(V(0));
    n = GetNoCase("DOCUMENT/DOCUMENT/src/banner.geo", built, sizeof(built));
    printf("geode: %ld bytes (the original %lu)\n", n, banner16_geo_size);
    CHECK(n == (long) banner16_geo_size);
    if (n == (long) banner16_geo_size) {
	/* The rebuilt resources are not those of the linker: ResEdit sets
	 * the sizes of the blocks (to whole paragraphs, in the table, the
	 * header of the block and, for objects, ObjLMemBlockHeader) and
	 * the padding between chunks is zero (the linker's is 0xcc); the
	 * long name of the new file is that of its host file.  Nothing
	 * else may differ. */
	size_t other = 0, pad = 0, name = 0;

	for (k = 0; k < (size_t) n; k++) {
	    if (built[k] == banner16_geo[k]) {
		continue;
	    }
	    if (k >= 4 && k < 40) {
		name++;
	    } else if (banner16_geo[k] == 0xcc && built[k] == 0) {
		pad++;
	    } else {
		other++;
	    }
	}
	printf("differences: name %lu, padding %lu, sizes etc. %lu\n",
	       (unsigned long) name, (unsigned long) pad,
	       (unsigned long) other);
	CHECK(other <= 4 * 9);
    }

    /* a string changed */
    step(7);
    printf("changed: %u, built %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    n = GetNoCase("DOCUMENT/DOCUMENT/src/banner.geo", built, sizeof(built));
    printf("geode: %ld bytes\n", n);
    CHECK(n > 0 && memcmp(built, banner16_geo, n < (long) banner16_geo_size ? n : banner16_geo_size) != 0);
    for (i2 = 0, k = 0; i2 + 3 < n; i2++)
	if (built[i2] == 'X' && built[i2 + 1] == 'Q' && built[i2 + 2] == 0)
	    k++;
    printf("the new string is in the geode: %lu times\n", (unsigned long) k);
    CHECK(k == 1);

    /* the word count dialog */
    step(8);
    printf("words: total %u (port %u), different %u (port %u, at least %u)\n", V(0), V(3),
	   V(1), V(2), V(4));

    /* the search through the file, forwards and backwards */
    step(9);
    printf("search \"%s\": %u occurrences, forwards %u hits, %u out of order, "
	   "backwards %u out of order\n", st->RETS_text[0], V(0), V(1), V(2),
	   V(3));

    /* replace all */
    step(10);
    printf("replace all: \"XQ\" before %u, left %u, \"Zed!\" %u\n", V(0), V(1),
	   V(2));

    /* the ASCII translation file */
    /* a translation with a character the DOS code page lacks (GEOS 0xAD) */
    step(51);
    CHECK(V(0));
    step(54);
    printf("object chunks in the file: %u\n", V(0));
    step(11);
    {
	static unsigned char atf[200000];
	unsigned chunks = V(0);
	long len = GetNoCase("DOCUMENT/banner.atf", atf, sizeof(atf) - 1);
	unsigned nChunk = 0, nRes = 0, nEnd = 0, nOrig = 0, nTrans = 0, nMnem = 0,
	    nShort = 0, nLoc = 0, nZed = 0;
	const char *p;

	printf("export: path set %u, %u exportable chunks, file %ld bytes\n",
	       V(1), chunks, len);
	CHECK(len > 100);
	if (len > 0) {
	    atf[len] = 0;
#define COUNT(var, key) \
	    for (p = (const char *) atf; (p = strstr(p, key)) != NULL; p++) var++
	    COUNT(nChunk, "[chunk     ] ");
	    COUNT(nRes, "[resource  ] ");
	    COUNT(nEnd, "[endresrc  ] ");
	    COUNT(nOrig, "[original  ] ");
	    COUNT(nTrans, "[translated] ");
	    COUNT(nMnem, "[mnemonic  ] ");
	    COUNT(nShort, "[shortcut  ] ");
	    COUNT(nLoc, "[localize  ] ");
	    COUNT(nZed, "{Zed!}");
	    printf("atf: %u chunks, %u resources, %u ends, %u original, %u "
		   "translated, %u mnemonic, %u shortcut, %u localize, "
		   "{Zed!} %u\n", nChunk, nRes, nEnd, nOrig, nTrans, nMnem,
		   nShort, nLoc, nZed);
	    CHECK(!strncmp((const char *) atf,
			   "[*********** HEADER ***********]\r\n\r\n"
			   "[source    ] ", 49));
	    CHECK(strstr((const char *) atf,
			 "[************ BODY ************]\r\n\r\n") != NULL);
	    CHECK(nChunk == chunks && nOrig == chunks && nTrans == chunks);
	    CHECK(nMnem == chunks && nShort == chunks && nLoc == chunks);
	    CHECK(nRes == V(2) && nEnd == V(2));
	    CHECK(nZed == 1);
	    /* the one character that is not in the DOS code page: _ in the
	     * file, the string in the list of the unmapped */
	    printf("export unmapped: %u chars, first bytes %02x %02x %02x\n", V(3),
		   (unsigned char) st->RETS_text[0][0], (unsigned char) st->RETS_text[0][1],
		   (unsigned char) st->RETS_text[0][2]);
	    CHECK(strstr((const char *) atf, "{Q_}") != NULL);
	    CHECK(V(3) == 3 && st->RETS_text[0][0] == 'Q' && st->RETS_text[0][2] == '\r' &&
		  (unsigned char) st->RETS_text[0][1] == 0xAD);
	    p = strstr((const char *) atf, "[************ BODY");
	    if (p)
		printf("---- header ----\n%.*s\n", (int) (p - (const char *) atf),
		       atf);
	    p = strstr((const char *) atf, "[chunk     ] ");
	    if (p)
		printf("---- first chunk ----\n%.*s\n", 330, p);
	}
    }

    /* the ASCII translation file changed by hand, imported into a new
     * document */
    {
	static unsigned char edited[200000];
	static unsigned char atfSrc[200000];
	long alen = GetNoCase("DOCUMENT/banner.atf", atfSrc, sizeof(atfSrc) - 1);
	size_t elen = 0;
	char *q;

	CHECK(alen > 100);
	if (alen > 100) {
	    atfSrc[alen] = 0;
	    memcpy(edited, atfSrc, alen + 1);
	    elen = alen;
#define EDIT(from, to) \
	    q = strstr((char *) edited, from); \
	    CHECK(q != NULL); \
	    if (q) { \
		size_t fl = strlen(from), tl = strlen(to); \
		memmove(q + tl, q + fl, strlen(q + fl) + 1); \
		memcpy(q, to, tl); \
		elen = elen + tl - fl; \
	    }
	    EDIT("{Zed!}", "{Top {{x}} !}");
	    EDIT("{Q_}", "{R\xB3}");	/* 0xB3 is not in the GEOS code page */
	    EDIT("[translated] {Edit}\r\n[mnemonic  ] E",
		 "[translated] {Bearbeiten}\r\n[mnemonic  ] B");
	    EDIT("[translated] {Fonts}\r\n[mnemonic  ] n",
		 "[translated] {Schriften}\r\n[mnemonic  ] x");
	    EDIT("[translated] {Styles}\r\n[mnemonic  ] S",
		 "[translated] {Stile}\r\n[mnemonic  ] esc");
	    EDIT("[endresrc  ] Menus",
		 "[chunk     ] NoSuchChunk\r\n[translated] {x}\r\n"
		 "[mnemonic  ] null\t[shortcut  ] ,\r\n\r\n[endresrc  ] Menus");
	    strcat((char *) edited, "[resource  ] NoSuchRes\r\n\r\n"
		   "[endresrc  ] NoSuchRes\r\n");
	    elen = strlen((char *) edited);
	    Put("DOCUMENT/src/banner.atf", edited, elen);
	}
    }
    step(12);
    POLL(13, V(0));
    printf("import dialog: %u\n", V(0));
    CHECK(V(0));
    step(14);
    printf("import path set: error %u\n", V(0));
    step(15);
    printf("import names: ATF %u chars, geode %u chars\n", V(0), V(1));
    CHECK(V(0) && V(1));
    step(16);
    POLL(17, V(0) >= 2);
    printf("imported: documents %u, import flag %u\n", V(0), V(1));
    CHECK(V(0) >= 2 && V(1) == 0);
    step(18);
    printf("imported: topPostfix \"%s\", Edit \"%s\" (mnemonic %u,%u), "
	   "Fonts \"%s\" (%u,%u), Styles \"%s\" (%u,%u)\n",
	   st->RETS_text[0], st->RETS_text[1], V(0), V(1), st->RETS_text[2],
	   V(2), V(3), st->RETS_text[3], V(4), V(5));
    printf("imported: untouched \"%s\"; missing items (%u chars): %s\n",
	   st->RETS_text[4], V(7), st->RETS_text[5]);

    /* the import could not map 0xB3: it is in the unmapped list */
    step(52);
    printf("unmapped by the import: %u chars, first 0x%02x\n", V(0),
	   (unsigned char) st->RETS_text[0][0]);
    CHECK(V(0) == 9 && (unsigned char) st->RETS_text[0][0] == 0xB3 &&
	  st->RETS_text[0][1] == '}' && st->RETS_text[0][8] == '\r');
    Shot(19);
    /* the geode has a new version (a string changed): Update */
    {
	static unsigned char newer[100000];
	unsigned char *q2;

	CHECK(banner16_geo_size < sizeof(newer));
	memcpy(newer, banner16_geo, banner16_geo_size);
	q2 = FindBytes(newer, banner16_geo_size, "Print my banner.", 16);
	CHECK(q2 != NULL);
	if (q2) {
	    q2[14] = 'z';
	    Put("DOCUMENT/src/banner.geo", newer, banner16_geo_size);
	}
    }
    /* one chunk exists in the old version only, and the new geode has one
     * the file does not know: "deleted" and "added" */
    step(53);
    CHECK(V(0));
    step(22);
    step(23);
    printf("update: changed %u, added %u, deleted %u, unmarked %u; "
	   "BannerDonePrint state %u, translation item %u, state %u, "
	   "resources %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7));
    printf("update: original \"%s\", translation \"%s\", topPostfix \"%s\"\n",
	   st->RETS_text[0], st->RETS_text[1], st->RETS_text[2]);
    CHECK(V(0) == 1 && V(1) == 1 && V(2) == 1);
    step(24);
    printf("commit: changed+added+deleted %u, state %u\n", V(0), V(1));
    /* the patch file: the translated geode in the destination directory,
     * the patch that makes it out of the source geode */
    step(25);
    printf("translated geode: %u\n", V(0));
    CHECK(V(0));
    step(26);
    printf("create patch file: %u\n", V(0));
    CHECK(V(0));
    {
	static unsigned char oldGeo[200000], newGeo[200000];
	long ol = GetNoCase("DOCUMENT/src/banner.geo", oldGeo, sizeof(oldGeo));
	long nl = GetNoCase("DOCUMENT/DOCUMENT/src/banner.geo", newGeo, sizeof(newGeo));

	CHECK(ol > 0 && nl > 0);
	VerifyPatch("source geode", oldGeo, ol, newGeo, nl);
	/* the same, from the null geode (made in the destination directory,
	 * where the translated geode was) */
	{
	    static unsigned char nullGeo[200000];
	    long zl;

	    step(27);
	    printf("create null patch file: %u\n", V(0));
	    CHECK(V(0));
	    zl = GetNoCase("DOCUMENT/DOCUMENT/src/banner.geo", nullGeo, sizeof(nullGeo));
	    printf("null geode: %ld bytes\n", zl);
	    CHECK(zl > 0);
	    VerifyPatch("null geode", nullGeo, zl, newGeo, nl);
	}
    }
    /* the print job into a gstring (no printer): the resources of the
     * dialog's list, their chunks with names, the page numbers */
    step(28);
    {
	int tries;

	for (tries = 0; tries < 100; tries++) {
	    step(29);
	    if (V(0) || V(1))
		break;
	    usleep(100000);
	}
	printf("print: done %u, cancelled %u, progress reports %u (\"%s\"), "
	       "texts %u, new pages %u, elements %u\n", V(0), V(1), V(2),
	       st->RETS_text[0], V(3), V(4), V(5));
	printf("print: set fonts %u\n", V(6));
	CHECK(V(0) == 1 && V(1) == 0);
	CHECK(V(2) >= 1 && V(3) >= 10 && V(4) >= 1);
    }
quit:
    step(20);
    Shot(21);
    WAIT_FOR(!Find("resedit "));
    printf("quit: gone %u\n", !Find("resedit "));
    CHECK(!Find("resedit "));

    printf("geode checks: %u, failed %u (first at restest.goc line %u)\n",
	   st->RETS_checks, st->RETS_fails, st->RETS_failLine);
    for (i = 0; i < st->RETS_fails && i < 32; i++)
	printf("  failed: restest.goc line %u\n", st->RETS_failLines[i]);
    CHECK(!st->RETS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("restest "));
    CHECK(!Find("restest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
