/*
 * test_modem.c -- the modem driver (Driver/Modem, modem.geo) over the
 * serial driver, COM1 a pseudo terminal of the host: the test's thread
 * at the master end is a Hayes modem (the emulator below), so no modem
 * and no serial hardware is touched.  The calls are the driver's
 * strategy calls by the register structure (CInclude/Internal/modemDr.h),
 * as the PPP driver makes them.  What is tested:
 *   - open (a second open is refused), the first RESET of an open driver
 *     (the escape sequence goes first, a modem in command mode is silent,
 *     the ATZ after the timeout), INIT_MODEM with and without the AT,
 *     AUTO_ANSWER, FACTORY_RESET, the bytes the emulator saw;
 *   - DIAL: CONNECT 9600 (the code, the rate), CONNECT 115200 (no rate),
 *     BUSY, NO CARRIER, NO DIALTONE, NO ANSWER, ERROR, an echo of the
 *     command (the emulator's echo is on), a response that is not one; the
 *     carry (the connect only);
 *   - the data mode: the client's data notifier, the flush without one;
 *   - HANGUP (the escape sequence with its guard times, then ATH0), RESET
 *     in data mode, ANSWER_CALL, CHECK_DIAL_TONE and its timeout;
 *   - the response notifier;
 *   - ABORT_DIAL from another thread: the emulator ends the ATD at the
 *     space, the result is MRC_DIAL_ABORTED; one that is too late (data
 *     mode);
 *   - DRE_TEST_DEVICE for the device names.
 * A pty has no carrier or ring signals: the signal notifier is not tested.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <timer.h>
#include <thread.h>
#include <driver.h>
#include <geosdriver.h>
#include <streamC.h>
#include <serialDr.h>
#include <Internal/strDrInt.h>
#include <Internal/streamDr.h>
#include <Internal/serialDrFn.h>
#include <Internal/modemDr.h>

#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

extern const unsigned char stream_geode[], serial_geode[], modem_geode[];
extern const unsigned long stream_geode_size, serial_geode_size,
    modem_geode_size;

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

/* ------------------------------------------------- the Hayes modem */

#define LOGSIZE 4096
static char rxlog[LOGSIZE];		/* what the modem has received */
static volatile int rxlen;
static volatile int emuStop;
/* the scenario: what the modem answers */
static const char *volatile dialReply = "OK";
static const char *volatile answerReply = "OK";
static const char *volatile toneReply = "OK";
static volatile int echoOn = 1;
static volatile int online;
static volatile int silent;		/* no answer to any command */
static volatile int waitSpace;		/* an ATD ends at a space */
static volatile int dialDelay;		/* ticks before the answer */
static volatile int escapes;		/* escape sequences recognized */

static void Tx(const char *s)
{
    if (write(master, s, strlen(s)) < 0)
	fails++;
}

static void Reply(const char *r)
{
    char buf[100];

    sprintf(buf, "\r\n%s\r\n", r);
    Tx(buf);
}

static void Log(char c)
{
    if (rxlen < LOGSIZE - 1) {
	rxlog[rxlen++] = c;
	rxlog[rxlen] = 0;
    }
}

/* the reply to a dial that is waiting for a space */
static const char *volatile pendingReply;

static void Answer(const char *reply)
{
    Reply(reply);
    if (!strncmp(reply, "CONNECT", 7))
	online = 1;
}

/* a command line (without the CR): from its AT on (the escape sequence
 * that was not one is in front of it) */
static void Command(const char *cmd)
{
    char up[200];
    int k;

    for (k = 0; cmd[k] && k < 199; k++)
	up[k] = (char) ((cmd[k] >= 'a' && cmd[k] <= 'z') ? cmd[k] - 32 : cmd[k]);
    up[k] = 0;
    cmd = strstr(up, "AT");
    if (silent || !cmd)
	return;
    cmd += 2;
    if (strstr(cmd, "E0"))
	echoOn = 0;
    if (strstr(cmd, "E1"))
	echoOn = 1;
    if (*cmd == 'D' && cmd[1] == 'W') {
	Reply(toneReply);
    } else if (*cmd == 'D') {
	if (waitSpace)
	    pendingReply = dialReply;	/* until a space */
	else {
	    if (dialDelay)
		TimerSleep(dialDelay);
	    Answer(dialReply);
	}
    } else if (*cmd == 'A') {
	Answer(answerReply);
    } else if (!strncmp(cmd, "H0", 2)) {
	online = 0;
	Reply("OK");
    } else if (!strncmp(cmd, "Z", 1)) {
	online = 0;
	echoOn = 1;
	Reply("OK");
    } else
	Reply("OK");
}

