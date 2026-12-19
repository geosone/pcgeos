/*
 * test_term.c -- GeoComm (Appl/Term, term.app), started as the UI starts
 * an application (as test_clock.c the Clock): booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup = term".
 * Its COM1 is a pseudo terminal of the host ([serial] device1, as
 * driver.serial and driver.mouse.serial): the test is the far end of
 * the line, at the master.  No real serial port or modem is touched.
 * The test driver termtest (Geode/termtest.goc) types and reads
 * GeoComm's screen buffer back:
 *   - up: the primary, the screen with its buffer, the port opened from
 *     the modem of geos.ini (COM1, 9600 baud), VT100;
 *   - text from the line shown at the cursor;
 *   - VT100: ESC [ 2 J (as the original: from the cursor on), the cursor
 *     put (ESC [ 5 ; 10 H), what the terminal is (ESC [ c) asked for
 *     and answered (all compared with the 16-bit GeoComm in QEMU, COM1
 *     a socket: geosrun.sh GEOSRUN_SERIAL);
 *   - the XON sent first when the port opens;
 *   - a key typed goes to the line;
 *   - quit.
 *
 * TERM_SHOT=<file with %d>: the screen (640x480) as a PPM at each step.
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define TM_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(term) X(termtest) X(compress) \
    X(stream) X(serial)
#define TM_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
TM_EMBEDDED(TM_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char vt100_tc[];
extern const unsigned long vt100_tc_size;

/* as termtest.goc */
typedef struct {
    GeodeHandle	TMTS_process;
    word	TMTS_attached;
    word	TMTS_checks, TMTS_fails, TMTS_failLine;
    word	TMTS_failLines[32];
    word	TMTS_vals[16];
    char	TMTS_line[81];
    char	TMTS_keys[32];
} TMTState;
static int fails;

static void Check(int ok, int line, const char *what)
{
    if (!ok) {
	fails++;
	printf("FAIL line %d: %s\n", line, what);
    }
}
#define CHECK(c) Check(!!(c), __LINE__, #c)

#define WAIT_FOR(cond) \
    do { int n_; for (n_ = 0; n_ < 500 && !(cond); n_++) TimerSleep(1); \
    } while (0)

static char top[260], sep = '/';
static int master = -1, slave = -1;

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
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

