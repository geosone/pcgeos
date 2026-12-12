/*
 * test_int33mouse.c -- the mouse drivers of dos32 on a DOS mouse driver
 * (Driver/Mouse: GenMouse/genmouse.c, ctm/ctm.c, ctmabs/ctmabs.c on
 * mouseInt33.c) in the C kernel, through the input manager.
 *
 * dosrun's DOS loads Microsoft's MOUSE.EXE, which takes QEMU's PS/2
 * mouse.  The test boots, makes a queue the output of the input manager
 * (ImGrabInput), loads each driver from SP_MOUSE_DRIVERS, tests and sets
 * the device and writes the mouse's packets into the 8042's output
 * buffer as if the mouse had sent them (command d3h): a real IRQ 12,
 * which the DOS driver takes in real mode and passes to the driver's
 * event handler, a real-mode callback of the GHAL.  It checks
 *   - genmouse, ctm: the motion the DOS driver counted (the input
 *     monitor reads it in place of the magic deltas), y down for GEOS;
 *     the left and right buttons (GEOS 0 and 2);
 *   - ctmabs: the position the DOS driver keeps (int 33h function 3);
 *   - DR_EXIT: the DOS driver no longer calls the handler (no events).
 */
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/mouseDr.h>
#include <Internal/im.h>
#include <input.h>
#include <timer.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char genmouse_geode[];
extern const unsigned long genmouse_geode_size;
extern const unsigned char ctm_geode[];
extern const unsigned long ctm_geode_size;
extern const unsigned char ctmabs_geode[];
extern const unsigned long ctmabs_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static QueueHandle q;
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

/* a byte of the mouse, into the 8042's output buffer (d3h); the DOS
 * driver's interrupt takes it */
static void Aux(byte b)
{
    long n;

    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 2); n++)
	;
    ghal_io_out8(0x64, 0xd3);
    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 2); n++)
	;
    ghal_io_out8(0x60, b);
    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 1); n++)
	;
}

static void Packet(byte status, byte x, byte y)
{
    Aux(status);
    Aux(x);
    Aux(y);
}

/* int 33h function 3: the DOS driver's position and buttons */
static word DosPos(word *x, word *y)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = 3;
    (void) ghal_dos_int(0x33, &r);
    *x = (word) r.ecx;
    *y = (word) r.edx;
    return (word) r.ebx;
}

static Message Get(word *w)
{
    EventHandle ev;
    const word *p;
    dword size;
    Message m;
    int n;

    for (n = 0; n < 120 && !GeodeInfoQueue(q); n++)
	TimerSleep(1);
    if (!GeodeInfoQueue(q))
	return 0;
    ev = QueueGetMessage(q);
    m = ObjGetMessageInfo(ev, NULL);
    p = KernelEventParams(ev, &size);
    memset(w, 0, 3 * sizeof(word));
    memcpy(w, p, size < 3 * sizeof(word) ? size : 3 * sizeof(word));
    ObjFreeMessage(ev);
    return m;
}

/* the pointer as the input manager has it */
static sword lastX, lastY;

/* the pointer events until one moved; FALSE if none came */
static Boolean Moved(void)
{
    word w[3];
    Message m;

    while ((m = Get(w)) != 0)
	if (m == IM_META_MOUSE_PTR &&
	    ((sword) w[0] != lastX || (sword) w[1] != lastY)) {
	    lastX = (sword) w[0];
	    lastY = (sword) w[1];
	    return TRUE;
	}
    return FALSE;
}

static Boolean Btn(byte b, Boolean down)
{
    word w[3];
    Message m;

    while ((m = Get(w)) != 0)
	if (m == IM_META_MOUSE_BUTTON)
	    return (w[2] & 0x83) == (b | (down ? BI_PRESS : 0));
    return FALSE;
}

/* nothing more came: no button, no motion (the input manager sends the
 * pointer where it is again when the driver goes) */
