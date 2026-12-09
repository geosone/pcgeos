/*
 * test_shell.c -- the shell library (Library/Shell, shell.lib) through
 * the library shtest (Geode/shtest.goc): the buffer, the paths, the file
 * attributes, the dirinfo file, the tokens.
 *
 * The dirinfo file the library made is read here as bytes (FileRead
 * gives the VM file after the GEOS header): it must be in the DOS16
 * layout on every host -- the header with the protocol, the chunk handle
 * of the entries 4 lower than in memory (LMemBlockHeader 16 bytes in the
 * file) and the window, the entries 9 bytes each, packed.
 */
#include "kernelC.h"
#include "ghal.h"
#include <file.h>
#include <vm.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ui_geode[], ansic_geode[], math_geode[],
    compress_geode[], shell_geode[], shtest_geode[];
extern const unsigned long ui_geode_size, ansic_geode_size, math_geode_size,
    compress_geode_size, shell_geode_size, shtest_geode_size;

/* as shtest.goc */
typedef struct {
    word		STS_checks, STS_fails, STS_failLine;
    word		STS_failLines[8];
    word		STS_posArray;
    word		STS_callbacks;
} STState;

#define ST_ENTRIES	5
/* LMEM_DOS16_DELTA: the chunk handles of the file 4 lower */
#define DOS16_DELTA	4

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

static const char dirInfoName[] = "@DIRINFO (Shell Test)";

static word GetW(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

static dword GetD(const byte *p)
{
    return GetW(p) | ((dword) GetW(p + 2) << 16);
}

/* the dirinfo file's bytes */
static void CheckDirInfoBytes(word posArray)
{
    static byte img[16384];
    static const byte win[12] = { 0x57, 0x13, 0x68, 0x24, 0x02, 0x01,
				  0x04, 0x03, 0xd4, 0xc3, 0xb2, 0xa1 };
    FileHandle fh;
    dword len, i;
    long hdr = -1, ent = -1;
    int k;

    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileOpen(dirInfoName, FILE_ACCESS_R | FILE_DENY_NONE);
    CHECK(fh != 0);
    if (!fh)
	return;
    len = FileRead(fh, img, sizeof(img), FALSE);
    FileClose(fh, FALSE);
    printf("dirinfo file: %lu bytes\n", (unsigned long) len);
    for (i = 3; i + sizeof(win) <= len; i++)
	if (!memcmp(img + i, win, sizeof(win))) {
	    hdr = (long) i;
	    break;
	}
    CHECK(hdr >= 0);
    if (hdr >= 0) {
	/* LMemBlockHeader (16 bytes), DIFH_protocol, DIFH_posArray */
	printf("header: protocol %u, entries chunk %#x (in memory %#x)\n",
	       img[hdr - 3], GetW(img + hdr - 2), posArray);
	CHECK(img[hdr - 3] == 4);
	CHECK(GetW(img + hdr - 2) == (word) (posArray - DOS16_DELTA));
    }
    for (i = 8; i + ST_ENTRIES * 9 <= len; i++)
	if (GetW(img + i) == 0x0111 && GetW(img + i + 2) == 0x0222 &&
	    img[i + 4] == 0x80 && GetD(img + i + 5) == 0x11223340UL) {
	    ent = (long) i;
	    break;
	}
    CHECK(ent >= 0);
    if (ent < 0)
	return;
    /* the ChunkArrayHeader: count, element size */
    CHECK(GetW(img + ent - 8) == ST_ENTRIES && GetW(img + ent - 6) == 9);
    for (k = 0; k < ST_ENTRIES; k++) {
	const byte *e = img + ent + 9 * k;

	CHECK(GetW(e) == 0x0111 * (k + 1) && GetW(e + 2) == 0x0222 * (k + 1)
	      && e[4] == (byte) (0x80 >> k) &&
	      GetD(e + 5) == 0x11223340UL + k);
    }
}

int main(int argc, char **argv)
{
    char top[300], *slash;
    GeodeHandle lib;
    STState *st;
    void (*step)(word);
    int k;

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
	strcpy(slash + 1, "SHLTOP");
    else
	strcpy(top, "SHLTOP");
    (void) ghal_fs_mkdir(top);
    FileSetTopHostPath(top);
    (void) FileCreateDir("\\PRIVDATA");
    FileSetStandardPath(SP_PRIVATE_DATA);
    (void) FileDelete("Token Database");

    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("math", math_geode, math_geode_size);
    GeodeRegisterImage("compress", compress_geode, compress_geode_size);
    GeodeRegisterImage("ansic", ansic_geode, ansic_geode_size);
    GeodeRegisterImage("shell", shell_geode, shell_geode_size);
    GeodeRegisterImage("shtest", shtest_geode, shtest_geode_size);
    lib = GeodeUseLibrary("shtest", 0, 0, NULL);
    CHECK(lib != 0);
    if (!lib)
	return 1;
    st = ProcGetLibraryEntry(lib, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(lib, 1);

    step(1);
    printf("step 1 (buffer, paths, attributes): %u checks, %u failed\n",
	   st->STS_checks, st->STS_fails);
    step(2);
    printf("step 2 (dirinfo): %u checks, %u failed\n", st->STS_checks,
	   st->STS_fails);
    CheckDirInfoBytes(st->STS_posArray);
    step(3);
    printf("step 3 (tokens): %u checks, %u failed\n", st->STS_checks,
	   st->STS_fails);

    for (k = 0; k < st->STS_fails && k < 8; k++)
	printf("  failed: shtest.goc line %u\n", st->STS_failLines[k]);
    CHECK(st->STS_checks >= 60 && !st->STS_fails);
    FileSetStandardPath(SP_PRIVATE_DATA);
    (void) FileDelete(dirInfoName);
    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
