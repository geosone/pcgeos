/*
 * test_photopc.c -- the camera library (Library/PhotoPC, photopc.lib)
 * over the C stream library (streamc) and the C serial driver in a booted
 * kernel, its COM1 a pseudo terminal of the host ([serial] device1).  The
 * far end, a thread at the pty's master, plays the camera: it answers the
 * init byte 0x00 with the signature 0x15 and every packet the library
 * sends with an ACK (0x06).  No real serial port and no camera is
 * touched.
 *   - PPCOpen finds the driver, opens COM1, gets the signature, changes
 *     the camera's and the port's speed (the far end sees the init byte
 *     and the speed packet); it fails for a bad speed;
 *   - PPCClose sends the close/speed command and gives the port back (the
 *     port opens again afterwards).
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <streamC.h>
#include <serialDr.h>
#include <Internal/strDrInt.h>
#include <Internal/streamDr.h>
#include <Internal/serialDrFn.h>
#include <heap.h>
#include <timer.h>
#include <pthread.h>
#include <photopc.h>

#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

extern const unsigned char stream_geode[], serial_geode[], streamc_geode[], photopc_geode[], ansic_geode[],
    math_geode[], ui_geode[];
extern const unsigned long stream_geode_size, serial_geode_size,
    streamc_geode_size, photopc_geode_size, ansic_geode_size,
    math_geode_size, ui_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static int master, slave;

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

enum { E_OPEN = 0, E_QUERY = 6, E_COUNT = 7, E_CLOSE = 9 };

/* the value of a camera register */
static long RegValue(int reg)
{
    switch (reg) {
    case 1: return 2;		/* resolution */
    case 7: return 1;		/* flash */
    case 10: return 7;		/* frames taken */
    case 11: return 20;		/* frames left */
    case 28: return 123456;	/* free memory */
    default: return 0;
    }
}

static volatile int stop, sawInit, packets;
static volatile int lastCmd, lastReg;

static void Out(const byte *p, size_t n)
{
    CHECK(write(master, p, n) == (ssize_t) n);
}

/* the camera's answer to a command packet (1b seq len16 data crc16): for
 * GETINT a data packet (03 00 len16 value crc16), else an ACK and the
 * "complete" byte 05 */
static void Command(const byte *data, unsigned len)
{
    static const byte ack = 0x06, complete = 0x05;

    packets++;
    lastCmd = len ? data[0] : -1;
    lastReg = len > 1 ? data[1] : -1;
    if (len && data[0] == 1) {
	byte pkt[10];
	unsigned crc = 0, i;

	pkt[0] = 0x03;
	pkt[1] = 0;
	pkt[2] = 4;
	pkt[3] = 0;
	for (i = 0; i < 4; i++) {
	    pkt[4 + i] = (byte) ((unsigned long) RegValue(lastReg) >> (8 * i));
	    crc += pkt[4 + i];
	}
	pkt[8] = (byte) crc;
	pkt[9] = (byte) (crc >> 8);
	Out(pkt, sizeof(pkt));
    } else {
	Out(&ack, 1);
	Out(&complete, 1);
    }
}

/* the camera: a byte parser over the pty's master */
static void *Camera(void *arg)
{
    byte pkt[160];
    unsigned have = 0, want = 0;
    int inPkt = 0;

    (void) arg;
    while (!stop) {
	byte c;
	ssize_t n = read(master, &c, 1);

	if (n <= 0) {
	    usleep(2000);
	    continue;
	}
	if (inPkt) {
	    pkt[have++] = c;
	    if (have == 3)
		want = 3 + (pkt[1] | (pkt[2] << 8)) + 2;
	    if (have >= 3 && have == want) {
		Command(pkt + 3, want - 5);
		inPkt = 0;
	    }
	} else if (c == 0x1b) {
	    inPkt = 1;	/* (seq, len16, data, crc16 follow) */
	    have = 0;
	    want = 0;
	} else if (c == 0) {
	    static const byte sig = 0x15;

	    sawInit++;
	    Out(&sig, 1);
	}
	/* (an ACK from the library is not answered) */
    }
    return NULL;
}

int main(int argc, char **argv)
{
    char ini[400], name[128], *slash;
    GeodeLoadError e;
    GeodeHandle lib, driver, sc, ansic;
    struct termios t;
    pthread_t th;
    void *iob = NULL;
    int (_pascal *open)(void **, word, void *, void *, word);
    void (_pascal *close)(void *, Boolean);
    int (_pascal *count)(void *, PPCFrame *);
    int (_pascal *query)(void *, PPCQueryStruct *);
    PPCFrame frames = 0;
    PPCQueryStruct pqs;
    word err;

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
    strcat(top, "PPTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/streamc.geo", streamc_geode, streamc_geode_size);
    Put("SYSTEM/photopc.geo", photopc_geode, photopc_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    /* the process is a client of ansic (malloc keeps its heap in the
     * client's private data; the application is one in the real system) */
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    sc = GeodeUseLibrary("streamc.geo", 0, 0, &e);
    CHECK(sc != 0);
    lib = GeodeUseLibrary("photopc.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("photopc.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    open = ProcGetLibraryEntry(lib, E_OPEN);
    close = ProcGetLibraryEntry(lib, E_CLOSE);
    count = ProcGetLibraryEntry(lib, E_COUNT);
    query = ProcGetLibraryEntry(lib, E_QUERY);

    /* a bad speed: no port is opened, the library says no */
    CHECK(open(&iob, SERIAL_COM1, NULL, NULL, 9) != 0);
    CHECK(pthread_create(&th, NULL, Camera, NULL) == 0);

    /* the camera answers: open (the signature, the speed command, the
     * read of register 1, the null to register 83), close */
    iob = NULL;
    CHECK(open(&iob, SERIAL_COM1, NULL, NULL, 1) == 0);
    CHECK(iob != NULL && sawInit == 1 && packets >= 3);
    if (iob) {
	int before;

	/* the frame count and the status registers */
	CHECK(count(iob, &frames) == 0 && frames == 7);
	memset(&pqs, 0, sizeof(pqs));
	CHECK(query(iob, &pqs) == 0);
	CHECK(pqs.PPCQ_resolution == 2 && pqs.PPCQ_flash == 1 &&
	      pqs.PPCQ_framesTaken == 7 && pqs.PPCQ_framesLeft == 20 &&
	      pqs.PPCQ_freeMemory == 123456);
	before = packets;

	close(iob, TRUE);
	CHECK(packets > before && lastCmd == 2);	/* the action */
    }

    /* the port was given back: the stream library opens it again */
    driver = sc;
    CHECK(driver != 0);
    if (driver) {
	StreamError (*sopen)(Handle, SerialUnit, StreamOpenFlags, word, word,
			     word);
	StreamError (*sclose)(Handle, SerialUnit, StreamLingerMode);
	Handle (*load)(void);
	Handle d;

	sopen = ProcGetLibraryEntry(driver, 15);
	sclose = ProcGetLibraryEntry(driver, 16);
	load = ProcGetLibraryEntry(driver, 30);
	d = load();
	CHECK(d != 0);
	err = d ? sopen(d, SERIAL_COM1, STREAM_OPEN_NO_BLOCK, 64, 64, 0) : 1;
	CHECK(err == 0);
	if (!err)
	    CHECK(sclose(d, SERIAL_COM1, STREAM_DISCARD) == 0);
    }

    stop = 1;
    pthread_join(th, NULL);
    printf("%s (%d failures; init %d, packets %d)\n",
	   fails ? "FAILED" : "passed", fails, sawInit, packets);
    return fails != 0;
}
