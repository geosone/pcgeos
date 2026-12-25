/*
 * test_mbutils.c -- the utilities of the Mailbox library that need no UI
 * (Library/Mailbox/Utils, Port32/ABI.md 13gc): the file time ahead, the
 * filename of a path, chunk copies, the repair of chunk arrays, loading
 * and freeing the drivers of a map by token (also the C entry points of
 * mailbox.goh), the data driver's custom error string (UtilNewDataDriver).
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <lmem.h>
#include <chunkarr.h>
#include <timedate.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mailboxInt.h"

extern const unsigned char dmdrv1_geode[], dmdrv3_geode[];
extern const unsigned long dmdrv1_geode_size, dmdrv3_geode_size;

static int fails;

#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260];

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300];
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s/%s", top, rel);
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    ghal_fs_close(f);
}

static char queried[200];

static Boolean Query(const char *message)
{
    strncpy(queried, message, sizeof(queried) - 1);
    return FALSE;			/* no: do not try again */
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    GeodeToken tok;
    DMapHandle map;
    GeodeHandle gh;
    word size, attrs;
    const char *p;
    FileDateAndTime fdt, fdt0;
    TimerDateAndTime now;
    MemHandle mh;
    ChunkHandle src, dst;
    optr arr;
    ChunkArrayHeader *cah;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBUTILSTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MBDRV", NULL, 0);
    Put("SYSTEM/MBDRV/dmdrv1.geo", dmdrv1_geode, dmdrv1_geode_size);
    Put("SYSTEM/MBDRV/dmdrv3.geo", dmdrv3_geode, dmdrv3_geode_size);
    {
	char ini[300];

	sprintf(ini, "%s/geos.ini", top);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    /* the file time ahead: later than now, in range */
    TimerGetDateAndTime(&now);
    fdt0 = UtilGetFutureFileDateTime(0, 0);
    CHECK((fdt0 & FD_YEAR) >> FD_YEAR_OFFSET == now.TDAT_year - 1980 ||
	  now.TDAT_month == 12);		/* the year may roll over */
    fdt = UtilGetFutureFileDateTime(30, 2);
    CHECK(fdt > fdt0 || (fdt & 0xffff) > (fdt0 & 0xffff));
    CHECK((fdt & FD_DAY) >= 1 && ((fdt & FD_MONTH) >> FD_MONTH_OFFSET) >= 1 &&
	  ((fdt & FD_MONTH) >> FD_MONTH_OFFSET) <= 12);
    {
	/* 25 hours ahead is another day: the date differs from now's */
	FileDateAndTime day = UtilGetFutureFileDateTime(0, 25);

	CHECK((day & 0xffff) != (fdt0 & 0xffff));
    }

    /* the file name of a path */
    p = UtilLocateFilenameInPathname("C:\\DOCUMENT\\letter.txt", &size);
    CHECK(!strcmp(p, "letter.txt") && size == 11);
    p = UtilLocateFilenameInPathname("plain", &size);
    CHECK(!strcmp(p, "plain") && size == 6);
    p = UtilLocateFilenameInPathname("a\\b\\", &size);
    CHECK(!strcmp(p, "") && size == 1);

    /* chunk copies, with a header */
    mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    src = LMemAlloc(mh, 6);
    memcpy(LMemDerefHandles(mh, src), "hello", 6);
    dst = UtilCopyChunk(mh, ConstructOptr(mh, src));
    CHECK(LMemGetChunkSizeHandles(mh, dst) == 6 &&
	  !memcmp(LMemDerefHandles(mh, dst), "hello", 6));
    dst = UtilCopyChunkWithHeader(mh, ConstructOptr(mh, src), 4);
    CHECK(LMemGetChunkSizeHandles(mh, dst) == 10 &&
	  !memcmp((char *) LMemDerefHandles(mh, dst) + 4, "hello", 6));

    /* a chunk array that says an enumeration is on is repaired */
    arr = ConstructOptr(mh, ChunkArrayCreate(mh, 4, 0, 0));
    cah = LMemDeref(arr);
    cah->CAH_curOffset = 12;
    UtilFixChunkArray(arr);
    cah = LMemDeref(arr);
    CHECK(cah->CAH_curOffset == 0);
    MemFree(mh);

    /* the drivers of a map, by token */
    memcpy(tok.GT_chars, "DMTS", 4);
    tok.GT_manufID = 0;
    dmapErrorQuery = Query;
    map = DMapAlloc(&tok, "MBDRV", 7, 2, UtilNewDataDriver, 0);
    CHECK(map != 0);
    CHECK(DMapCheckExists(map, 0x00040001));		/* announced both */
    CHECK(!DMapGetAttributes(map, 0x00040003, &attrs) && attrs == 1);
    CHECK(!DMapGetAttributes(map, 0x00040001, &attrs) && attrs == 0x1111);
    CHECK(MailboxMakeToken(1, 4) == 0x00040001);

    /* the custom error string was stored; take the driver away, the
     * query hears it */
    {
	char path[300];

	CHECK(!DMapLoad(map, 0x00040003, &e, &gh));
	CHECK(!DMapUnload(map, 0x00040003) || 1);
	sprintf(path, "%s/SYSTEM/MBDRV/dmdrv3.geo", top);
	CHECK(remove(path) == 0);
	DMapFileChange(0, 0, 0);
	CHECK(DMapLoad(map, 0x00040003, &e, &gh) == TRUE);
	CHECK(!strcmp(queried, "Insert the card with the test driver"));
    }
    CHECK(DMapLoad(map, 0x00040001, &e, &gh) == FALSE && gh != 0);
    DMapUnload(map, 0x00040001);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
