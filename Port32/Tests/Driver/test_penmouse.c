/*
 * test_penmouse.c -- the pen digitizer drivers of dos32 (Driver/Mouse:
 * Pqpen, GridPen, CandTPen, CasioPen, AlpsPen) in the C kernel, without
 * their hardware: a PC has neither the PoqetPad's UART, the GRiD and
 * Zoomer BIOS pens nor the C and T and Alps digitizer ports, and IRQ 1
 * of the Alps digitizer is the PC's keyboard.  So the devices are not
 * set; what the test can do without them:
 *   - each driver loads (protocol 3.2), reports its number of buttons,
 *     and DRE_TEST_DEVICE answers (the BIOS pens ask the BIOS: the PC's
 *     has no pen overlay; the answer is not checked, only that the
 *     driver survives it);
 *   - the Alps driver's calibration, which is pure arithmetic: the
 *     calibration points of the screen, four touched points turned into
 *     scale and offset (checked in geos.ini after DR_MOUSE_STOP_
 *     CALIBRATION), points way out of range changing nothing, no raw
 *     coordinate unless calibrating;
 *   - the other drivers do not calibrate by themselves (the strategy
 *     routine refuses DR_MOUSE_GET_CALIBRATION_POINTS where the asm has
 *     none: pqpen, gridpen, candtpen).
 */
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/mouseDr.h>
#include <initfile.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char pqpen_geode[], gridpen_geode[], candtpen_geode[],
    casiopen_geode[], alpspen_geode[];
extern const unsigned long pqpen_geode_size, gridpen_geode_size,
    candtpen_geode_size, casiopen_geode_size, alpspen_geode_size;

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

/* a driver from SP_MOUSE_DRIVERS, its device tested (not set) */
static GeodeHandle Load(const char *name, word buttons)
{
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;

    FileSetStandardPath(SP_MOUSE_DRIVERS);
    drv = GeodeUseDriver(name, MOUSE_DRIVER_PROTO_MAJOR,
			 MOUSE_DRIVER_PROTO_MINOR, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("%s: GeodeLoadError %d\n", name, (int) e);
	return 0;
    }
    dis = GeodeInfoDriver(drv);
    CHECK(((MouseDriverInfo *) dis)->MDI_numButtons == buttons);
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DRE_TEST_DEVICE, &r));
    printf("%s: test device %d\n", name, (int) r.DR_ax);
    return drv;
}

static Boolean SetPoints(const word *p, word count)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_farPtr = (void *) p;
    r.DR_cx = count;
    return DriverCall(dis, DR_MOUSE_SET_CALIBRATION_POINTS, &r);
}

/* [mouse] calibration: scale x, y, offset x, y */
static Boolean IniCalibration(word *c)
{
    word size = 0;

    return !InitFileReadDataBuffer("mouse", "calibration", c, 8, &size) &&
	size == 8;
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;
    word c[4], pts[8];

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GPENTOP");
    } else
	strcpy(top, "GPENTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("SYSTEM/MOUSE/pqpen.geo", pqpen_geode, pqpen_geode_size);
    Put("SYSTEM/MOUSE/gridpen.geo", gridpen_geode, gridpen_geode_size);
    Put("SYSTEM/MOUSE/candtpen.geo", candtpen_geode, candtpen_geode_size);
    Put("SYSTEM/MOUSE/casiopen.geo", casiopen_geode, casiopen_geode_size);
    Put("SYSTEM/MOUSE/alpspen.geo", alpspen_geode, alpspen_geode_size);
    Put("geos.ini", "[mouse]\r\n", 9);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    /* the drivers without calibration */
    {
	static const struct { const char *name; word buttons; } d[] = {
	    { "pqpen.geo", 1 }, { "gridpen.geo", 1 }, { "candtpen.geo", 2 }
	};
	unsigned i;

	for (i = 0; i < sizeof(d) / sizeof(d[0]); i++) {
	    drv = Load(d[i].name, d[i].buttons);
	    if (!drv)
		return 1;
	    memset(&r, 0, sizeof(r));
	    CHECK(DriverCall(dis, DR_MOUSE_GET_CALIBRATION_POINTS, &r));
	    GeodeFreeDriver(drv);
	}
    }
    drv = Load("casiopen.geo", 1);
    if (!drv)
	return 1;
    GeodeFreeDriver(drv);

    /* alpspen */
    drv = Load("alpspen.geo", 0);
    if (!drv)
	return 1;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = pts;
    CHECK(!DriverCall(dis, DR_MOUSE_GET_CALIBRATION_POINTS, &r) &&
	  r.DR_cx == 4);
    /* UL, LL, UR, LR of the screen (480 x 320), inset 48 and 32 */
    CHECK(pts[0] == 48 && pts[1] == 32 && pts[2] == 48 && pts[3] == 288 &&
	  pts[4] == 432 && pts[5] == 32 && pts[6] == 432 && pts[7] == 288);

    memset(&r, 0, sizeof(r));
    CHECK(DriverCall(dis, DR_MOUSE_GET_RAW_COORDINATE, &r));
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DR_MOUSE_START_CALIBRATION, &r));
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DR_MOUSE_GET_RAW_COORDINATE, &r));
    {
	/* touched at digitizer (200, 150), (200, 550), (900, 150),
	 * (900, 550): scale x = (384 << 11) / 700 = 1123, y = (256 << 11) /
	 * 400 = 1310; offset x = 200 - (48 << 11) / 1123 = 113, y = 150 -
	 * (32 << 11) / 1310 = 100 */
	static const word good[8] = { 200, 150, 200, 550, 900, 150, 900, 550 };
	static const word narrow[8] = { 200, 150, 200, 550, 300, 150, 300, 550 };

	CHECK(!SetPoints(narrow, 4));	/* too narrow: nothing changes */
	memset(&r, 0, sizeof(r));
	CHECK(!DriverCall(dis, DR_MOUSE_STOP_CALIBRATION, &r));
	CHECK(!IniCalibration(c));	/* nothing written */
	memset(&r, 0, sizeof(r));
	CHECK(!DriverCall(dis, DR_MOUSE_START_CALIBRATION, &r));
	CHECK(!SetPoints(good, 4));
	memset(&r, 0, sizeof(r));
	CHECK(!DriverCall(dis, DR_MOUSE_STOP_CALIBRATION, &r));
	CHECK(IniCalibration(c));
	CHECK(c[0] == 1123 && c[1] == 1310 && c[2] == 113 && c[3] == 100);
    }
    memset(&r, 0, sizeof(r));
    CHECK(DriverCall(dis, DR_MOUSE_GET_RAW_COORDINATE, &r));
    GeodeFreeDriver(drv);

    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
