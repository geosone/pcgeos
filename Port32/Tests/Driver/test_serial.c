/*
 * test_serial.c -- the serial driver (Driver/Stream/Serial, C) in a
 * booted kernel, its COM1 a pseudo terminal of the host ([serial]
 * device1 = the pty's slave; the test is the far end, at the master).
 * No real serial port is touched.
 *   - the ports: the device map has COM1 and COM3 (device3, a path that
 *     is not there: it fails at the open); STAT_PORT;
 *   - open; set and get the format (the pty's speed follows); the
 *     modem control lines (DTR, RTS) and a modem notifier (a pty has no
 *     modem inputs: GHAL gives CTS, DSR, DCD up);
 *   - write: short, and longer than the buffer, byte for byte at the far
 *     end; WRITE_BYTE;
 *   - read: a reader data notifier with a threshold, called once the
 *     bytes are there; READ, READ_BYTE, QUERY;
 *   - software flow control (SM_RARE): an XOFF from the far end stops
 *     the output, an XON restarts it; the input filling up to the
 *     high-water mark sends an XOFF, reading it empty an XON;
 *   - raw mode passes XON and XOFF as data; rare mode with flow control
 *     enabled again (DR_SERIAL_ENABLE_FLOW_CONTROL) obeys them;
 *   - a passive open: preempted at once by the active open, running
 *     again when the active port closes (told to its notifier), reading
 *     what comes; GET_PASSIVE_STATE;
 *   - the media of a port; SET_BUFFER_SIZE keeps the data;
 *   - a close with STREAM_LINGER sends what is left.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/strDrInt.h>
#include <Internal/serialDrFn.h>
#include <serialDr.h>
#include <medium.h>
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

extern const unsigned char stream_geode[], serial_geode[];
extern const unsigned long stream_geode_size, serial_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static DriverInfoStruct *dis;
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

static Boolean Call(word fn, DriverRegs *r)
{
    return DriverCall(dis, fn, r);
}

static void Clear(DriverRegs *r, word unit)
{
    memset(r, 0, sizeof(*r));
    r->DR_bx = unit;
}

/* ------------------------------------------------------------ far end */

/* what the far end got within ticks (want bytes at most) */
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

/* the far end hears nothing for a while */
static Boolean FarQuiet(word ticks)
{
    byte b;

    return FarRead(&b, 1, ticks) == 0;
}

/* ------------------------------------------------------------ the port */

static Boolean Open(word unit, word in, word out, word *err)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = STREAM_OPEN_NO_BLOCK;
    r.DR_cx = in;
    r.DR_dx = out;
    if (Call(DR_STREAM_OPEN, &r)) {
	*err = (word) r.DR_ax;
	return TRUE;
    }
    *err = 0;
    return FALSE;
}

static void Close(word unit, Boolean linger)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = linger ? (dword) (word) STREAM_LINGER : STREAM_DISCARD;
    CHECK(!Call(DR_STREAM_CLOSE, &r));
}

static void SetFormat(word unit, byte format, byte mode, word baud)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = (dword) (format | (mode << 8));
    r.DR_cx = baud;
    CHECK(!Call(DR_SERIAL_SET_FORMAT, &r));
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

static word Read(word unit, void *p, word n)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = STREAM_NO_BLOCK;
    r.DR_cx = n;
    r.DR_dsSi = p;
    (void) Call(DR_STREAM_READ, &r);
    return (word) r.DR_cx;
}

/* bytes to read (STREAM_READ) or room (STREAM_WRITE) */
static word Query(word unit, sword side)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = (dword) side;
    CHECK(!Call(DR_STREAM_QUERY, &r));
    return (word) r.DR_ax;
}

/* read until n bytes are there (within ticks) */
static word ReadAll(word unit, byte *p, word n, word ticks)
{
    word got = 0;

    while (got < n) {
	got = (word) (got + Read(unit, p + got, (word) (n - got)));
	if (got >= n || !ticks--)
	    break;
	TimerSleep(1);
    }
    return got;
}

static void SetRoutine(word unit, word type, void *fn, word data)
{
    DriverRegs r;

    Clear(&r, unit);
    r.DR_ax = type;
    r.DR_farPtr = fn;
    r.DR_bp = data;
    CHECK(!Call(DR_STREAM_SET_NOTIFY, &r));
}

