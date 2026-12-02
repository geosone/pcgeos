/*
 * test_ui_token.c -- the token database of the UI library
 * (Library/User/Token) through the library uitoken (Geode/uitoken.goc).
 *
 * With a token database of DOS16 GEOS as argument (not on dos32: the
 * files stay inside the DOS machine) it is copied in as the local file
 * ("Token Database" in PRIVDATA) for step 1, and the monikers the
 * library converted are compared with the file's bytes: the layout of
 * DOS16 GEOS (no pad byte after VM_type) against the C one.  Step 2 makes
 * a new file, which is read here afterwards: its protocol, the map item
 * of 24-byte TokenEntry structures, a moniker list of 6-byte entries, a
 * text moniker.  Step 3 removes the last token.
 */
#include "kernelC.h"
#include "ghal.h"
#include <dbase.h>
#include <vm.h>
#include <win.h>
/* (visC.goh, which a C file cannot include) */
typedef word VisMonikerSearchFlags;
#include <token.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ui_geode[], uitoken_geode[];
extern const unsigned long ui_geode_size, uitoken_geode_size;

#define UT_MK_SIZE	2048

/* as uitoken.goc */
typedef struct {
    word		UTS_checks, UTS_fails, UTS_failLine;
    word		UTS_failLines[8];
    word		UTS_count;
    GeodeToken		UTS_tok;
    TokenMonikerInfo	UTS_tmi[2];
    word		UTS_size[2];
    byte		UTS_mk[2][UT_MK_SIZE];
} UTState;

/* the C layout of VisMoniker (visC.goh): VM_type, a pad byte, VM_width;
 * then the text's mnemonic and a pad byte, or the gstring's height */
#define C_WIDTH		2
#define C_MNEMONIC	4
#define C_TEXT		6
#define C_HEIGHT	4
#define C_GSTRING	6
#define VMT_GSTRING	0x40

static int fails;

static void Check(int ok, int line, const char *what)
{
    if (!ok) {
	fails++;
	printf("FAIL line %d: %s\n", line, what);
    }
}
#define CHECK(c) Check(!!(c), __LINE__, #c)

#define GEODE	0x2350

static const char tokenDBName[] = "Token Database";

/* a moniker of the file the same as the library's copy in C */
static int SameMoniker(const byte *f, word fsize, const byte *c, word csize)
{
    if (f[0] & VMT_GSTRING)
	return csize == fsize + 1 && c[0] == f[0] &&
	       !memcmp(c + C_WIDTH, f + 1, 2) &&
	       !memcmp(c + C_HEIGHT, f + 3, 2) &&
	       !memcmp(c + C_GSTRING, f + 5, fsize - 5);
    return csize == fsize + 2 && c[0] == f[0] &&
	   !memcmp(c + C_WIDTH, f + 1, 2) && c[C_MNEMONIC] == f[3] &&
	   !memcmp(c + C_TEXT, f + 4, fsize - 4);
}

/* the DOS16 file in as "Token Database" (its VM part; the protocol of
 * its header) */
static int CopyIn(const char *path)
{
    static byte img[400000];
    FILE *fp = fopen(path, "rb");
    dword len = fp ? (dword) fread(img, 1, sizeof(img), fp) : 0;
    FileHandle fh;
    ProtocolNumber pn = { 2, 0 };
    GeosFileType type = GFT_VM;

    if (fp)
	fclose(fp);
    CHECK(len > 256 && len < sizeof(img) && img[0] == 0xc7);
    if (len <= 256 || len >= sizeof(img))
	return 0;
    fh = FileCreate(tokenDBName, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW, 0);
    CHECK(fh != 0);
    if (!fh)
	return 0;
    {
	dword off;

	/* (FileWrite takes at most a word of bytes) */
	for (off = 256; off < len; off += 0x8000)
	    FileWrite(fh, img + off,
		      (word) (len - off < 0x8000 ? len - off : 0x8000), FALSE);
    }
    (void) FileSetHandleExtAttributes(fh, FEA_PROTOCOL, &pn, sizeof(pn));
    (void) FileSetHandleExtAttributes(fh, FEA_FILE_TYPE, &type,
				      sizeof(type));
    FileClose(fh, FALSE);
    return 1;
}

