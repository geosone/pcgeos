/*
 * tport.c -- a port driver for the library.spool.ports test
 * (Port32/Tests/Library/test_spool.c): the test puts it as
 * SYSTEM/parallel.geo and SYSTEM/serial.geo, so the spooler's parallel
 * and serial ports (Library/Spool/Process/processParallel.c,
 * processSerial.c) print through it.  A unit is the port number; what
 * is written goes to DOCUMENT/tportN.out (N: the port number / 2), each
 * call is logged to DOCUMENT/tport.log as "name ax bx cx".
 *
 * The test sets what the "printer" does in the ini file, category
 * [tport], read when a unit is opened:
 *   busy = n	DR_PARALLEL_QUERY says off line the first n times;
 *   notify = e	at the first write, the error notifier gets e (then
 *		the driver waits half a second, as for a slow printer,
 *		so the spooler has dealt with it before the next write);
 *   input = n	at the first write, n bytes come in (the reader's data
 *		notifier is told), DR_STREAM_READ gives them;
 *   openFail	DR_STREAM_OPEN fails;
 *   verify = e	what DR_PARALLEL_VERIFY returns;
 *   deviceMap	what DR_STREAM_GET_DEVICE_MAP returns (default 3).
 */
#include <geos.h>
#include <geode.h>
#include <geosdriver.h>
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <timer.h>
#include <streamC.h>
#include <Internal/streamDr.h>
#include <Internal/parallDrFn.h>
#include <Internal/serialDrFn.h>

#define TPORT_UNITS	8

typedef struct {
    Boolean	open;
    FileHandle	out;
    word	busy;		/* QUERY: off line this many more times */
    word	notify;		/* error for the first write */
    word	input;		/* bytes to come in at the first write */
    word	pending;	/* bytes there to read */
    Boolean	written;
    void	*errRoutine;
    word	errData;
    void	*dataRoutine;
    word	dataData;
} TPortUnit;

static TPortUnit units[TPORT_UNITS];

static word ReadKey(const char *key, word def)
{
    word v;

    return InitFileReadInteger("tport", key, &v) ? def : v;
}

static FileHandle Open(const char *name, Boolean truncate)
{
    FileHandle fh;

    FilePushDir();
    FileSetStandardPath(SP_DOCUMENT);
    fh = FileCreate(name, FCF_NATIVE | FILE_ACCESS_RW | FILE_DENY_NONE |
		    (truncate ? FILE_CREATE_TRUNCATE : FILE_CREATE_NO_TRUNCATE),
		    FILE_ATTR_NORMAL);
    FilePopDir();
    if (fh)
	(void) FilePos(fh, 0, FILE_POS_END);
    return fh;
}

static char *Hex(char *p, word v)
{
    static const char digits[] = "0123456789abcdef";
    int i;

    *p++ = ' ';
    for (i = 12; i >= 0; i -= 4)
	*p++ = digits[(v >> i) & 15];
    return p;
}

static void Log(const char *name, const DriverRegs *r)
{
    char line[48], *p = line;
    FileHandle fh;

    while (*name)
	*p++ = *name++;
    p = Hex(p, (word) r->DR_ax);
    p = Hex(p, (word) r->DR_bx);
    p = Hex(p, (word) r->DR_cx);
    *p++ = '\n';
    fh = Open("tport.log", FALSE);
    if (fh) {
	(void) FileWrite(fh, line, (word) (p - line), FALSE);
	FileClose(fh, FALSE);
    }
}

static Boolean OpenUnit(DriverRegs *r)
{
    word u = (word) r->DR_bx;
    char name[] = "tport0.out";
    Boolean fail = FALSE;

    if (u / 2 >= TPORT_UNITS || units[u / 2].open) {
	r->DR_ax = STREAM_DEVICE_IN_USE;
	return TRUE;
    }
    if (!InitFileReadBoolean("tport", "openFail", &fail) && fail) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    name[5] = (char) ('0' + u / 2);
    units[u / 2].out = Open(name, TRUE);
    units[u / 2].open = TRUE;
    units[u / 2].busy = ReadKey("busy", 0);
    units[u / 2].notify = ReadKey("notify", 0);
    units[u / 2].input = ReadKey("input", 0);
    units[u / 2].pending = 0;
    units[u / 2].written = FALSE;
    units[u / 2].errRoutine = units[u / 2].dataRoutine = NULL;
    return FALSE;
}

