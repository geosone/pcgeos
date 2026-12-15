/*
 * test_sermouse.c -- the serial mouse drivers (Driver/Mouse: MSSer,
 * LogiSer, MSys on mouseSerCommon.c) in a booted kernel, on the C serial
 * driver whose COM1 is a pseudo terminal of the host ([serial] device1);
 * the test is the mouse, at the master.  No real serial port is touched.
 *
 * Each driver is loaded from SP_MOUSE_DRIVERS, tested and set, its
 * output a queue of our own (DR_MOUSE_CHANGE_OUTPUT: the raw MSG_IM_*
 * messages), and fed packets:
 *   - msser: the Microsoft 3-byte packets (7 bits, the top bits of the
 *     deltas in the first byte); a byte out of step skipped; no test of
 *     the device (DP_CANT_TELL);
 *   - logiser: the test of the device answered ('s' -> a status byte at
 *     9600 baud), the format and rate sent ('S', 'M'), MM Series packets
 *     (sign bits, y up), the report rate ('J'..'O');
 *   - msys: the 5-byte Mouse Systems packets (both pairs of deltas
 *     added, y up, buttons 0 = down);
 *   - DR_EXIT closes the port: no more events.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/mouseDr.h>
#include <Internal/im.h>
#include <input.h>
#include <timer.h>

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <pty.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

extern const unsigned char stream_geode[], serial_geode[];
extern const unsigned long stream_geode_size, serial_geode_size;
extern const unsigned char msser_geode[], logiser_geode[], msys_geode[],
    gazelle_geode[], scripen_geode[];
extern const unsigned long msser_geode_size, logiser_geode_size,
    msys_geode_size, gazelle_geode_size, scripen_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static QueueHandle q;
static DriverInfoStruct *dis;
static int master = -1, slave = -1;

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

/* the mouse sends */
static void Send(const byte *b, int n)
{
    CHECK(write(master, b, n) == n);
}

/* what the driver sent to the mouse, within a second */
static int Received(byte *buf, int max)
{
    int n = 0, i, r;

    for (i = 0; i < 100 && n < max; i++) {
	r = (int) read(master, buf + n, max - n);
	if (r > 0)
	    n += r;
	else
	    usleep(10000);
    }
    return n;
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

static Boolean None(void)
{
    TimerSleep(15);
    return !GeodeInfoQueue(q);
}

static Boolean Motion(sword x, sword y)
{
    word w[3];

    return Get(w) == MSG_IM_PTR_CHANGE && (sword) w[0] == x &&
	(sword) w[1] == y;
}

static Boolean Btn(byte b, Boolean down)
{
    word w[3];

    return Get(w) == MSG_IM_BUTTON_CHANGE &&
	(w[2] & 0xff) == (b | (down ? BI_PRESS : 0));
}

/* logiser's status request answered from a thread of the host, as the
 * driver waits for it */
static void *Answer(void *arg)
{
    byte b;
    int i;

    (void) arg;
    for (i = 0; i < 300; i++) {
	if (read(master, &b, 1) == 1 && b == 's') {
	    b = 0x4f;			/* a status byte, the mode bit on */
	    (void) write(master, &b, 1);
	    return NULL;
	}
	usleep(10000);
    }
    return NULL;
}

static GeodeHandle Load(const char *name, word *present)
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
    *present = (word) r.DR_ax;
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DRE_SET_DEVICE, &r));
    return drv;
}

