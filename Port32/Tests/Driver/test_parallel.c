/*
 * test_parallel.c -- the parallel driver (Driver/Stream/Parallel, C) in
 * a booted kernel, LPT1 a file of the host ([parallel] device1).  No
 * real printer port is touched.
 *   - the ports: LPT1 and LPT3 in the device map (LPT3's file cannot be
 *     made: it fails at the open), LPT2 not; STAT_PORT;
 *   - open, query (on line, not busy), verify (two NULs reach the
 *     file), the error mask, the timeout;
 *   - writes larger than the buffer, WRITE_BYTE; a lingering close: all
 *     of it in the file, in order;
 *   - a second job appends; a discarding close.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/strDrInt.h>
#include <Internal/parallDrFn.h>
#include <parallDr.h>
#include <heap.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern const unsigned char stream_geode[], parallel_geode[];
extern const unsigned long stream_geode_size, parallel_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static DriverInfoStruct *dis;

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

static Boolean Call(word fn, DriverRegs *r)
{
    return DriverCall(dis, fn, r);
}

static void Clear(DriverRegs *r, word unit)
{
    memset(r, 0, sizeof(*r));
    r->DR_bx = unit;
}

static Boolean Open(word unit, word *err)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = STREAM_OPEN_NO_BLOCK;
    r.DR_dx = 512;
    *err = 0;
    if (Call(DR_STREAM_OPEN, &r)) {
	*err = (word) r.DR_ax;
	return TRUE;
    }
    return FALSE;
}

static void Close(word unit, Boolean linger)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = linger ? (dword) (word) STREAM_LINGER : STREAM_DISCARD;
    CHECK(!Call(DR_STREAM_CLOSE, &r));
}

static word Write(word unit, const void *p, word n)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = STREAM_BLOCK;
    r.DR_cx = n;
    r.DR_dsSi = (void *) p;
    CHECK(!Call(DR_STREAM_WRITE, &r));
    return (word) r.DR_cx;
}

/* the file's contents (at most max bytes); its size */
static long ReadFile(const char *path, unsigned char *buf, long max)
{
    FILE *f = fopen(path, "rb");
    long n;

    if (!f)
	return -1;
    n = (long) fread(buf, 1, (size_t) max, f);
    fclose(f);
    return n;
}

int main(int argc, char **argv)
{
    static unsigned char doc[5000], got[12000];
    char ini[700], out[300], *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;
    word err, i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    for (i = 0; i < sizeof(doc); i++)
	doc[i] = (unsigned char) (i * 13 + i / 251);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "GPARTOP");
    ghal_fs_mkdir(top);
    snprintf(out, sizeof(out), "%.250s/lpt1.prn", top);
    unlink(out);
    snprintf(ini, sizeof(ini),
	     "[parallel]\r\ndevice1 = %s\r\n"
	     "device3 = %.250s/no/such/dir/lpt3.prn\r\n", out, top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/parallel.geo", parallel_geode, parallel_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    drv = GeodeUseDriver("parallel.geo", 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("parallel.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    dis = GeodeInfoDriver(drv);
    CHECK(dis && dis->DIS_driverType == DRIVER_TYPE_STREAM);

    memset(&r, 0, sizeof(r));
    CHECK(!Call(DR_STREAM_GET_DEVICE_MAP, &r));
    CHECK((word) r.DR_ax == ((1 << PARALLEL_LPT1) | (1 << PARALLEL_LPT3)));
    Clear(&r, PARALLEL_LPT2);
    CHECK(Call(DR_PARALLEL_STAT_PORT, &r));
    CHECK(Open(PARALLEL_LPT2, &err) && err == STREAM_NO_DEVICE);
    CHECK(Open(PARALLEL_LPT3, &err) && err == STREAM_NO_DEVICE);
    Clear(&r, PARALLEL_LPT1);
    CHECK(Call(DR_PARALLEL_QUERY, &r) && (word) r.DR_ax == STREAM_CLOSED);

    /* a job */
    CHECK(!Open(PARALLEL_LPT1, &err));
    CHECK(Open(PARALLEL_LPT1, &err) && err == STREAM_DEVICE_IN_USE);
    Clear(&r, PARALLEL_LPT1);
    CHECK(!Call(DR_PARALLEL_STAT_PORT, &r) && (r.DR_ax & 0xff00) == 0xff00);
    Clear(&r, PARALLEL_LPT1);
    CHECK(!Call(DR_PARALLEL_QUERY, &r) && (word) r.DR_ax == 0);
    Clear(&r, PARALLEL_LPT1);
    CHECK(!Call(DR_PARALLEL_VERIFY, &r) && (word) r.DR_ax == 0);
    Clear(&r, PARALLEL_LPT1);
    r.DR_ax = PE_TIMEOUT;
    CHECK(!Call(DR_PARALLEL_MASK_ERROR, &r));
    Clear(&r, PARALLEL_LPT1);
    r.DR_ax = 10;
    CHECK(!Call(DR_PARALLEL_TIMEOUT, &r));
    Clear(&r, PARALLEL_LPT1);
    r.DR_ax = STREAM_NO_BLOCK;
    CHECK(Call(DR_STREAM_READ_BYTE, &r));
    CHECK(Write(PARALLEL_LPT1, doc, 7) == 7);
    Clear(&r, PARALLEL_LPT1);
    r.DR_ax = STREAM_BLOCK;
    r.DR_cx = doc[7];
    CHECK(!Call(DR_STREAM_WRITE_BYTE, &r));
    CHECK(Write(PARALLEL_LPT1, doc + 8, sizeof(doc) - 8) == sizeof(doc) - 8);
    Close(PARALLEL_LPT1, TRUE);
    CHECK(ReadFile(out, got, sizeof(got)) == 2 + (long) sizeof(doc));
    CHECK(got[0] == 0 && got[1] == 0 && !memcmp(got + 2, doc, sizeof(doc)));
    Clear(&r, PARALLEL_LPT1);
    CHECK(!Call(DR_PARALLEL_STAT_PORT, &r) && !(r.DR_ax & 0xff00));

    /* a second job appends */
    CHECK(!Open(PARALLEL_LPT1, &err));
    CHECK(Write(PARALLEL_LPT1, "second job\f", 11) == 11);
    Close(PARALLEL_LPT1, TRUE);
    CHECK(ReadFile(out, got, sizeof(got)) == 13 + (long) sizeof(doc));
    CHECK(!memcmp(got + 2 + sizeof(doc), "second job\f", 11));

    /* a discarding close of an idle port */
    CHECK(!Open(PARALLEL_LPT1, &err));
    Close(PARALLEL_LPT1, FALSE);

    GeodeFreeDriver(drv);
    printf("%s (%d failures)\n", fails ? "FAILED" : "passed", fails);
    return fails != 0;
}