/* the first write: the notifications the test asked for */
static void FirstWrite(TPortUnit *t)
{
    if (t->written)
	return;
    t->written = TRUE;
    if (t->notify && t->errRoutine) {
	((StreamGeneralNotifyRoutine *) t->errRoutine)
	    (t->errData, t->notify, (word) STREAM_ROLES_WRITER);
	TimerSleep(30);
    }
    if (t->input && t->dataRoutine) {
	t->pending = t->input;
	((StreamGeneralNotifyRoutine *) t->dataRoutine)
	    (t->dataData, t->pending, (word) STREAM_ROLES_READER);
	TimerSleep(30);
    }
}

static Boolean TPortStrategy(word function, DriverRegs *r)
{
    TPortUnit *t;

    switch (function) {
    case DR_INIT:
    case DR_EXIT:
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	return FALSE;
    case DR_STREAM_GET_DEVICE_MAP:
	r->DR_ax = ReadKey("deviceMap", 3);
	Log("map", r);
	return FALSE;
    case DR_STREAM_OPEN:
	Log("open", r);
	return OpenUnit(r);
    case DRV_ESC_QUERY_ESC:
	r->DR_ax = 0;
	return FALSE;
    case DR_PARALLEL_SET_INTERRUPT:	/* of a closed port */
	if ((word) r->DR_bx / 2 >= TPORT_UNITS ||
	    !units[r->DR_bx / 2].open) {
	    Log("setint/flow", r);
	    return FALSE;
	}
	break;
    default:
	break;
    }
    if ((word) r->DR_bx / 2 >= TPORT_UNITS ||
	!units[r->DR_bx / 2].open) {
	Log("closed", r);
	r->DR_ax = STREAM_CLOSED;
	return TRUE;
    }
    t = &units[r->DR_bx / 2];

    switch (function) {
    case DR_STREAM_CLOSE:
	Log("close", r);
	if (t->out)
	    FileClose(t->out, FALSE);
	t->out = 0;
	t->open = FALSE;
	return FALSE;
    case DR_STREAM_SET_NOTIFY:
	Log("notify", r);
	if (r->DR_ax & STREAM_TYPE_READER) {
	    t->dataRoutine = r->DR_farPtr;
	    t->dataData = (word) r->DR_bp;
	} else {
	    t->errRoutine = r->DR_farPtr;
	    t->errData = (word) r->DR_bp;
	}
	return FALSE;
    case DR_STREAM_SET_THRESHOLD:
	Log("thresh", r);
	return FALSE;
    case DR_STREAM_GET_ERROR:
	r->DR_ax = 0;
	return FALSE;
    case DR_STREAM_FLUSH:
    case DR_STREAM_SET_ERROR:
	return FALSE;
    case DR_STREAM_QUERY:
	r->DR_ax = 1024;
	return FALSE;
    case DR_STREAM_WRITE:
	if (t->out)
	    (void) FileWrite(t->out, r->DR_dsSi, (word) r->DR_cx, FALSE);
	FirstWrite(t);
	return FALSE;
    case DR_STREAM_WRITE_BYTE: {
	byte c = (byte) r->DR_cx;
	if (t->out)
	    (void) FileWrite(t->out, &c, 1, FALSE);
	FirstWrite(t);
	return FALSE;
    }
    case DR_STREAM_READ: {
	word n = (word) r->DR_cx, i;
	byte *p = r->DR_dsSi;

	if (n > t->pending)
	    n = t->pending;
	for (i = 0; i < n; i++)
	    p[i] = 'i';
	t->pending = (word) (t->pending - n);
	r->DR_cx = n;
	Log("read", r);
	return FALSE;
    }
    case DR_STREAM_READ_BYTE:
	r->DR_ax = STREAM_WOULD_BLOCK;
	return TRUE;
    /* DR_PARALLEL_MASK_ERROR is DR_SERIAL_SET_FORMAT, and so on: the
     * names say both */
    case DR_PARALLEL_MASK_ERROR:
	Log("mask/format", r);
	return FALSE;
    case DR_PARALLEL_QUERY:
	r->DR_ax = 0;
	if (t->busy) {
	    t->busy--;
	    r->DR_ax = PE_OFFLINE;
	}
	Log("query", r);
	return FALSE;
    case DR_PARALLEL_TIMEOUT:
	Log("timeout", r);
	return FALSE;
    case DR_PARALLEL_RESTART:
	Log("restart", r);
	return FALSE;
    case DR_PARALLEL_VERIFY:
	r->DR_ax = ReadKey("verify", 0);
	Log("verify", r);
	return FALSE;
    case DR_PARALLEL_SET_INTERRUPT:	/* DR_SERIAL_SET_FLOW_CONTROL */
	Log("setint/flow", r);
	return FALSE;
    default:
	Log("other", r);
	return TRUE;
    }
}

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(TPortStrategy), DA_CHARACTER, DRIVER_TYPE_STREAM
};