static word GetW(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

int main(int argc, char **argv)
{
    char top[300], *slash;
    GeodeHandle lib;
    UTState *st;
    void (*step)(word);
    int dos16 = 0, k;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    kernelCurrentGeode = GEODE;
    KernelThreadInit(PRIORITY_STANDARD);
    KernelTimerInit();
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash)
	strcpy(slash + 1, "UTKTOP");
    else
	strcpy(top, "UTKTOP");
    (void) ghal_fs_mkdir(top);
    FileSetTopHostPath(top);
    (void) FileCreateDir("\\PRIVDATA");
    FileSetStandardPath(SP_PRIVATE_DATA);
    (void) FileDelete(tokenDBName);
    if (argc > 1)
	dos16 = CopyIn(argv[1]);

    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("uitoken", uitoken_geode, uitoken_geode_size);
    lib = GeodeUseLibrary("uitoken", 0, 0, NULL);
    CHECK(lib != 0);
    if (!lib)
	return 1;
    st = ProcGetLibraryEntry(lib, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(lib, 1);

    /* 1: the DOS16 file; its monikers as the library converted them */
    if (dos16) {
	VMFileHandle vm;

	step(1);
	printf("DOS16 file: %u tokens, the first %.4s %u\n", st->UTS_count,
	       st->UTS_tok.GT_chars, st->UTS_tok.GT_manufID);
	CHECK(st->UTS_count > 10);
	FileSetStandardPath(SP_PRIVATE_DATA);
	vm = VMOpen((char *) tokenDBName, VMAF_FORCE_READ_ONLY, VMO_OPEN, 0);
	CHECK(vm != 0);
	for (k = 0; vm && k < 2; k++) {
	    const byte *p = DBLockUngrouped(vm, st->UTS_tmi[k].TMI_moniker);
	    word size = LMemGetChunkSizePtr(p);

	    CHECK(st->UTS_tmi[k].TMI_fileFlag != 0);
	    CHECK(SameMoniker(p, size, st->UTS_mk[k], st->UTS_size[k]));
	    printf("moniker %d: type %#x, %u bytes in the file\n", k, p[0],
		   size);
	    DBUnlock((void *) p);
	}
	/* (the icon a gstring; the text search finds a gstring too
	 * where the token has no text moniker) */
	CHECK(!k || (st->UTS_mk[0][0] & VMT_GSTRING));
	if (vm)
	    CHECK(VMClose(vm, FALSE) == 0);
	FileSetStandardPath(SP_PRIVATE_DATA);
	CHECK(!FileDelete(tokenDBName));
    }

    /* 2: a new file, in the DOS16 layout */
    step(2);
    CHECK(st->UTS_count == 1);
    {
	VMFileHandle vm;
	ProtocolNumber pn = { 0, 0 };

	FileSetStandardPath(SP_PRIVATE_DATA);
	vm = VMOpen((char *) tokenDBName, VMAF_FORCE_READ_ONLY, VMO_OPEN, 0);
	CHECK(vm != 0);
	if (vm) {
	    const byte *map, *e, *list, *mk;
	    word size;

	    (void) FileGetHandleExtAttributes(vm, FEA_PROTOCOL, &pn,
					      sizeof(pn));
	    CHECK(pn.PN_major == 2 && pn.PN_minor == 0);
	    map = DBLockMap(vm);
	    size = LMemGetChunkSizePtr(map);
	    /* the dummy entry and UITK */
	    CHECK(size == 2 * 24);
	    e = map + 24;
	    CHECK(!memcmp(e, "UITK", 4) && GetW(e + 4) == 77 &&
		  GetW(e + 10) == 0x0123);
	    list = DBLock(vm, GetW(e + 6), GetW(e + 8));
	    /* text, icon, tool: 6 bytes each, the type first */
	    CHECK(LMemGetChunkSizePtr(list) == 3 * 6);
	    CHECK((GetW(list) & 0x0080) && !(GetW(list) & 0x0040) &&
		  (GetW(list + 6) & 0x0040));
	    mk = DBLock(vm, GetW(list + 2), GetW(list + 4));
	    size = LMemGetChunkSizePtr(mk);
	    /* type, width, mnemonic, the text */
	    CHECK(size == 4 + sizeof("Token Text") &&
		  !(mk[0] & VMT_GSTRING) &&
		  !memcmp(mk + 4, "Token Text", sizeof("Token Text")));
	    DBUnlock((void *) mk);
	    mk = DBLock(vm, GetW(list + 8), GetW(list + 10));
	    /* type, width, height 20, the gstring */
	    CHECK((mk[0] & VMT_GSTRING) && GetW(mk + 1) == 32 &&
		  GetW(mk + 3) == 20);
	    DBUnlock((void *) mk);
	    DBUnlock((void *) list);
	    DBUnlock((void *) map);
	    CHECK(VMClose(vm, FALSE) == 0);
	}
    }

    /* 3: the last token removed */
    step(3);

    printf("geode checks: %u, failed %u (first at uitoken.goc line %u)\n",
	   st->UTS_checks, st->UTS_fails, st->UTS_failLine);
    for (k = 0; k < st->UTS_fails && k < 8; k++)
	printf("  failed: uitoken.goc line %u\n", st->UTS_failLines[k]);
    CHECK(st->UTS_checks >= 40 && !st->UTS_fails);
    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
