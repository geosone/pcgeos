/*
 * test_streamc.c -- the C Stream Driver Library (Library/StreamC,
 * streamc.lib) over the C serial driver (Driver/Stream/Serial) in a
 * booted kernel, its COM1 a pseudo terminal of the host ([serial]
 * device1; the test is the far end, at the master): no real serial port is
 * touched.  The routines are called through the library's entries
 * (ProcGetLibraryEntry, the order of streamc32.gp):
 *   - SerialLoadDriver, the device map (COM1, COM3), SerialStatPort,
 *     the errors of a missing and a busy port;
 *   - SerialOpen, SerialSetFormat / SerialGetFormat, SerialSetModem /
 *     SerialGetModem, SerialSetNotify (the modem status, once asked);
 *   - StreamWrite, StreamWriteByte (seen at the far end), StreamRead (a
 *     short read: the count and STREAM_SHORT_READ_WRITE), StreamReadByte,
 *     StreamQuery, a data notifier with a threshold
 *     (StreamSetDataRoutineNotify) and StreamSetNoNotify, StreamFlush;
 *   - DriverCallEntryPoint with the registers of a driver call;
 *   - SerialClose with STREAM_LINGER sends what is left.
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

#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

extern const unsigned char stream_geode[], serial_geode[], streamc_geode[];
extern const unsigned long stream_geode_size, serial_geode_size,
    streamc_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

/* the entries, in the order of streamc32.gp */
enum {
    E_DRIVERCALL, E_GETDEVICEMAP, E_STREAMOPEN, E_STREAMCLOSE, E_SETNOTIFY,
    E_GETERROR, E_SETERROR, E_FLUSH, E_SETTHRESHOLD, E_READ, E_READBYTE,
    E_WRITE, E_WRITEBYTE, E_QUERY, E_ESCLOAD, E_SEROPEN, E_SERCLOSE,
    E_SERSETNOTIFY, E_SERFLUSH, E_SETFORMAT, E_GETFORMAT, E_SETMODEM,
    E_GETMODEM, E_OPENFORDRIVER, E_SETFLOW, E_DEFINEPORT, E_STATPORT,
    E_CLOSENORESET, E_MSGNOTIFY, E_NONOTIFY, E_LOADDRIVER, E_ROUTINENOTIFY,
    E_DATANOTIFY
};

static GeodeHandle lib;
#define ENTRY(n)	ProcGetLibraryEntry(lib, (n))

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

static size_t FarRead(byte *buf, size_t want, word ticks)
{
    size_t got = 0;

    while (got < want) {
	ssize_t n = read(master, buf + got, want - got);

	if (n > 0) {
	    got += (size_t) n;
	    continue;
	}
	if (!ticks--)
	    break;
	TimerSleep(1);
    }
    return got;
}

static void FarWrite(const void *p, size_t n)
{
    CHECK(write(master, p, n) == (ssize_t) n);
}

static volatile word dataCalls, dataCount, dataSeen;

static void DataNotify(word data, word count, word side)
{
    if (side == (word) STREAM_READ) {
	dataCalls++;
	dataCount = count;
	dataSeen = data;
    }
}