int main(int argc, char **argv)
{
    char ini[400], name[128], *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;
    struct termios t;
    pthread_t th;
    word present;
    byte buf[16];

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (openpty(&master, &slave, name, NULL, NULL) != 0) {
	printf("FAIL: no pseudo terminal (%s)\n", strerror(errno));
	return 1;
    }
    CHECK(tcgetattr(slave, &t) == 0);
    cfmakeraw(&t);
    CHECK(tcsetattr(slave, TCSANOW, &t) == 0);
    (void) fcntl(master, F_SETFL, fcntl(master, F_GETFL) | O_NONBLOCK);
    snprintf(ini, sizeof(ini), "[serial]\r\ndevice1 = %s\r\n", name);

    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "GSMTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("SYSTEM/MOUSE/msser.geo", msser_geode, msser_geode_size);
    Put("SYSTEM/MOUSE/logiser.geo", logiser_geode, logiser_geode_size);
    Put("SYSTEM/MOUSE/msys.geo", msys_geode, msys_geode_size);
    Put("SYSTEM/MOUSE/gazelle.geo", gazelle_geode, gazelle_geode_size);
    Put("SYSTEM/MOUSE/scripen.geo", scripen_geode, scripen_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    q = GeodeAllocQueue();

    /* msser: 1 L R Y7 Y6 X7 X6, then X5-X0, Y5-Y0 */
    drv = Load("msser.geo", &present);
    if (!drv)
	return 1;
    CHECK(present == DP_CANT_TELL);
    CHECK(((MouseDriverInfo *) dis)->MDI_numButtons == 2);
    {
	static const byte p1[] = { 0x05, 0x60 | 0x0c, 0x05, 0x3d };
	static const byte p2[] = { 0x40, 0x00, 0x00 };
	static const byte p3[] = { 0x50, 0x00, 0x00, 0x43, 0x3f, 0x00 };
	Send(p1, sizeof(p1));		/* out of step, then left down,
					 * 5 right, 3 up */
	CHECK(Motion(5, -3));
	CHECK(Btn(0, TRUE));
	Send(p2, sizeof(p2));
	CHECK(Btn(0, FALSE));
	Send(p3, sizeof(p3));		/* right down, up; 1 left */
	CHECK(Btn(2, TRUE));
	CHECK(Motion(-1, 0));
	CHECK(Btn(2, FALSE));
    }
    GeodeFreeDriver(drv);
    {
	static const byte p[] = { 0x60, 0x01, 0x01 };
	Send(p, sizeof(p));
	CHECK(None());
    }

    /* logiser: found at 9600 baud, told 'S' and 'M' */
    (void) Received(buf, sizeof(buf));
    CHECK(pthread_create(&th, NULL, Answer, NULL) == 0);
    drv = Load("logiser.geo", &present);
    pthread_join(th, NULL);
    if (!drv)
	return 1;
    CHECK(present == DP_PRESENT);
    CHECK(((MouseDriverInfo *) dis)->MDI_numButtons == 3);
    CHECK(Received(buf, 2) == 2 && buf[0] == 'S' && buf[1] == 'M');
    {
	/* 1 0 0 SX SY L M R: left down, 5 right, 3 north */
	static const byte p1[] = { 0x9c, 0x05, 0x03 };
	static const byte p2[] = { 0x82, 0x02, 0x04 };	/* middle; 2 left,
							 * 4 south */
	static const byte p3[] = { 0x98, 0x00, 0x00 };
	Send(p1, sizeof(p1));
	CHECK(Motion(5, -3));
	CHECK(Btn(0, TRUE));
	Send(p2, sizeof(p2));
	CHECK(Motion(-2, 4));
	CHECK(Btn(0, FALSE));
	CHECK(Btn(1, TRUE));
	Send(p3, sizeof(p3));
	CHECK(Btn(1, FALSE));
    }
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DR_MOUSE_GET_RATES, &r) && r.DR_cx == 8);
    memset(&r, 0, sizeof(r));
    r.DR_cx = 60;
    CHECK(!DriverCall(dis, DR_MOUSE_SET_RATE, &r) && r.DR_cx == 70);
    CHECK(Received(buf, 1) == 1 && buf[0] == 'M');
    GeodeFreeDriver(drv);

    /* msys: sync (buttons 0 = down), x1, y1, x2, y2 */
    drv = Load("msys.geo", &present);
    if (!drv)
	return 1;
    CHECK(present == DP_CANT_TELL);
    {
	static const byte p1[] = { 0x01, 0x83, 0x02, 0x01, 0x03, 0x02 };
	static const byte p2[] = { 0x86, 0x00, 0x00, 0xff, 0xff };
	static const byte p3[] = { 0x87, 0x00, 0x00, 0x00, 0x00 };
	Send(p1, sizeof(p1));		/* out of step, then left down,
					 * 5 right, 3 up */
	CHECK(Motion(5, -3));
	CHECK(Btn(0, TRUE));
	Send(p2, sizeof(p2));		/* left up, right down; 1 left,
					 * 1 down */
	CHECK(Motion(-1, 1));
	CHECK(Btn(0, FALSE));
	CHECK(Btn(2, TRUE));
	Send(p3, sizeof(p3));
	CHECK(Btn(2, FALSE));
    }
    GeodeFreeDriver(drv);
    {
	static const byte p[] = { 0x83, 0x01, 0x01, 0x01, 0x01 };
	Send(p, sizeof(p));
	CHECK(None());
    }

    /* gazelle: 5-byte packets, sync+near+tip, X lo/hi, Y lo/hi of 7 bits;
     * the pad is rotated and calibrated by the defaults of geos.ini
     * (offsets 672, 752; scales 7.125, 7.4) */
    (void) Received(buf, sizeof(buf));
    drv = Load("gazelle.geo", &present);
    if (!drv)
	return 1;
    CHECK(present == DP_PRESENT);
    CHECK(((MouseDriverInfo *) dis)->MDI_numButtons == 2);
    {
	static const byte p1[] = { 0x01, 0xc1, 0x62, 0x08, 0x69, 0x0a };
	static const byte p2[] = { 0xc0, 0x62, 0x08, 0x69, 0x0a };
	Send(p1, sizeof(p1));		/* a byte out of step, then the pen
					 * down at digitizer (1122, 1385) */
	CHECK(Motion(155, 269));
	CHECK(Btn(0, TRUE));
	Send(p2, sizeof(p2));		/* near, no tip: the pen up */
	CHECK(Btn(0, FALSE));
    }
    GeodeFreeDriver(drv);

    /* scripen: "LF xxxxx , yyyyy , b" in ASCII; y scaled by 0.616; the
     * digitizer set up with its commands, the rate with "R1=n" */
    (void) Received(buf, sizeof(buf));
    drv = Load("scripen.geo", &present);
    if (!drv)
	return 1;
    CHECK(present == DP_PRESENT);
    CHECK(((MouseDriverInfo *) dis)->MDI_numButtons == 1);
    {
	char junk[200];

	(void) Received((byte *) junk, sizeof(junk));	/* initBlock */
    }
    {
	static const byte p1[] = "xx\n00123,00456,1";
	static const byte p2[] = "\n00123,00456,0";
	static const byte p3[] = "\n00123,00456,0\n00x";
	Send(p1, sizeof(p1) - 1);
	CHECK(Motion(123, 280));
	CHECK(Btn(0, TRUE));
	Send(p2, sizeof(p2) - 1);
	CHECK(Btn(0, FALSE));
	Send(p3, sizeof(p3) - 1);	/* up again: nothing; a bad digit */
	CHECK(None());
    }
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DR_MOUSE_GET_RATES, &r) && r.DR_cx == 8);
    memset(&r, 0, sizeof(r));
    r.DR_cx = 60;
    CHECK(!DriverCall(dis, DR_MOUSE_SET_RATE, &r) && r.DR_cx == 75);
    CHECK(Received(buf, 6) == 6 && memcmp(buf, "R1=5\r\n", 6) == 0);
    GeodeFreeDriver(drv);

    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
