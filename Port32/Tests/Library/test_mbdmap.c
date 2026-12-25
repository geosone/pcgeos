/*
 * test_mbdmap.c -- the driver map of the Mailbox library
 * (Library/Mailbox/DMap, Port32/ABI.md 13fy): two mailbox drivers (token
 * chars "DMTS", Tests/Geode/dmdrv1 and dmdrv2) in SYSTEM/MBDRV; the map
 * finds them by the token chars, reads their 32-bit tokens and attribute
 * words, loads and unloads them, calls the load callbacks (once if they
 * say they are done) and the init routine for every driver added.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <lmem.h>
#include <chunkarr.h>
#include <driver.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mailboxInt.h"

extern const unsigned char dmdrv1_geode[], dmdrv2_geode[];
extern const unsigned long dmdrv1_geode_size, dmdrv2_geode_size;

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

static int initCalls;
static dword initTokens[4];
static char initNames[4][40];

static void InitRoutine(const char *name, dword token, DMapHandle map)
{
    (void) map;
    if (initCalls < 4) {
	initTokens[initCalls] = token;
	strcpy(initNames[initCalls], name);
    }
    initCalls++;
}

static int cbCalls, cbAgain;
static word cbCx, cbDx;
static GeodeHandle cbDriver;

static Boolean LoadCallback(word cx, word dx, GeodeHandle driver)
{
    cbCalls++;
    cbCx = cx;
    cbDx = dx;
    cbDriver = driver;
    return cbAgain != 0;
}

static int queries;
static char queryMsg[100];

static Boolean ErrorQuery(const char *msg)
{
    queries++;
    strcpy(queryMsg, msg);
    return FALSE;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    GeodeToken tok;
    DMapHandle map, map2;
    GeodeHandle d1, d2;
    word attrs;
    MemHandle mh;
    ChunkHandle ch;
    char *slash;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "MBDMAPTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MBDRV", NULL, 0);
    Put("SYSTEM/MBDRV/dmdrv1.geo", dmdrv1_geode, dmdrv1_geode_size);
    Put("SYSTEM/MBDRV/dmdrv2.geo", dmdrv2_geode, dmdrv2_geode_size);
    {
	char ini[300];

	sprintf(ini, "%s%cgeos.ini", top, sep);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    memcpy(tok.GT_chars, "DMTS", 4);
    tok.GT_manufID = 0;
    map = DMapAlloc(&tok, "MBDRV", 7, 2,
		    InitRoutine, 0);
    CHECK(map != 0);
    CHECK(initCalls == 0);		/* no auto detect: not yet */

    CHECK(DMapCheckExists(map, 0x00040001));
    CHECK(initCalls == 2);		/* both were found, both announced */
    CHECK((initTokens[0] == 0x00040001 && initTokens[1] == 0x00040002) ||
	  (initTokens[0] == 0x00040002 && initTokens[1] == 0x00040001));
    CHECK(DMapCheckExists(map, 0x00040002));
    CHECK(!DMapCheckExists(map, 0x00040003));
    CHECK(initCalls == 2);		/* nothing new: not announced again */

    CHECK(!DMapGetAttributes(map, 0x00040001, &attrs) && attrs == 0x1111);
    CHECK(!DMapGetAttributes(map, 0x00040002, &attrs) && attrs == 0x2222);
    CHECK(DMapGetAttributes(map, 0x00040003, &attrs));

    mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    MemLock(mh);
    ch = DMapGetAllTokens(mh, map);
    CHECK(ChunkArrayGetCount(ConstructOptr(mh, ch)) == 2);
    MemUnlock(mh);
    MemFree(mh);

    /* load: the callback registered for token 1 runs once */
    DMapRegisterLoadCallback(map, 0x00040001, LoadCallback, 0x1234, 0x5678);
    CHECK(DMapGetDriverHandle(map, 0x00040001) == 0);
    CHECK(!DMapLoad(map, 0x00040001, &e, &d1) && d1 != 0);
    CHECK(DMapGetDriverHandle(map, 0x00040001) == d1);
    CHECK(cbCalls == 1 && cbCx == 0x1234 && cbDx == 0x5678 && cbDriver == d1);
    CHECK(DMapUnload(map, 0x00040001));
    CHECK(DMapGetDriverHandle(map, 0x00040001) == 0);
    CHECK(!DMapLoad(map, 0x00040001, &e, &d1) && d1 != 0);
    CHECK(cbCalls == 1);		/* it said it was done */
    CHECK(DMapUnload(map, 0x00040001));

    /* a callback that wants to be called again */
    cbAgain = 1;
    DMapRegisterLoadCallback(map, 0x00040002, LoadCallback, 1, 2);
    CHECK(!DMapLoad(map, 0x00040002, &e, &d2) && d2 != 0);
    CHECK(cbCalls == 2 && cbCx == 1 && cbDx == 2);
    CHECK(DMapUnload(map, 0x00040002));
    CHECK(!DMapLoad(map, 0x00040002, &e, &d2));
    CHECK(cbCalls == 3);

    /* DMapInit: a new session, nothing is loaded */
    CHECK(DMapGetDriverHandle(map, 0x00040002) == d2);
    DMapInit(map);
    CHECK(DMapGetDriverHandle(map, 0x00040002) == 0);

    /* no such driver; the custom message is asked for a driver that cannot
     * be found in the file system, not for a token the map does not know */
    CHECK(DMapLoad(map, 0x00040003, &e, &d1) && e == GLE_FILE_NOT_FOUND);
    dmapErrorQuery = ErrorQuery;
    DMapStoreErrorMsg(map, 0x00040001, "Put in the disk");
    CHECK(queries == 0);

    /* auto detect: found at once, announced at once */
    initCalls = 0;
    map2 = DMapAlloc(&tok, "MBDRV", 7, 2,
		     InitRoutine, DMAPF_AUTO_DETECT);
    CHECK(map2 != 0 && map2 != map);
    CHECK(initCalls == 2);
    CHECK(!DMapGetAttributes(map2, 0x00040002, &attrs) && attrs == 0x2222);
    /* a map with another token finds nothing */
    memcpy(tok.GT_chars, "NOPE", 4);
    initCalls = 0;
    map2 = DMapAlloc(&tok, "MBDRV", 7, 2,
		     InitRoutine, 0);
    CHECK(!DMapCheckExists(map2, 0x00040001) && initCalls == 0);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