/*
 * The modem: bytes of the line; a line is a command (echoed), in data
 * mode the escape sequence (a second of silence, +++, a second of
 * silence) goes back to command mode with an OK, the other bytes are data
 * (in the log too).
 */
static word EmuThread(word arg)
{
    char line[200];
    int len = 0, plus = 0, guardOk = 0;
    dword lastRx = TimerGetCount();

    (void) arg;
    while (!emuStop) {
	char c;
	ssize_t n = read(master, &c, 1);
	dword now = TimerGetCount();

	if (n <= 0) {
	    /* the silence after the third plus: command mode */
	    if (plus == 3 && guardOk && online && now - lastRx >= 50) {
		online = 0;
		escapes++;
		Reply("OK");
		plus = 0;
	    }
	    TimerSleep(1);
	    continue;
	}
	if (c == '+') {
	    if (!plus)
		guardOk = now - lastRx >= 50;
	    plus++;
	} else
	    plus = 0;
	lastRx = now;
	Log(c);
	if (pendingReply && c == ' ') {
	    const char *r = pendingReply;

	    pendingReply = NULL;
	    Answer(r);
	    continue;
	}
	if (online)
	    continue;
	if (echoOn && write(master, &c, 1) < 0)
	    fails++;
	if (c == '\r') {
	    line[len] = 0;
	    len = 0;
	    Command(line);
	} else if (len < (int) sizeof(line) - 1)
	    line[len++] = c;
    }
    return 0;
}

static void ForgetLog(void)
{
    rxlen = 0;
    rxlog[0] = 0;
}

/* ------------------------------------------------- the driver calls */

static GeodeHandle serialDr, modemDr;
static StreamNotifier dummy;

static Boolean Modem(word fn, DriverRegs *r)
{
    return DriverCall(GeodeInfoDriver(modemDr), fn, r);
}

static word Cmd(word fn, DriverRegs *r)
{
    Boolean carry = Modem(fn, r);

    (void) carry;
    return (word) r->DR_ax;
}

/* a command and its code and carry */
static word Run(word fn, const char *str, word n, Boolean *carry)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_bx = SERIAL_COM1;
    r.DR_farPtr = (void *) str;
    r.DR_ax = n;
    r.DR_cx = n;
    *carry = Modem(fn, &r);
    return (word) r.DR_ax;
}

static word Dial(const char *number, Boolean *carry)
{
    return Run(DR_MODEM_DIAL, number, (word) strlen(number), carry);
}

static volatile word dataCalls, dataCount;
static void DataRoutine(word data, word count, word side)
{
    (void) data;
    if (side == (word) STREAM_READ) {
	dataCalls++;
	dataCount = count;
    }
}

static volatile word respCalls;
static char respSeen[8][60];
static void RespRoutine(word data, word size, const char *buf)
{
    (void) data;
    if (respCalls < 8 && size < 60) {
	memcpy(respSeen[respCalls], buf, size);
	respSeen[respCalls][size] = 0;
    }
    respCalls++;
}

static void SetNotify(word event, word how, void *routine, word data)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = SNT_READER | (event << SNT_EVENT_OFFSET) | how;
    r.DR_bx = SERIAL_COM1;
    r.DR_farPtr = routine;
    r.DR_bp = data;
    CHECK(!Modem(DR_MODEM_SET_NOTIFY, &r));
}

/* the number of bytes waiting at the serial port */
static word Waiting(void)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_READ;
    r.DR_bx = SERIAL_COM1;
    (void) DriverCall(GeodeInfoDriver(serialDr), DR_STREAM_QUERY, &r);
    return (word) r.DR_ax;
}

static word Read(char *buf, word max)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_NO_BLOCK;
    r.DR_bx = SERIAL_COM1;
    r.DR_cx = max;
    r.DR_dsSi = buf;
    (void) DriverCall(GeodeInfoDriver(serialDr), DR_STREAM_READ, &r);
    return (word) r.DR_cx;
}