/* ------------------------------------------------------------ notifiers */

static volatile word dataCalls, dataCount, modemCalls, modemStatus;
static volatile word passiveCalls, passiveStatus, passiveData;

static void _pascal DataNotify(word data, word count, word side)
{
    (void) data;
    if (side == (word) STREAM_READ) {
	dataCalls++;
	dataCount = count;
    }
}

static void _pascal ModemNotify(word data, word status, word side)
{
    (void) data;
    (void) side;
    modemCalls++;
    modemStatus = status;
}

static void _pascal PassiveNotify(word data, word status, word side)
{
    (void) side;
    passiveCalls++;
    passiveStatus = status;
    passiveData = data;
}

static Boolean WaitFor(volatile word *v, word value, word ticks)
{
    while (*v < value && ticks--)
	TimerSleep(1);
    return *v >= value;
}

/* ------------------------------------------------------------ tests */

static void TestFormatAndModem(void)
{
    DriverRegs r;
    struct termios t;

    SetFormat(SERIAL_COM1, SERIAL_LENGTH_8, SM_RAW, SB_19200);
    Clear(&r, SERIAL_COM1);
    CHECK(!Call(DR_SERIAL_GET_FORMAT, &r));
    CHECK((byte) r.DR_ax == SERIAL_LENGTH_8);
    CHECK((byte) (r.DR_ax >> 8) == SM_RAW);
    CHECK((word) r.DR_cx == SB_19200);
    CHECK(tcgetattr(slave, &t) == 0 && cfgetospeed(&t) == B19200);
    CHECK((t.c_cflag & CSIZE) == CS8 && !(t.c_cflag & PARENB));

    /* 7 bits, even parity, two stop bits */
    SetFormat(SERIAL_COM1, SERIAL_LENGTH_7 | (SERIAL_PARITY_EVEN << 3) |
	      SF_EXTRA_STOP, SM_RARE, SB_9600);
    Clear(&r, SERIAL_COM1);
    CHECK(!Call(DR_SERIAL_GET_FORMAT, &r));
    CHECK((byte) (r.DR_ax >> 8) == SM_RARE);
    CHECK(tcgetattr(slave, &t) == 0 && cfgetospeed(&t) == B9600);
    /* (a pty keeps 8 bits without parity whatever it is told) */
    CHECK(t.c_cflag & CSTOPB);
    SetFormat(SERIAL_COM1, SERIAL_LENGTH_8, SM_RAW, SB_19200);

    /* the outputs, OUT2 always on */
    Clear(&r, SERIAL_COM1);
    r.DR_ax = SMC_DTR;
    CHECK(!Call(DR_SERIAL_SET_MODEM, &r));
    Clear(&r, SERIAL_COM1);
    CHECK(!Call(DR_SERIAL_GET_MODEM, &r));
    CHECK((byte) r.DR_ax == (SMC_DTR | SMC_OUT2));
    Clear(&r, SERIAL_COM1);
    r.DR_ax = SMC_DTR | SMC_RTS;
    CHECK(!Call(DR_SERIAL_SET_MODEM, &r));

    /* a modem notifier: told the state at once, every line changed */
    modemCalls = 0;
    SetRoutine(SERIAL_COM1, (SNE_MODEM << SNT_EVENT_OFFSET) | SNM_ROUTINE,
	       (void *) ModemNotify, 0);
    CHECK(modemCalls == 1);
    CHECK((modemStatus & (SMS_DSR_CHANGED | SMS_CTS_CHANGED)) ==
	  (SMS_DSR_CHANGED | SMS_CTS_CHANGED));
    SetRoutine(SERIAL_COM1, (SNE_MODEM << SNT_EVENT_OFFSET) | SNM_NONE,
	       NULL, 0);
}

static void TestWrite(void)
{
    static byte big[3000], got[3000];
    DriverRegs r;
    word i;

    CHECK(Write(SERIAL_COM1, "Hello, serial", 13) == 13);
    CHECK(FarRead(got, 13, 120) == 13 && !memcmp(got, "Hello, serial", 13));

    /* more than the output buffer (256): the writer blocks meanwhile */
    for (i = 0; i < sizeof(big); i++)
	big[i] = (byte) (i * 7 + i / 256);
    CHECK(Write(SERIAL_COM1, big, sizeof(big)) == sizeof(big));
    CHECK(FarRead(got, sizeof(big), 300) == sizeof(big));
    CHECK(!memcmp(got, big, sizeof(big)));

    Clear(&r, SERIAL_COM1);
    r.DR_ax = STREAM_BLOCK;
    r.DR_cx = 0xa5;
    CHECK(!Call(DR_STREAM_WRITE_BYTE, &r));
    CHECK(FarRead(got, 1, 120) == 1 && got[0] == 0xa5);
    CHECK(FarQuiet(10));
}