/* the files of an earlier run gone from a directory of the top */
static void ClearDir(const char *dirName)
{
    char path[300], name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, dirName);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	if (name[0] == '.')
	    continue;
	snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	(void) ghal_fs_delete(file);
    }
    ghal_fs_closedir(dir);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static void Shot(int step)
{
    const char *f = getenv("TERM_SHOT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f)
	return;
    TimerSleep(30);
    snprintf(name, sizeof(name), f, step);
    o = fopen(name, "wb");
    if (!o)
	return;
    fprintf(o, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
	    unsigned long p = ghal_display_read_back(x, y);

	    fputc((int) (p >> 16) & 0xff, o);
	    fputc((int) (p >> 8) & 0xff, o);
	    fputc((int) p & 0xff, o);
	}
    fclose(o);
}

/* the far end sends */
static void Send(const char *s)
{
    size_t n = strlen(s);

    CHECK(write(master, s, n) == (ssize_t) n);
}

/* what GeoComm sent, within two seconds (at most max, until want is
 * there if given) */
static int Received(char *buf, int max, const char *want)
{
    int n = 0, i, r;

    buf[0] = 0;
    for (i = 0; i < 200 && n < max - 1; i++) {
	r = (int) read(master, buf + n, max - 1 - n);
	if (r > 0) {
	    n += r;
	    buf[n] = 0;
	    if (want && strstr(buf, want))
		break;
	} else
	    TimerSleep(1);
    }
    return n;
}

/* a byte from GeoComm within secs seconds; -1 if none */
static int GetByte(int secs)
{
    unsigned char b;
    int i;

    for (i = 0; i < secs * 60; i++) {
	if (read(master, &b, 1) == 1)
	    return b;
	TimerSleep(1);
    }
    return -1;
}

/* n bytes from GeoComm within secs seconds; the number read */
static int GetBytes(unsigned char *buf, int n, int secs)
{
    int got = 0, c;

    while (got < n && (c = GetByte(secs)) >= 0)
	buf[got++] = (unsigned char) c;
    return got;
}

static void SendBytes(const unsigned char *b, int n)
{
    CHECK(write(master, b, n) == n);
}

/* XMODEM's CRC-16 (0x1021, from 0) */
static unsigned Crc16(const unsigned char *p, int n)
{
    unsigned crc = 0;
    int i;

    while (n--) {
	crc ^= (unsigned) *p++ << 8;
	for (i = 0; i < 8; i++)
	    crc = (crc & 0x8000) ? ((crc << 1) ^ 0x1021) & 0xffff
				  : (crc << 1) & 0xffff;
    }
    return crc;
}

#define SOH 0x01
#define EOT 0x04
#define ACK 0x06
#define NAK 0x15
#define PAD 0x1a

/* the XMODEM file the test sends, and the one it gets (200 bytes) */
static unsigned char sendData[256], recvData[200];

int main(int argc, char **argv)
{
    char ini[1200], name[128], buf[64], *slash;
    GeodeLoadError e;
    GeodeHandle ui, app, drv;
    TMTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    struct termios t;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    if (openpty(&master, &slave, name, NULL, NULL) != 0) {
	printf("FAIL: no pseudo terminal (%s)\n", strerror(errno));
	return 1;
    }
    CHECK(tcgetattr(slave, &t) == 0);
    cfmakeraw(&t);
    CHECK(tcsetattr(slave, TCSANOW, &t) == 0);
    (void) fcntl(master, F_SETFL, fcntl(master, F_GETFL) | O_NONBLOCK);
    snprintf(ini, sizeof(ini),
	     "[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	     "execOnStartup = term\r\n"
	     "[screen 0]\r\ndriver = hostvid\r\n"
	     "device = Host Display: 640x480\r\n"
	     "[input]\r\nkeyboardOnly = false\r\n"
	     "[uiFeatures]\r\nexpressOptions = 4041\r\n"
	     "docControlOptions = 0\r\nlaunchOptions = 32768\r\n"
	     "launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	     "helpOptions = 0\r\n"
	     "[motif options]\r\nclickSounds = false\r\n"
	     /* COM1 the pseudo terminal; the modem on it */
	     "[serial]\r\ndevice1 = %s\r\n"
	     "[modem]\r\nmodems = Test Modem\r\n"
	     "[Test Modem]\r\nport = COM1\r\nbaudRate = 9600\r\n"
	     "[geoComm]\r\nterminal = 2\r\n"
	     /* (never the host's printers) */
	     "[spool]\r\nhostPrinters = false\r\n", name);

    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "TMTOP");
    } else
	strcpy(top, "TMTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    /* the serial driver GeoComm loads from SP_SYSTEM */
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("USERDATA/TERMCAP", NULL, 0);
    Put("USERDATA/TERMCAP/vt100.tc", vt100_tc, vt100_tc_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    /* what GeoComm sends by XMODEM; recv.bin of an earlier run gone */
    for (i = 0; i < (int) sizeof(recvData); i++)
	recvData[i] = (unsigned char) ('a' + i % 26);
    Put("DOCUMENT/send.txt", recvData, sizeof(recvData));
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cDOCUMENT%crecv.bin", top, sep, sep);
	remove(path);
    }
    Put("geos.ini", ini, strlen(ini));
#define TM_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    TM_EMBEDDED(TM_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("term    "));
    app = Find("term    ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("termtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->TMTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->TMTS_vals[i])

    /* 1. up: the primary, the screen and its buffer */
    POLL(1, V(0) && V(3));
    printf("up: primary %u, cursor %u/%u, buffer %u\n", V(0), V(1), V(2),
	   V(3));
    CHECK(V(0) && V(3));
    Shot(1);
    /* the port opened with XON/XOFF: an XON first (as the original) */
    (void) Received(buf, sizeof(buf), "\021");
    printf("sent first: %d bytes, %s\n", (int) strlen(buf),
	   strcmp(buf, "\021") ? "not an XON" : "an XON");
    CHECK(!strcmp(buf, "\021"));

    /* 2. text from the line, at the cursor */
    Send("hello");
    POLL(2, V(1) == 5);
    printf("text: cursor %u/%u, line \"%s\"\n", V(0), V(1), st->TMTS_line);
    CHECK(V(1) == 5 && !strcmp(st->TMTS_line, "hello"));
    Shot(2);

    /* 3. VT100: cleared, the cursor to row 5, column 10, an X there */
    Send("\r\n\033[2J\033[5;10HX");
    POLL(2, V(1) == 10);
    printf("vt100: cursor %u/%u, line \"%s\", first line %u characters\n",
	   V(0), V(1), st->TMTS_line, V(3));
    /*
     * (as the 16-bit original: hello stays.  Its 2 is the %d of the
     * termcap's ESC [ %d B ... lines and the J then ESC [ 0 J's, which
     * clears from the cursor on)
     */
    CHECK(V(1) == 10 && !strcmp(st->TMTS_line, "         X") && V(3) == 5);
    Shot(3);

    /*
     * 4. what the terminal is asked (ESC [ c): a VT100 with the advanced
     * video option, ESC [ ? 1 ; 2 c.  (ESC [ 6 n is not answered, as in
     * the 16-bit original: its 6 is taken as the %d of ESC [ %d B ...
     * and its n is ESC [ 0 n's, ignored.)
     */
    Send("\033[c");
    (void) Received(buf, sizeof(buf), "c");
    printf("what are you: \"%s\"\n", buf[0] == 033 ? buf + 1 : buf);
    CHECK(!strcmp(buf, "\033[?1;2c"));

    /* 5. a key typed goes to the line */
    step(3);
    (void) Received(buf, sizeof(buf), "a");
    printf("typed: \"%s\"\n", buf);
    CHECK(!strcmp(buf, "a"));

    /*
     * 6. XMODEM receive (checksum, as GeoComm's box has it): its NAK,
     * two packets ACKed (one sent twice: ACKed at the
     * ten-second timeout, not written again), the
     * EOT NAKed once, then ACKed; recv.bin the 256 bytes
     */
    for (i = 0; i < (int) sizeof(sendData); i++)
	sendData[i] = (unsigned char) (i * 7 + 3);
    step(5);
    {
	unsigned char pk[132];
	int c, n, b;
	char path[300];
	FILE *in;
	unsigned char got[300];

	c = GetByte(12);
	printf("xmodem recv: start %d\n", c);
	CHECK(c == NAK);
	for (n = 0; n < 3; n++) {
	    int p = n < 2 ? n : 1;	/* the second packet again */
	    unsigned sum = 0;

	    pk[0] = SOH;
	    pk[1] = (unsigned char) (p + 1);
	    pk[2] = (unsigned char) ~(p + 1);
	    memcpy(pk + 3, sendData + 128 * p, 128);
	    for (b = 0; b < 128; b++)
		sum += pk[3 + b];
	    pk[131] = (unsigned char) sum;
	    SendBytes(pk, 132);
	    /* (the repeated one is ACKed at the timeout: ten seconds) */
	    c = GetByte(n < 2 ? 5 : 15);
	    printf("xmodem recv: packet %d answered %d\n", p + 1, c);
	    CHECK(c == ACK);
	}
	pk[0] = EOT;
	SendBytes(pk, 1);
	c = GetByte(5);
	CHECK(c == NAK);
	SendBytes(pk, 1);
	b = GetByte(5);
	printf("xmodem recv: EOT answered %d, then %d\n", c, b);
	CHECK(b == ACK);
	TimerSleep(30);
	snprintf(path, sizeof(path), "%s%cDOCUMENT%crecv.bin", top, sep, sep);
	in = fopen(path, "rb");
	n = in ? (int) fread(got, 1, sizeof(got), in) : -1;
	if (in)
	    fclose(in);
	printf("xmodem recv: recv.bin %d bytes, %s\n", n,
	       n == 256 && !memcmp(got, sendData, 256) ? "the same" : "not the same");
	CHECK(n == 256 && !memcmp(got, sendData, 256));
    }

    /*
     * 7. XMODEM send (CRC: the test asks with C): send.txt's 200 bytes
     * in two 128-byte packets (the last padded with ^Z), CRC-16, a
     * packet NAKed and sent again, the EOT ACKed
     */
    step(6);
    /* (SET_SELECTION: TRUE if not found) */
    printf("xmodem send: send.txt selected %u\n", !V(0));
    CHECK(!V(0));
    {
	unsigned char pk[133], c1 = 'C', a = ACK, k = NAK;
	unsigned char file[256];
	int n, p, len;

	TimerSleep(30);
	SendBytes(&c1, 1);
	for (p = 0; p < 2; p++) {
	    n = GetBytes(pk, 133, 5);
	    printf("xmodem send: packet %d: %d bytes, %02x %02x %02x\n",
		   p + 1, n, pk[0], pk[1], pk[2]);
	    CHECK(n == 133 && pk[0] == SOH && pk[1] == p + 1 &&
		  pk[2] == (unsigned char) ~(p + 1));
	    CHECK(n == 133 && Crc16(pk + 3, 128) ==
		  ((unsigned) pk[131] << 8 | pk[132]));
	    memcpy(file + 128 * p, pk + 3, 128);
	    if (p == 0) {
		/* NAKed: the same packet again */
		SendBytes(&k, 1);
		n = GetBytes(pk, 133, 5);
		CHECK(n == 133 && pk[1] == 1 &&
		      !memcmp(pk + 3, file, 128));
	    }
	    SendBytes(&a, 1);
	}
	for (len = 256; len > 0 && file[len - 1] == PAD; len--)
	    ;
	printf("xmodem send: %d bytes, %s\n", len,
	       len == 200 && !memcmp(file, recvData, 200) ? "the same" : "not the same");
	CHECK(len == 200 && !memcmp(file, recvData, 200));
	n = GetByte(5);
	printf("xmodem send: then %d\n", n);
	CHECK(n == EOT);
	SendBytes(&a, 1);
    }
    TimerSleep(30);
    step(7);
    printf("transfers done: receive box %u, send box %u, send dialog %u\n",
	   V(0), V(1), V(2));
    CHECK(!V(0) && !V(1));

    printf("geode checks: %u, failed %u (first at termtest.goc line %u)\n",
	   st->TMTS_checks, st->TMTS_fails, st->TMTS_failLine);
    CHECK(!st->TMTS_fails);

    /* 8. quit: GeoComm gone; with no launcher the UI goes too */
    step(4);
    WAIT_FOR(!Find("term    "));
    printf("quit: gone %u\n", !Find("term    "));
    CHECK(!Find("term    "));
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("termtest"));
    CHECK(!Find("termtest"));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    close(slave);
    close(master);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