static Boolean None(void)
{
    word w[3];
    Message m;
    Boolean none = TRUE;

    TimerSleep(10);
    while (GeodeInfoQueue(q)) {
	m = Get(w);
	if (m == IM_META_MOUSE_PTR && (sword) w[0] == lastX &&
	    (sword) w[1] == lastY)
	    continue;
	printf("  after: message %lu %u %u %04x\n", (unsigned long) m, w[0],
	       w[1], w[2]);
	none = FALSE;
    }
    return none;
}

static void Drain(void)
{
    word w[3];

    TimerSleep(5);
    while (GeodeInfoQueue(q))
	(void) Get(w);
}

/* a driver from SP_MOUSE_DRIVERS, its device tested and set */
static GeodeHandle Load(const char *name)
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
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DRE_TEST_DEVICE, &r));
    printf("%s: %s, %u buttons\n", name,
	   r.DR_ax == DP_PRESENT ? "present" : "not present",
	   ((MouseDriverInfo *) dis)->MDI_numButtons);
    CHECK(r.DR_ax == DP_PRESENT);
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DRE_SET_DEVICE, &r));
    Drain();
    return drv;
}

/* relative: the DOS driver's motion counters, through the monitor */
static void Relative(const char *name)
{
    GeodeHandle drv = Load(name);
    sword x0, y0;

    if (!drv)
	return;
    Packet(0x08, 6, 0);			/* right */
    CHECK(Moved());
    x0 = lastX;
    y0 = lastY;
    Packet(0x08, 4, 3);			/* right and up */
    CHECK(Moved());
    printf("%s: moved by %d,%d\n", name, lastX - x0, lastY - y0);
    CHECK(lastX > x0 && lastY < y0);
    Packet(0x09, 0, 0);			/* left down */
    CHECK(Btn(0, TRUE));
    Packet(0x08, 0, 0);
    CHECK(Btn(0, FALSE));
    Packet(0x0a, 0, 0);			/* right: GEOS button 2 */
    CHECK(Btn(2, TRUE));
    Packet(0x08, 0, 0);
    CHECK(Btn(2, FALSE));
    Drain();
    GeodeFreeDriver(drv);
    Packet(0x09, 5, 5);			/* the driver is gone */
    Packet(0x08, 0, 0);
    CHECK(None());
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    word w[3], dx, dy;
    Message m;
    int n;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GI3TOP");
    } else
	strcpy(top, "GI3TOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("SYSTEM/MOUSE/genmouse.geo", genmouse_geode, genmouse_geode_size);
    Put("SYSTEM/MOUSE/ctm.geo", ctm_geode, ctm_geode_size);
    Put("SYSTEM/MOUSE/ctmabs.geo", ctmabs_geode, ctmabs_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    q = GeodeAllocQueue();
    CHECK(ImGrabInput(ConstructOptr(q, 0)));

    Relative("genmouse.geo");
    Relative("ctm.geo");

    /* ctmabs: the DOS driver's position */
    drv = Load("ctmabs.geo");
    if (drv) {
	Packet(0x08, 20, 0);
	TimerSleep(5);
	(void) DosPos(&dx, &dy);
	for (n = 0; n < 20 && (m = Get(w)) != 0; n++)
	    if (m == IM_META_MOUSE_PTR && w[0] == dx && w[1] == dy)
		break;
	printf("ctmabs: DOS driver at %u,%u, GEOS at %u,%u\n", dx, dy,
	       w[0], w[1]);
	CHECK(m == IM_META_MOUSE_PTR && w[0] == dx && w[1] == dy);
	lastX = (sword) dx;
	lastY = (sword) dy;
	Packet(0x09, 0, 0);
	CHECK(Btn(0, TRUE));
	Packet(0x08, 0, 0);
	CHECK(Btn(0, FALSE));
	Drain();
	GeodeFreeDriver(drv);
	Packet(0x08, 5, 5);
	CHECK(None());
    }

    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