static void TestRead(void)
{
    DriverRegs r;
    byte buf[64];

    /* told once there are 5 */
    dataCalls = 0;
    Clear(&r, SERIAL_COM1);
    r.DR_ax = (dword) STREAM_READ;
    r.DR_cx = 5;
    CHECK(!Call(DR_STREAM_SET_THRESHOLD, &r));
    SetRoutine(SERIAL_COM1, SNT_READER | (SNE_DATA << SNT_EVENT_OFFSET) |
	       SNM_ROUTINE, (void *) DataNotify, 0);
    FarWrite("abc", 3);
    CHECK(!WaitFor(&dataCalls, 1, 20));
    FarWrite("defgh", 5);
    CHECK(WaitFor(&dataCalls, 1, 120));
    CHECK(dataCount >= 5);
    CHECK(Query(SERIAL_COM1, STREAM_READ) == 8);
    CHECK(Read(SERIAL_COM1, buf, 7) == 7 && !memcmp(buf, "abcdefg", 7));
    Clear(&r, SERIAL_COM1);
    r.DR_ax = STREAM_NO_BLOCK;
    CHECK(!Call(DR_STREAM_READ_BYTE, &r) && (byte) r.DR_ax == 'h');
    CHECK(Query(SERIAL_COM1, STREAM_READ) == 0);
    SetRoutine(SERIAL_COM1, SNT_READER | (SNE_DATA << SNT_EVENT_OFFSET) |
	       SNM_NONE, NULL, 0);

    /* all 8 bits in raw mode, XON and XOFF too */
    FarWrite("\x13\x11\xff\x80", 4);
    CHECK(ReadAll(SERIAL_COM1, buf, 4, 120) == 4);
    CHECK(!memcmp(buf, "\x13\x11\xff\x80", 4));
}

static void TestFlowControl(void)
{
    static byte fill[200];
    byte buf[256];
    word i, n;
    DriverRegs r;

    /* rare: 8 bits, XON/XOFF; flow control both ways again (raw mode
     * turned it off, rare does not turn it on: as the asm) */
    SetFormat(SERIAL_COM1, SERIAL_LENGTH_8, SM_RARE, SB_19200);
    Clear(&r, SERIAL_COM1);
    r.DR_ax = (dword) STREAM_BOTH;
    CHECK(!Call(DR_SERIAL_ENABLE_FLOW_CONTROL, &r));

    /* output stopped by XOFF, restarted by XON */
    FarWrite("\x13", 1);
    TimerSleep(5);
    CHECK(Write(SERIAL_COM1, "held", 4) == 4);
    CHECK(FarQuiet(20));
    FarWrite("\x11", 1);
    CHECK(FarRead(buf, 4, 120) == 4 && !memcmp(buf, "held", 4));
    /* (the flow-control bytes are not data) */
    CHECK(Query(SERIAL_COM1, STREAM_READ) == 0);

    /* the input buffer (256) up to the high-water mark (192): XOFF */
    for (i = 0; i < sizeof(fill); i++)
	fill[i] = (byte) ('0' + i % 10);
    FarWrite(fill, sizeof(fill));
    CHECK(FarRead(buf, 1, 120) == 1 && buf[0] == 0x13);
    CHECK(FarQuiet(5));
    /* read below the low-water mark: XON */
    n = ReadAll(SERIAL_COM1, buf, 150, 60);
    CHECK(n == 150 && !memcmp(buf, fill, 150));
    CHECK(FarRead(buf, 1, 120) == 1 && buf[0] == 0x11);
    n = ReadAll(SERIAL_COM1, buf, 50, 60);
    CHECK(n == 50 && !memcmp(buf, fill + 150, 50));

    SetFormat(SERIAL_COM1, SERIAL_LENGTH_8, SM_RAW, SB_19200);
}

