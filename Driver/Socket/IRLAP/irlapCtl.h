/*
 * irlapCtl.h -- the control hook of the IRLAP driver (Port32/ABI.md 13ig):
 * the strategy function IRLAP_CONTROL takes the pointer to an IrlapCtl in
 * DR_farPtr; a test calls the wire layer and the event dispatch of the
 * driver with it.  What each op takes and returns is at its place in
 * irlapEntry.c (p[] pointers, n[] numbers).
 */
#ifndef _IRLAPCTL_H_
#define _IRLAPCTL_H_

#define IRLAP_CONTROL	0x100

enum {
    IRC_FCS,		/* p0 data, n0 len, n1 init -> n2 fcs */
    IRC_ENCODE,		/* p0 out, n0 size, n1 numBof, n2 socket, n3 addr,
			   n4 ctrl, n5 seq, p1 data, n6 len -> n7 length */
    IRC_READ,		/* p0 station, p1 byte source, p2 data, n0 max,
			   p3 frame -> n1 failed, n2 condition */
    IRC_EVENT,		/* p0 station, n0 event -> n1 index, n2 event */
    IRC_CHECK_FRAME,	/* n0 control -> n1 invalid */
    IRC_SEED,		/* n0 seed */
    IRC_RANDOM8,	/* n0 max -> n1 */
    IRC_RANDOM32,	/* -> n0 */
    IRC_CONNADDR,	/* -> n0 */
    IRC_NEGOTIATE,	/* p0 station, p1 parameters, n0 length -> n1 failed */
    IRC_GET_PARAMS,	/* p0 station, p1 out (21 bytes) -> n0 length */
    IRC_DEFAULT_PARAMS,	/* p0 station: IS_connectionParams = the defaults */
    IRC_PARAM_MASK,	/* n0 table (0 data size, 1 window size, 2 baud), n1 value -> n2 mask, n3 found */
    IRC_ST_INIT,	/* p0 station, p1 env, n0 device address */
    IRC_ST_LOCAL,	/* p0 station, n0 code, n1 cx, n2 dxbp: post a local event */
    IRC_ST_LOCAL_DATA,	/* as IRC_ST_LOCAL, p1 data, n3 size */
    IRC_ST_FRAME,	/* p0 station, n0 address, n1 control, p1 data, n2 size: post a frame */
    IRC_ST_TIMER,	/* p0 station, n0 kind: post a timer expiry */
    IRC_ST_RUN,		/* p0 station -> n0 events handled */
    IRC_ST_FREE,	/* p0 station: free what it holds */
    IRC_PORT_CREATE,	/* p0 line, p1 indicate function, p2 its context, n0 device address -> p3 port */
    IRC_PORT_STATION,	/* p0 port -> p3 its station */
    IRC_PORT_TICK,	/* p0 port: input, timers, events */
    IRC_PORT_DESTROY,	/* p0 port */
    IRC_SERIAL_OPEN,	/* p0 line to fill, n0 port (0 = COM1), n1 SerialBaud -> n2 success */
    IRC_SERIAL_CLOSE,	/* p0 line */
    IRC_HUGE_CREATE,	/* -> n0 a HugeLMem handle */
    IRC_HUGE_DESTROY,	/* n0 handle */
    IRC_HUGE_PACKET,	/* n0 handle, p0 data, n1 size -> n2 han, n3 chunk: a sequenced packet of the data */
    IRC_HUGE_DGRAM,	/* n0 handle, p0 data, n1 size, p1 address, n4 local port, n5 remote port -> n2 han, n3 chunk: a datagram packet */
    IRC_HUGE_TAKE,	/* n0 han, n1 chunk, p0 buffer -> n2 size: copy the data out, free the packet */
    IRC_EVENT_COUNTS	/* n0 state -> n1 local, n2 all, n3 start, n4 handler
			   locals, n5 table size, p1 lookup table, p2 local table */
};

typedef struct {
    unsigned short	op;
    void		*p[4];
    unsigned long	n[10];
} IrlapCtl;

#endif
