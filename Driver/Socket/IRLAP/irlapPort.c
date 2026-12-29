/*
 * irlapPort.c -- a station on a line (the glue of the IRLAP driver that the
 * asm has in irlapUtil.asm and irlapInitExit.asm: the serial input that is cut
 * into frames, the timers, the event loop; Port32/ABI.md 13ig).  The line is
 * an IrlapLine (the serial driver in irlapSerial.c, or a file of the host in a
 * test); there is no thread: whoever owns the port calls IrlapPortTick
 * regularly (the driver thread does every 3 ticks, as the PPP driver polls
 * its serial input).  Timers count in ticks (1/60 s) of TimerGetCount.
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include <timer.h>
#include "irlapInt.h"

#define PORT_MAX_TIMERS	16
#define PORT_INPUT_SIZE	2400

typedef struct {
    dword	token;
    byte	kind;
    dword	due;
} PortTimer;

struct IrlapPort {
    IrlapStation	st;
    IrlapLine		line;
    void		(*indicate)(void *ctx, const IrlapIndication *ind);
    void		*ictx;
    PortTimer		timers[PORT_MAX_TIMERS];
    dword		nextToken;
    byte		in[PORT_INPUT_SIZE];
    word		inLen;
};

static Boolean
PortWrite(void *ctx, const byte *buf, word len)
{
    IrlapPort *p = ctx;

    return p->line.write(p->line.ctx, buf, len) ? FALSE : TRUE;
}

static dword
PortTimerStart(void *ctx, byte kind, word ticks)
{
    IrlapPort *p = ctx;
    int i;

    for (i = 0; i < PORT_MAX_TIMERS; i++) {
	if (!p->timers[i].token) {
	    p->timers[i].token = ++p->nextToken;
	    p->timers[i].kind = kind;
	    p->timers[i].due = TimerGetCount() + ticks;
	    return p->timers[i].token;
	}
    }
    return 0;
}

static void
PortTimerStop(void *ctx, dword token)
{
    IrlapPort *p = ctx;
    int i;

    for (i = 0; i < PORT_MAX_TIMERS; i++) {
	if (p->timers[i].token == token) {
	    p->timers[i].token = 0;
	}
    }
}

static dword
PortCount(void *ctx)
{
    (void) ctx;
    return TimerGetCount();
}

static Boolean
PortMediaBusy(void *ctx)
{
    (void) ctx;
    return FALSE;
}

static void
PortIndicate(void *ctx, const IrlapIndication *ind)
{
    IrlapPort *p = ctx;

    if (p->indicate) {
	p->indicate(p->ictx, ind);
    }
}

static void
PortSleep(void *ctx, word ticks)
{
    IrlapPort *p = ctx;

    (void) p;
    TimerSleep(ticks);
}

static void
PortSetBaud(void *ctx, word baud)
{
    IrlapPort *p = ctx;

    if (p->line.setBaud) {
	p->line.setBaud(p->line.ctx, baud);
    }
}

IrlapPort *
IrlapPortCreate(const IrlapLine *line, dword devAddr,
		void (*indicate)(void *ctx, const IrlapIndication *ind),
		void *ictx)
{
    IrlapPort *p = calloc(1, sizeof(IrlapPort));
    IrlapEnv env;

    if (!p) {
	return NULL;
    }
    p->line = *line;
    p->indicate = indicate;
    p->ictx = ictx;
    memset(&env, 0, sizeof(env));
    env.ctx = p;
    env.write = PortWrite;
    env.timerStart = PortTimerStart;
    env.timerStop = PortTimerStop;
    env.getCount = PortCount;
    env.mediaBusy = PortMediaBusy;
    env.indicate = PortIndicate;
    env.sleep = PortSleep;
    env.setBaud = PortSetBaud;
    IrlapInitStation(&p->st, &env, devAddr);
    return p;
}

IrlapStation *
IrlapPortStation(IrlapPort *p)
{
    return &p->st;
}

void
IrlapPortDestroy(IrlapPort *p)
{
    if (p) {
	IrlapFreeStation(&p->st);
	free(p);
    }
}

typedef struct {
    const byte	*d;
    word	n, at;
} MemSrc;

static int
MemGet(void *ctx)
{
    MemSrc *m = ctx;

    return m->at < m->n ? m->d[m->at++] : -1;
}

/* the frames that are complete in the input: up to an EOF */
static void
PortInput(IrlapPort *p)
{
    for (;;) {
	word eof, used;
	MemSrc m;
	IrlapByteSource src;
	IrlapRxFrame fr;
	IrlapCondition err;
	byte data[2400];

	for (eof = 0; eof < p->inLen && p->in[eof] != IRLAP_EOF; eof++) {
	}
	if (eof >= p->inLen) {
	    if (p->inLen >= PORT_INPUT_SIZE) {
		p->inLen = 0;			/* noise without an end */
	    }
	    return;
	}
	used = (word) (eof + 1);
	m.d = p->in;
	m.n = used;
	m.at = 0;
	src.getByte = MemGet;
	src.ctx = &m;
	if (!IrlapReadFrame(&p->st, &src, data, sizeof(data), &fr, &err)) {
	    IrlapPostFrame(&p->st, fr.addr, fr.ctrl, data, fr.dataSize);
	}
	memmove(p->in, p->in + used, (size_t) (p->inLen - used));
	p->inLen = (word) (p->inLen - used);
    }
}

/* the input of the line, the timers that ran out, the events */
void
IrlapPortTick(IrlapPort *p)
{
    int i, n;
    dword now = TimerGetCount();

    while (p->inLen < PORT_INPUT_SIZE &&
	   (n = p->line.read(p->line.ctx, p->in + p->inLen,
			     (word) (PORT_INPUT_SIZE - p->inLen))) > 0) {
	p->inLen = (word) (p->inLen + n);
	PortInput(p);
    }
    for (i = 0; i < PORT_MAX_TIMERS; i++) {
	if (p->timers[i].token && (sdword) (now - p->timers[i].due) >= 0) {
	    byte kind = p->timers[i].kind;

	    p->timers[i].token = 0;
	    IrlapPostTimer(&p->st, kind);
	}
    }
    (void) IrlapRunEvents(&p->st);
}