static void TestMedium(void)
{
    static const MediumType modem = { GMID_DATA_MODEM, MANUFACTURER_ID_GEOWORKS };
    DriverRegs r;

    Clear(&r, SERIAL_COM1);
    r.DR_cx = 0;
    CHECK(!Call(DR_SERIAL_GET_MEDIUM, &r));
    CHECK((word) r.DR_ax == GMID_SERIAL_CABLE);
    Clear(&r, SERIAL_COM1);
    r.DR_cx = 1;
    CHECK(Call(DR_SERIAL_GET_MEDIUM, &r) &&
	  (word) r.DR_ax == STREAM_NO_SUCH_MEDIUM);
    Clear(&r, SERIAL_COM1);
    r.DR_cx = 1;
    r.DR_dsSi = (void *) &modem;
    CHECK(!Call(DR_SERIAL_SET_MEDIUM, &r));
    Clear(&r, SERIAL_COM1 | SERIAL_PASSIVE);
    CHECK(!Call(DR_SERIAL_GET_MEDIUM, &r) && (word) r.DR_ax == GMID_DATA_MODEM);
}

static void TestBufferSize(void)
{
    DriverRegs r;
    byte buf[16];

    FarWrite("resize", 6);
    TimerSleep(10);
    CHECK(Query(SERIAL_COM1, STREAM_READ) == 6);
    Clear(&r, SERIAL_COM1);
    r.DR_ax = (dword) STREAM_READ;
    r.DR_cx = 1000;
    CHECK(!Call(DR_SERIAL_SET_BUFFER_SIZE, &r));
    Clear(&r, SERIAL_COM1);
    r.DR_ax = (dword) STREAM_READ;
    r.DR_cx = 40000;
    CHECK(Call(DR_SERIAL_SET_BUFFER_SIZE, &r) &&
	  (word) r.DR_ax == STREAM_BUFFER_TOO_LARGE);
    CHECK(Query(SERIAL_COM1, STREAM_READ) == 6);
    CHECK(Read(SERIAL_COM1, buf, 6) == 6 && !memcmp(buf, "resize", 6));
    Clear(&r, SERIAL_COM1);
    r.DR_ax = STREAM_WRITE;
    CHECK(!Call(DR_STREAM_QUERY, &r));
}

static void TestPassive(void)
{
    DriverRegs r;
    word err;
    byte buf[16];
    const word pas = SERIAL_COM1 | SERIAL_PASSIVE;

    /* the port is open actively: the passive open is preempted */
    Clear(&r, pas);
    CHECK(Call(DR_SERIAL_GET_PASSIVE_STATE, &r) &&
	  (word) r.DR_ax == STREAM_ACTIVE_IN_USE);
    CHECK(Open(pas, 64, 0, &err) && err == STREAM_ACTIVE_IN_USE);
    Clear(&r, pas);
    CHECK(Call(DR_SERIAL_GET_PASSIVE_STATE, &r) &&
	  (word) r.DR_ax == STREAM_PASSIVE_IN_USE &&
	  (r.DR_cx & (SPS_PASSIVE | SPS_PREEMPTED)) ==
	  (SPS_PASSIVE | SPS_PREEMPTED));
    /* its notifier is told it is preempted at once */
    passiveCalls = 0;
    SetRoutine(pas, (SNE_PASSIVE << SNT_EVENT_OFFSET) | SNM_ROUTINE,
	       (void *) PassiveNotify, 0x55);
    CHECK(passiveCalls == 1 && passiveData == 0x55 &&
	  (passiveStatus & SPNS_PREEMPTED));

    /* the active port goes: the passive one runs */
    Close(SERIAL_COM1, FALSE);
    CHECK(passiveCalls == 2 && passiveStatus == SPNS_PREEMPTED_CHANGED);
    Clear(&r, pas);
    CHECK(Call(DR_SERIAL_GET_PASSIVE_STATE, &r) &&
	  !(r.DR_cx & SPS_PREEMPTED));
    FarWrite("pas", 3);
    CHECK(ReadAll(pas, buf, 3, 120) == 3 && !memcmp(buf, "pas", 3));
    /* (what a passive port got since its last flush goes to the active
     * open that preempts it: flushed, nothing goes) */
    Clear(&r, pas);
    r.DR_ax = (dword) STREAM_READ;
    CHECK(!Call(DR_STREAM_FLUSH, &r));
    /* it cannot write */
    Clear(&r, pas);
    r.DR_ax = STREAM_NO_BLOCK;
    r.DR_cx = 1;
    r.DR_dsSi = buf;
    CHECK(Call(DR_STREAM_WRITE, &r) && r.DR_cx == 0);

    /* an active open preempts it again; data go to the active one */
    CHECK(!Open(SERIAL_COM1, 256, 256, &err));
    CHECK(passiveCalls == 3 &&
	  passiveStatus == (SPNS_PREEMPTED | SPNS_PREEMPTED_CHANGED));
    SetFormat(SERIAL_COM1, SERIAL_LENGTH_8, SM_RAW, SB_19200);
    FarWrite("act", 3);
    CHECK(ReadAll(SERIAL_COM1, buf, 3, 120) == 3 && !memcmp(buf, "act", 3));
    Close(pas, FALSE);
}