int main(int argc, char **argv)
{
    char ini[400], name[128], *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    struct termios t;
    byte buf[64];
    word n, err, map, level;
    SerialModemStatus st;
    byte b, mode, modem;
    SerialFormat fmt;
    SerialBaud baud;
    DriverPassParams pp;
    DriverReturnParams rp;
    Handle (*loadDriver)(void);
    StreamError (*open)(Handle, SerialUnit, StreamOpenFlags, word, word, word);
    StreamError (*close)(Handle, SerialUnit, StreamLingerMode);
    StreamError (*getMap)(Handle, word *);
    StreamError (*statPort)(Handle, SerialUnit, word *, Boolean *);
    StreamError (*setFormat)(Handle, SerialUnit, SerialFormat, SerialMode,
			     SerialBaud);
    StreamError (*getFormat)(Handle, SerialUnit, SerialFormat *, SerialMode *,
			     SerialBaud *);
    StreamError (*setModem)(Handle, SerialUnit, SerialModem);
    StreamError (*getModem)(Handle, SerialUnit, SerialModem *);
    StreamError (*serNotify)(Handle, StreamToken, SerialModemStatus *);
    StreamError (*write)(Handle, StreamToken, StreamBlocker, word, byte *,
			 word *);
    StreamError (*writeByte)(Handle, StreamToken, StreamBlocker, byte);
    StreamError (*read)(Handle, StreamToken, StreamBlocker, word, byte *,
			word *);
    StreamError (*readByte)(Handle, StreamToken, StreamBlocker, byte *);
    StreamError (*query)(Handle, StreamToken, StreamRoles, word *);
    StreamError (*dataNotify)(Handle, StreamToken, StreamNotifyType, word,
			      StreamGeneralNotifyRoutine *, word);
    StreamError (*noNotify)(Handle, StreamToken, StreamNotifyType);
    StreamError (*flush)(Handle, StreamToken);
    void (*driverCall)(Handle, word, DriverPassParams *, DriverReturnParams *);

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
    snprintf(ini, sizeof(ini),
	     "[serial]\r\ndevice1 = %s\r\ndevice3 = %s.none\r\n", name, name);

    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "SCTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("SYSTEM/streamc.geo", streamc_geode, streamc_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("streamc.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("streamc.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    loadDriver = ENTRY(E_LOADDRIVER);
    open = ENTRY(E_SEROPEN);
    close = ENTRY(E_SERCLOSE);
    getMap = ENTRY(E_GETDEVICEMAP);
    statPort = ENTRY(E_STATPORT);
    setFormat = ENTRY(E_SETFORMAT);
    getFormat = ENTRY(E_GETFORMAT);
    setModem = ENTRY(E_SETMODEM);
    getModem = ENTRY(E_GETMODEM);
    serNotify = ENTRY(E_SERSETNOTIFY);
    write = ENTRY(E_WRITE);
    writeByte = ENTRY(E_WRITEBYTE);
    read = ENTRY(E_READ);
    readByte = ENTRY(E_READBYTE);
    query = ENTRY(E_QUERY);
    dataNotify = ENTRY(E_DATANOTIFY);
    noNotify = ENTRY(E_NONOTIFY);
    flush = ENTRY(E_FLUSH);
    driverCall = ENTRY(E_DRIVERCALL);

    /* the driver, its ports */
    drv = loadDriver();
    CHECK(drv != 0);
    if (!drv)
	return 1;
    CHECK(getMap(drv, &map) == 0 && map == ((1 << SERIAL_COM1) |
					     (1 << SERIAL_COM3)));
    CHECK(statPort(drv, SERIAL_COM1, &level, (Boolean *) &b) == 0);
    CHECK(open(drv, SERIAL_COM2, STREAM_OPEN_NO_BLOCK, 64, 64, 0) ==
	  STREAM_NO_DEVICE);
    CHECK(open(drv, SERIAL_COM1, STREAM_OPEN_NO_BLOCK, 256, 256, 0) == 0);
    CHECK(open(drv, SERIAL_COM1, STREAM_OPEN_NO_BLOCK, 256, 256, 0) ==
	  STREAM_DEVICE_IN_USE);
    CHECK(read(drv, SERIAL_COM3, STREAM_NO_BLOCK, 1, buf, &n) != 0);

    /* format and modem */
    CHECK(setFormat(drv, SERIAL_COM1, (SERIAL_PARITY_NONE << SERIAL_FORMAT_PARITY_OFFSET) |
		    (SERIAL_LENGTH_8 << SERIAL_FORMAT_LENGTH_OFFSET), SM_RAW, SB_19200) == 0);
    CHECK(getFormat(drv, SERIAL_COM1, &fmt, &mode, &baud) == 0);
    CHECK(fmt == ((SERIAL_PARITY_NONE << SERIAL_FORMAT_PARITY_OFFSET) |
		    (SERIAL_LENGTH_8 << SERIAL_FORMAT_LENGTH_OFFSET)));
    CHECK(mode == SM_RAW && baud == SB_19200);
    CHECK(setModem(drv, SERIAL_COM1, SMC_RTS | SMC_DTR) == 0);
    CHECK(getModem(drv, SERIAL_COM1, &modem) == 0 &&
	  (modem & (SMC_RTS | SMC_DTR)) == (SMC_RTS | SMC_DTR));
    CHECK(serNotify(drv, 1, &st) == STREAM_NO_DEVICE);	/* (odd) */
    CHECK(serNotify(drv, SERIAL_COM1, &st) == 0);

    /* writing: what the far end gets */
    CHECK(write(drv, SERIAL_COM1, STREAM_BLOCK, 11, (byte *) "hello world",
		&n) == 0 && n == 11);
    CHECK(writeByte(drv, SERIAL_COM1, STREAM_BLOCK, '!') == 0);
    CHECK(FarRead(buf, 12, 120) == 12 && !memcmp(buf, "hello world!", 12));

    /* reading: a short read, a byte, the count */
    FarWrite("abcdef", 6);
    TimerSleep(10);
    CHECK(query(drv, SERIAL_COM1, STREAM_READ, &n) == 0 && n == 6);
    err = read(drv, SERIAL_COM1, STREAM_NO_BLOCK, 10, buf, &n);
    CHECK(err == 0 && n == 6 && !memcmp(buf, "abcdef", 6));
    FarWrite("xyz", 3);
    TimerSleep(10);
    CHECK(readByte(drv, SERIAL_COM1, STREAM_NO_BLOCK, &b) == 0 && b == 'x');
    CHECK(flush(drv, SERIAL_COM1) == 0);
    err = query(drv, SERIAL_COM1, STREAM_READ, &n);
    /* (a flush is the output side: "yz" is still to read) */
    CHECK(err == 0 && n == 2);

    /* a data notifier with a threshold, then none */
    dataCalls = 0;
    CHECK(dataNotify(drv, SERIAL_COM1, SNT_READER, 0x1234, DataNotify, 4) == 0);
    FarWrite("12", 2);
    TimerSleep(10);
    FarWrite("345", 3);
    TimerSleep(10);
    CHECK(dataCalls >= 1 && dataCount >= 4 && dataSeen == 0x1234);
    CHECK(noNotify(drv, SERIAL_COM1, SNT_READER | (SNE_DATA << SNT_EVENT_OFFSET)) == 0);
    err = read(drv, SERIAL_COM1, STREAM_NO_BLOCK, 10, buf, &n);
    CHECK(err == 0 && n == 7);

    /* a driver call by the register structure: the device map */
    memset(&pp, 0, sizeof(pp));
    memset(&rp, 0, sizeof(rp));
    driverCall(drv, DR_STREAM_GET_DEVICE_MAP, &pp, &rp);
    CHECK(!(rp.flags & CPU_CARRY) && rp.ax == map);

    /* a lingering close sends what is left */
    CHECK(write(drv, SERIAL_COM1, STREAM_BLOCK, 7, (byte *) "bye bye", &n) == 0);
    CHECK(close(drv, SERIAL_COM1, STREAM_LINGER) == 0);
    CHECK(FarRead(buf, 7, 120) == 7 && !memcmp(buf, "bye bye", 7));
    CHECK(open(drv, SERIAL_COM1, STREAM_OPEN_NO_BLOCK, 64, 64, 0) == 0);
    CHECK(close(drv, SERIAL_COM1, STREAM_DISCARD) == 0);

    (void) err;
    GeodeFreeDriver(drv);

    printf("%s (%d failures)\n", fails ? "FAILED" : "passed", fails);
    return fails != 0;
}
