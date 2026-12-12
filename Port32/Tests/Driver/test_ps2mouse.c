/*
 * test_ps2mouse.c -- the PS/2 mouse drivers of dos32 (Driver/Mouse:
 * PS2/ps2.c, imps2/imps2.c on mousePS2Bios.c) in the C kernel, on the
 * PC's keyboard controller.
 *
 * The test boots, loads ps2.geo and then imps2.geo from SP_MOUSE_DRIVERS,
 * tests and sets the device (the mouse of the PC: qemu's is an
 * IntelliMouse), makes a queue of its own the driver's output
 * (DR_MOUSE_CHANGE_OUTPUT: the raw MSG_IM_* messages) and writes the
 * mouse's packets into the 8042's output buffer as if the mouse had sent
 * them (command d3h): a real IRQ 12.  It checks
 *   - the motion (y up in the packet, down for GEOS), the buttons (left
 *     0, middle 1, right 2), a packet whose signs do not match or that
 *     overflowed dropped, a byte out of step skipped;
 *   - the report rates (DR_MOUSE_GET_RATES, DR_MOUSE_SET_RATE);
 *   - imps2: the 4-byte packets, the wheel (> 0 down), the middle button
 *     as a double press of the left one;
 *   - DR_EXIT: no more events.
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

extern const unsigned char ps2_geode[];
extern const unsigned long ps2_geode_size;
extern const unsigned char imps2_geode[];
extern const unsigned long imps2_geode_size;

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

/* a byte of the mouse, into the 8042's output buffer (d3h) */
static void Aux(byte b)
{
    long n;

    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 2); n++)
	;
    ghal_io_out8(0x64, 0xd3);
    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 2); n++)
	;
    ghal_io_out8(0x60, b);
    /* until the interrupt took it */
    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 1); n++)
	;
    CHECK(!(ghal_io_in8(0x64) & 1));
}

/* a byte of the mouse once the driver is gone: the interrupt for the
 * mouse is off, the byte is taken back */
static void AuxOff(byte b)
{
    long n;

    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 2); n++)
	;
    ghal_io_out8(0x64, 0xd3);
    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 2); n++)
	;
    ghal_io_out8(0x60, b);
    TimerSleep(2);
    if (ghal_io_in8(0x64) & 1)
	(void) ghal_io_in8(0x60);
}

static void Packet(byte status, byte x, byte y)
{
    Aux(status);
    Aux(x);
    Aux(y);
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

/* nothing came */
static Boolean None(void)
{
    TimerSleep(10);
    return !GeodeInfoQueue(q);
}

static Boolean Motion(sword x, sword y)
{
    word w[3];

    return Get(w) == MSG_IM_PTR_CHANGE && (sword) w[0] == x &&
	(sword) w[1] == y && !(w[2] & (PI_absX | PI_absY));
}

static Boolean Btn(byte b, Boolean down)
{
    word w[3];

    return Get(w) == MSG_IM_BUTTON_CHANGE &&
	(w[2] & 0xff) == (b | (down ? BI_PRESS : 0));
}

/* a driver from SP_MOUSE_DRIVERS, its device tested and set, its output
 * our queue */
static GeodeHandle Load(const char *name, Boolean *present)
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
    r.DR_bx = q;
    CHECK(!DriverCall(dis, DR_MOUSE_CHANGE_OUTPUT, &r));
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DRE_TEST_DEVICE, &r));
    *present = r.DR_ax == DP_PRESENT;
    printf("%s: %s\n", name, *present ? "present" : "not present");
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DRE_SET_DEVICE, &r));
    return drv;
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;
    Boolean present;
    word w[3];

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GPSTOP");
    } else
	strcpy(top, "GPSTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("SYSTEM/MOUSE/ps2.geo", ps2_geode, ps2_geode_size);
    Put("SYSTEM/MOUSE/imps2.geo", imps2_geode, imps2_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    q = GeodeAllocQueue();

    /* ps2.geo: 3-byte packets */
    drv = Load("ps2.geo", &present);
    if (!drv)
	return 1;
    CHECK(present);
    CHECK(((MouseDriverInfo *) dis)->MDI_numButtons == 2);
    Packet(0x09, 5, 3);			/* left down, right and up */
    CHECK(Motion(5, -3));
    CHECK(Btn(0, TRUE));
    Packet(0x08, 0, 0);
    CHECK(Btn(0, FALSE));
    Packet(0x0a, 0, 0);			/* right: GEOS button 2 */
    CHECK(Btn(2, TRUE));
    Packet(0x0c, 0, 0);			/* middle (1) down, right up */
    CHECK(Btn(1, TRUE));
    CHECK(Btn(2, FALSE));
    Packet(0x08, 0, 0);
    CHECK(Btn(1, FALSE));
    Packet(0x38, 0xfb, 0xfe);		/* left and down */
    CHECK(Motion(-5, 2));
    Packet(0x08, 0xfb, 0);		/* the sign does not match */
    Packet(0x48, 7, 0);			/* overflow */
    CHECK(None());
    Aux(0x00);				/* out of step: skipped */
    Packet(0x08, 1, 0);
    CHECK(Motion(1, 0));
    /* the rates */
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DR_MOUSE_GET_RATES, &r) && r.DR_cx == 8 &&
	  ((const byte *) r.DR_esDi)[3] == 60);
    memset(&r, 0, sizeof(r));
    r.DR_cx = 50;
    CHECK(!DriverCall(dis, DR_MOUSE_SET_RATE, &r) && r.DR_cx == 60);
    Packet(0x08, 2, 0);			/* still on */
    CHECK(Motion(2, 0));
    GeodeFreeDriver(drv);
    AuxOff(0x09);			/* off */
    AuxOff(1);
    AuxOff(1);
    CHECK(None());

    /* imps2.geo: 4-byte packets, the wheel */
    drv = Load("imps2.geo", &present);
    if (!drv)
	return 1;
    CHECK(present);
    CHECK(((MouseDriverInfo *) dis)->MDI_numButtons == 3);
    Packet(0x28, 3, 0xff);		/* right and down */
    Aux(0x01);				/* the wheel: down */
    CHECK(Motion(3, 1));
    CHECK(Get(w) == MSG_IM_MOUSE_WHEEL_VERTICAL && (w[1] >> 8) == 1);
    Packet(0x08, 0, 0);
    Aux(0xfe);				/* up twice */
    CHECK(Get(w) == MSG_IM_MOUSE_WHEEL_VERTICAL &&
	  (sbyte) (w[1] >> 8) == -2);
    Packet(0x0c, 0, 0);			/* middle: a double press */
    Aux(0);
    CHECK(Btn(0, TRUE));
    CHECK(Btn(0, FALSE));
    Packet(0x08, 0, 0);
    Aux(0);
    CHECK(Btn(0, TRUE));
    CHECK(Btn(0, FALSE));
    Packet(0x0a, 0, 0);			/* right */
    Aux(0);
    CHECK(Btn(2, TRUE));
    Packet(0x08, 0, 0);
    Aux(0);
    CHECK(Btn(2, FALSE));
    CHECK(None());
    GeodeFreeDriver(drv);
    AuxOff(0x09);
    AuxOff(1);
    AuxOff(1);
    AuxOff(0);
    CHECK(None());

    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