int main(int argc, char **argv)
{
    char ini[400], name[128], *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;
    struct termios t;
    word err;
    byte buf[64];

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (openpty(&master, &slave, name, NULL, NULL) != 0) {
	printf("FAIL: no pseudo terminal (%s)\n", strerror(errno));
	return 1;
    }
    /* the far end: raw too, without blocking */
    cfmakeraw(&t);
    CHECK(tcgetattr(slave, &t) == 0);
    cfmakeraw(&t);
    CHECK(tcsetattr(slave, TCSANOW, &t) == 0);
    (void) fcntl(master, F_SETFL, fcntl(master, F_GETFL) | O_NONBLOCK);
    printf("COM1 is %s\n", name);
    snprintf(ini, sizeof(ini),
	     "[serial]\r\ndevice1 = %s\r\ndevice3 = %s.none\r\n", name,
	     name);

    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "GSERTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    drv = GeodeUseDriver("serial.geo", 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("serial.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    dis = GeodeInfoDriver(drv);
    CHECK(dis && dis->DIS_driverType == DRIVER_TYPE_STREAM);

    /* COM1 and COM3 are there (no probing), COM2 is not */
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DR_STREAM_GET_DEVICE_MAP, &r));
    CHECK((word) r.DR_ax == ((1 << SERIAL_COM1) | (1 << SERIAL_COM3)));
    Clear(&r, SERIAL_COM1);
    CHECK(!Call(DR_SERIAL_STAT_PORT, &r) && !(r.DR_ax & 0xff00));
    Clear(&r, SERIAL_COM2);
    CHECK(Call(DR_SERIAL_STAT_PORT, &r));
    CHECK(Open(SERIAL_COM2, 64, 64, &err) && err == STREAM_NO_DEVICE);
    CHECK(Open(SERIAL_COM3, 64, 64, &err) && err == STREAM_NO_DEVICE);
    Clear(&r, SERIAL_COM1);
    r.DR_ax = STREAM_NO_BLOCK;
    CHECK(Call(DR_STREAM_READ_BYTE, &r) && (word) r.DR_ax == STREAM_CLOSED);

    CHECK(!Open(SERIAL_COM1, 256, 256, &err));
    CHECK(Open(SERIAL_COM1, 256, 256, &err) && err == STREAM_DEVICE_IN_USE);
    Clear(&r, SERIAL_COM1);
    CHECK(!Call(DR_SERIAL_STAT_PORT, &r) && (r.DR_ax & 0xff00) == 0xff00);

    TestFormatAndModem();
    TestWrite();
    TestRead();
    TestFlowControl();
    TestMedium();
    TestBufferSize();
    TestPassive();

    /* a lingering close sends what is left */
    CHECK(Write(SERIAL_COM1, "bye bye", 7) == 7);
    Close(SERIAL_COM1, TRUE);
    CHECK(FarRead(buf, 7, 120) == 7 && !memcmp(buf, "bye bye", 7));
    Clear(&r, SERIAL_COM1);
    CHECK(!Call(DR_SERIAL_STAT_PORT, &r) && !(r.DR_ax & 0xff00));
    /* and it opens again */
    CHECK(!Open(SERIAL_COM1, 64, 64, &err));
    Close(SERIAL_COM1, FALSE);

    GeodeFreeDriver(drv);
    close(slave);
    close(master);
    printf("%s (%d failures)\n", fails ? "FAILED" : "passed", fails);
    return fails != 0;
}