static void Wait(word ticks)
{
    TimerSleep(ticks);
}

static volatile word abortResult, abortDone, abortCarry, abortFrom;

static word AbortThread(word arg)
{
    DriverRegs r;

    (void) arg;
    Wait(abortFrom);
    memset(&r, 0, sizeof(r));
    abortCarry = Modem(DR_MODEM_ABORT_DIAL, &r);
    abortDone = 1;
    return 0;
}

static void Test(void)
{
    Boolean carry;
    word code, i;
    char buf[64];
    DriverRegs r;

    /* the device names */
    memset(&r, 0, sizeof(r));
    r.DR_dsSi = (void *) "Nokia";
    CHECK(!Modem(DRE_TEST_DEVICE, &r) && (word) r.DR_ax == DP_CANT_TELL);
    r.DR_dsSi = (void *) "Acc";
    CHECK(!Modem(DRE_TEST_DEVICE, &r) && (word) r.DR_ax == DP_CANT_TELL);
    r.DR_dsSi = (void *) "Hayes";
    CHECK(Modem(DRE_TEST_DEVICE, &r) && (word) r.DR_ax == DP_INVALID_DEVICE);
    CHECK(!Modem(DRE_SET_DEVICE, &r));
    memset(&r, 0, sizeof(r));
    CHECK(Modem(0x7e, &r) && (word) r.DR_ax == MRC_NOT_SUPPORTED);

    /* open: the serial port, a second one refused; the format */
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_OPEN_NO_BLOCK;
    r.DR_bx = SERIAL_COM1;
    r.DR_cx = r.DR_dx = 1024;
    r.DR_si = serialDr;
    CHECK(!Modem(DR_MODEM_OPEN, &r));
    CHECK(Modem(DR_MODEM_OPEN, &r));
    memset(&r, 0, sizeof(r));
    r.DR_ax = (SERIAL_PARITY_NONE << SERIAL_FORMAT_PARITY_OFFSET) |
	      (SERIAL_LENGTH_8 << SERIAL_FORMAT_LENGTH_OFFSET) |
	      ((word) SM_RARE << 8);
    r.DR_bx = SERIAL_COM1;
    r.DR_cx = SB_9600;
    CHECK(!DriverCall(GeodeInfoDriver(serialDr), DR_SERIAL_SET_FORMAT, &r));
    SetNotify(SNE_MODEM_RESPONSE, SNM_ROUTINE, RespRoutine, 0x55);

    /* the first RESET: the escape sequence (the modem is silent, it is in
     * command mode), then the ATZ (and the empty responses) */
    code = Run(DR_MODEM_RESET, NULL, 0, &carry);
    CHECK(code == MRC_OK && !carry);
    CHECK(!strncmp(rxlog, "+++", 3));
    CHECK(strstr(rxlog, "ATZ\r") != NULL);
    CHECK(respCalls >= 1);
    for (i = 0; i < respCalls && i < 8; i++)
	if (!strcmp(respSeen[i], "OK\r"))
	    break;
    CHECK(i < respCalls && i < 8);
    SetNotify(SNE_MODEM_RESPONSE, SNM_NONE, NULL, 0);

    /* init strings: "AT" is put before one that has none; a leading A is
     * not; the modem's echo goes (E0) */
    ForgetLog();
    code = Run(DR_MODEM_INIT_MODEM, "E0V1X1", 6, &carry);
    CHECK(code == MRC_OK && !carry);
    CHECK(!strcmp(rxlog, "ATE0V1X1\r"));
    ForgetLog();
    code = Run(DR_MODEM_INIT_MODEM, "at&c1", 5, &carry);
    CHECK(code == MRC_OK && !carry && !strcmp(rxlog, "at&c1\r"));
    ForgetLog();
    {
	DriverRegs q;

	memset(&q, 0, sizeof(q));
	q.DR_bx = SERIAL_COM1;
	q.DR_ax = 2;
	carry = Modem(DR_MODEM_AUTO_ANSWER, &q);
	CHECK(!carry && (word) q.DR_ax == MRC_OK);
	CHECK(!strcmp(rxlog, "ATS0=2\r"));
	ForgetLog();
	q.DR_ax = 0;
	carry = Modem(DR_MODEM_AUTO_ANSWER, &q);
	CHECK(!carry && !strcmp(rxlog, "ATS0=0\r"));
    }
    ForgetLog();
    code = Run(DR_MODEM_FACTORY_RESET, NULL, 0, &carry);
    CHECK(code == MRC_OK && !carry && !strcmp(rxlog, "AT&F\r"));
    echoOn = 1;

    /* dialing, no connection */
    ForgetLog();
    dialReply = "BUSY";
    code = Dial("T5551234", &carry);
    CHECK(code == MRC_BUSY && carry && !strcmp(rxlog, "ATDT5551234\r"));
    dialReply = "NO CARRIER";
    code = Dial("5551234", &carry);
    CHECK(code == MRC_NO_CARRIER && carry);
    dialReply = "NO DIALTONE";
    code = Dial("5551234", &carry);
    CHECK(code == MRC_NO_DIALTONE && carry);
    dialReply = "NO ANSWER";
    code = Dial("5551234", &carry);
    CHECK(code == MRC_NO_ANSWER && carry);
    dialReply = "ERROR";
    code = Dial("5551234", &carry);
    CHECK(code == MRC_ERROR && carry);
    dialDelay = 20;
    dialReply = "BUSY";
    code = Dial("1", &carry);
    CHECK(code == MRC_BUSY && carry);
    dialDelay = 0;

    /* CHECK_DIAL_TONE: ATDW; the answer, or its timeout */
    ForgetLog();
    toneReply = "NO DIALTONE";
    memset(&r, 0, sizeof(r));
    r.DR_bx = SERIAL_COM1;
    r.DR_cx = 300;
    carry = Modem(DR_MODEM_CHECK_DIAL_TONE, &r);
    CHECK(carry && (word) r.DR_ax == MRC_NO_DIALTONE &&
	  !strcmp(rxlog, "ATDW\r"));
    silent = 1;
    r.DR_cx = 30;
    carry = Modem(DR_MODEM_CHECK_DIAL_TONE, &r);
    CHECK(carry && (word) r.DR_ax == MRC_TIMEOUT);
    silent = 0;
    Wait(5);

    /* the connection: CONNECT 9600, the rate, the data mode */
    dialReply = "CONNECT 9600";
    code = Dial("5551234", &carry);
    CHECK(code == MRC_CONNECT_9600 && !carry);
    memset(&r, 0, sizeof(r));
    CHECK(!Modem(DR_MODEM_GET_BAUD_RATE, &r) && (word) r.DR_ax == 9600);
    /* in data mode the client's notifier is called, with no notifier the
     * data is flushed */
    dataCalls = 0;
    SetNotify(SNE_DATA, SNM_ROUTINE, DataRoutine, 0x77);
    Tx("hello");
    Wait(20);
    CHECK(dataCalls >= 1 && dataCount >= 1);
    CHECK(Waiting() == 5 && Read(buf, 64) == 5 && !memcmp(buf, "hello", 5));
    SetNotify(SNE_DATA, SNM_NONE, NULL, 0);
    Tx("lost");
    Wait(20);
    CHECK(Waiting() == 0);
    /* an abort is too late now */
    memset(&r, 0, sizeof(r));
    CHECK(Modem(DR_MODEM_ABORT_DIAL, &r));
    /* hangup: guard time, +++, guard time, OK, ATH0, OK */
    ForgetLog();
    escapes = 0;
    code = Run(DR_MODEM_HANGUP, NULL, 0, &carry);
    CHECK(code == MRC_OK && !carry && escapes == 1 && !online);
    CHECK(!strncmp(rxlog, "+++", 3) && strstr(rxlog, "ATH0\r"));

    /* a rate that is too big for a word, a CONNECT without one */
    dialReply = "CONNECT 115200";
    code = Dial("1", &carry);
    CHECK(code == MRC_CONNECT && !carry);
    memset(&r, 0, sizeof(r));
    CHECK(!Modem(DR_MODEM_GET_BAUD_RATE, &r) && (word) r.DR_ax == 0);
    /* RESET in data mode: the escape sequence, then ATZ */
    ForgetLog();
    escapes = 0;
    code = Run(DR_MODEM_RESET, NULL, 0, &carry);
    CHECK(code == MRC_OK && !carry && escapes == 1 && !online);
    CHECK(!strncmp(rxlog, "+++", 3) && strstr(rxlog, "ATZ\r"));

    /* answering a call */
    ForgetLog();
    answerReply = "CONNECT 2400";
    code = Run(DR_MODEM_ANSWER_CALL, NULL, 0, &carry);
    CHECK(code == MRC_CONNECT_2400 && !carry && !strcmp(rxlog, "ATA\r"));
    code = Run(DR_MODEM_HANGUP, NULL, 0, &carry);
    CHECK(code == MRC_OK && !online);
    answerReply = "NO CARRIER";
    code = Run(DR_MODEM_ANSWER_CALL, NULL, 0, &carry);
    CHECK(code == MRC_NO_CARRIER && carry);

    /* a response that is not one that is expected: unknown, then the
     * timeout would be (the dial's own timeout is 90 s: the abort ends it) */
    /* ABORT_DIAL from another thread: the modem ends at the space */
    waitSpace = 1;
    dialReply = "NO CARRIER";
    abortDone = 0;
    abortFrom = 40;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, AbortThread, 4096,
		       GeodeGetProcessHandle()) != 0);
    ForgetLog();
    code = Dial("5551234", &carry);
    CHECK(code == MRC_DIAL_ABORTED && carry);
    CHECK(strstr(rxlog, "ATD5551234\r ") != NULL);
    for (i = 0; i < 100 && !abortDone; i++)
	Wait(3);
    CHECK(abortDone && !abortCarry);
    /* the modem's OK to the space is the same */
    dialReply = "OK";
    abortDone = 0;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, AbortThread, 4096,
		       GeodeGetProcessHandle()) != 0);
    code = Dial("5551234", &carry);
    CHECK(code == MRC_DIAL_ABORTED && carry);
    for (i = 0; i < 100 && !abortDone; i++)
	Wait(3);
    waitSpace = 0;
    /* an abort before the dial: the dial is not made */
    memset(&r, 0, sizeof(r));
    CHECK(!Modem(DR_MODEM_ABORT_DIAL, &r));
    ForgetLog();
    code = Dial("5551234", &carry);
    CHECK(code == MRC_DIAL_ABORTED && carry && rxlen == 0);

    /* a dial that connects while it is being aborted is hung up */
    waitSpace = 1;
    dialReply = "CONNECT 9600";
    abortDone = 0;
    abortFrom = 40;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, AbortThread, 4096,
		       GeodeGetProcessHandle()) != 0);
    escapes = 0;
    code = Dial("5551234", &carry);
    CHECK(code == MRC_DIAL_ABORTED && carry && !online && escapes == 1);
    for (i = 0; i < 100 && !abortDone; i++)
	Wait(3);
    waitSpace = 0;

    /* close; open again; close */
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_DISCARD;
    r.DR_bx = SERIAL_COM1;
    (void) Modem(DR_MODEM_CLOSE, &r);
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_OPEN_NO_BLOCK;
    r.DR_bx = SERIAL_COM1;
    r.DR_cx = r.DR_dx = 256;
    r.DR_si = serialDr;
    CHECK(!Modem(DR_MODEM_OPEN, &r));
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_DISCARD;
    r.DR_bx = SERIAL_COM1;
    (void) Modem(DR_MODEM_CLOSE, &r);
    (void) dummy;
    (void) Cmd;
}

int main(int argc, char **argv)
{
    char ini[400], name[128], *slash;
    GeodeLoadError e;
    struct termios t;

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
    strcat(top, "MDTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("SYSTEM/modem.geo", modem_geode, modem_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    serialDr = GeodeUseDriver("serial.geo", DRIVER_PROTO_MAJOR + 2, 0, &e);
    CHECK(serialDr != 0);
    modemDr = GeodeUseDriver("modem.geo", MODEM_PROTO_MAJOR, MODEM_PROTO_MINOR,
			     &e);
    CHECK(modemDr != 0);
    if (!serialDr || !modemDr) {
	printf("drivers: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, EmuThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    Test();
    emuStop = 1;
    TimerSleep(5);
    GeodeFreeDriver(modemDr);
    GeodeFreeDriver(serialDr);

    printf("%s (%d failures)\n", fails ? "FAILED" : "passed", fails);
    return fails != 0;
}
