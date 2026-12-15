/*
 * test_gsol.c -- the GString Owner Link library (Library/Breadbox/Gsol):
 * a gstring marked with the creator's token and protocol by
 * GSOLMarkGStringStart/End is found again by GSOLCheckGString (the
 * protocol back) and GSOLIdentifyGString (the token back, whoever it is);
 * a gstring of another creator or none has no owner for the check.  The
 * parser's callback gets the data of the parse through gsparse.c's
 * thread-locked statics (the asm's callback thunk).
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <gstring.h>
#include <graphics.h>
#include <heap.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char gsol_geode[], ansic_geode[], math_geode[],
    ui_geode[], compress_geode[];
extern const unsigned long gsol_geode_size, ansic_geode_size,
    math_geode_size, ui_geode_size, compress_geode_size;

#define GSOL_ERROR_NO_OWNER	2

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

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

static GeodeHandle gsol;

/* the library's routines by entry number (gsol32.gp) */
#define E(n, f)	((__typeof__(&f)) ProcGetLibraryEntry(gsol, (n)))
typedef word (*MarkFn)(GStateHandle, GeodeToken *, word, word);
typedef word (*CheckFn)(GStateHandle, GeodeToken *, ProtocolNumber *, void *,
			word);
typedef word (*IdentFn)(GStateHandle, GeodeToken *, ProtocolNumber *);

int main(int argc, char **argv)
{
    const char *ini = "[system]\r\n";
    char *slash;
    GeodeLoadError e;
    GeodeToken mine = {{'T', 'E', 'S', 'T'}, 0x1234};
    GeodeToken other = {{'O', 'T', 'H', 'R'}, 0x4321};
    GeodeToken got;
    ProtocolNumber prot;
    MarkFn start, end;
    CheckFn check;
    IdentFn ident;
    MemHandle blk;
    ChunkHandle ch;
    GStateHandle gs;
    word r;

    (void) argc;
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
    strcat(top, "GSLTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    /* (math.geo imports the ui library) */
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/gsol.geo", gsol_geode, gsol_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    gsol = GeodeUseLibrary("gsol.geo", 0, 0, &e);
    CHECK(gsol != 0);
    if (!gsol) {
	printf("gsol.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    start = (MarkFn) ProcGetLibraryEntry(gsol, 0);
    end = (MarkFn) ProcGetLibraryEntry(gsol, 1);
    check = (CheckFn) ProcGetLibraryEntry(gsol, 2);
    ident = (IdentFn) ProcGetLibraryEntry(gsol, 3);

    /* a gstring: start mark, a line, end mark */
    blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    gs = GrCreateGString(blk, GST_CHUNK, &ch);
    CHECK(start(gs, &mine, 3, 7) == 0);
    GrDrawLine(gs, 10, 10, 200, 10);
    CHECK(end(gs, &mine, 3, 7) == 0);
    CHECK(GrEndGString(gs) == GSET_NO_ERROR);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);

    /* the owner is found, with its protocol */
    gs = GrLoadGString(blk, GST_CHUNK, ch);
    memset(&prot, 0, sizeof(prot));
    r = check(gs, &mine, &prot, NULL, 0);
    printf("check mine: %u, protocol %u.%u\n", r, prot.PN_major,
	   prot.PN_minor);
    CHECK(r == 0 && prot.PN_major == 3 && prot.PN_minor == 7);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);

    /* another creator's token: no owner */
    gs = GrLoadGString(blk, GST_CHUNK, ch);
    r = check(gs, &other, &prot, NULL, 0);
    printf("check other: %u\n", r);
    CHECK(r == GSOL_ERROR_NO_OWNER);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);

    /* identified: the token and the protocol back */
    gs = GrLoadGString(blk, GST_CHUNK, ch);
    memset(&got, 0, sizeof(got));
    memset(&prot, 0, sizeof(prot));
    r = ident(gs, &got, &prot);
    printf("identify: %u, token %.4s %04x, protocol %u.%u\n", r,
	   got.GT_chars, (unsigned) got.GT_manufID, prot.PN_major,
	   prot.PN_minor);
    CHECK(r == 0 && !memcmp(got.GT_chars, "TEST", 4) &&
	  got.GT_manufID == 0x1234 && prot.PN_major == 3 &&
	  prot.PN_minor == 7);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    MemFree(blk);

    /* a gstring without the mark: no owner (either way) */
    blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    gs = GrCreateGString(blk, GST_CHUNK, &ch);
    GrDrawLine(gs, 10, 10, 200, 10);
    CHECK(GrEndGString(gs) == GSET_NO_ERROR);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    gs = GrLoadGString(blk, GST_CHUNK, ch);
    CHECK(check(gs, &mine, &prot, NULL, 0) == GSOL_ERROR_NO_OWNER);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    gs = GrLoadGString(blk, GST_CHUNK, ch);
    CHECK(ident(gs, &got, &prot) == GSOL_ERROR_NO_OWNER);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    MemFree(blk);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
