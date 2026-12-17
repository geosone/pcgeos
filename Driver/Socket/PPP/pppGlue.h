/*
 * pppGlue.h -- the thin layer between the PPP protocol core (fsm, lcp, ipcp,
 * pap, chap, md5, the frame layer in ppp.goc) and what carries it: the
 * buffers, the way out (the device), the way in (the client) and the clock.
 * In the 16-bit driver pppUtils.asm and pppMain.asm are this layer.  Here a
 * driver, or a test with a software peer, hands the core a PppGlueOps and
 * feeds it bytes and one tick a second; the core knows nothing else about
 * the host.  Stage 1: no serial driver, modem or TCP/IP client yet.
 */
#ifndef _PPPGLUE_H_
#define _PPPGLUE_H_

#include <geos.h>

/* the room a buffer needs before the data: the header, the optr, the frame
 * header (4 bytes) and 4 bytes more (PppPacketHeader + PPP_HEADER_SIZE) */
#define PPP_MIN_HDR_SIZE	20

typedef struct {
    /* bytes for the line, framed and escaped (PPPDeviceWrite) */
    void (*write)(void *ctx, const byte *data, word len);
    /* the physical connection is closed (PPPDeviceClose) */
    void (*closeDevice)(void *ctx);
    /* IPCP is open: the addresses are known (PPPLinkOpened) */
    void (*linkOpened)(void *ctx);
    /* the link is down (PPPLinkClosed), error as in socket.h or 0 */
    void (*linkClosed)(void *ctx, int error);
    /* an IP datagram from the peer (PPPDeliverPacket) */
    void (*deliver)(void *ctx, const byte *data, word len);
    void *ctx;
    /* instead of deliver: the buffer itself (the client frees it) */
    void (*deliverPacket)(void *ctx, optr buffer, word size);
} PppGlueOps;

/* the owner sets its ops, then calls PPPSetup (ppp.goc) once */
extern void PppGlueAttach(const PppGlueOps *ops);
/* free the buffer heap */
extern void PppGlueDetach(void);
/* the device is open (the line is up): PPPDeviceClose then closes it once */
extern void PppGlueDeviceOpened(void);
/* the domain handle of the client, put in the buffers */
extern void PppGlueSetDomain(word domain);
/* the optr of a buffer, stored behind its header (before ppp_ip_output) */
extern void PppGlueSetOptr(void *packet, optr buffer);

/* the control function of the test hook of the driver strategy (pppEntry.c) */
#define PPP_CONTROL	0x100
enum {
    PC_ATTACH,		/* DR_farPtr = PppGlueOps *: PPPSetup */
    PC_USER,		/* DR_farPtr = PppTestUser *: name and secret */
    PC_OPEN,		/* active open: LCP open, the lower layer up */
    PC_CLOSE,		/* LCP close */
    PC_INPUT,		/* DR_farPtr bytes from the line, DR_cx count */
    PC_TICK,		/* one second */
    PC_STATE,		/* DR_ax lcp state, DR_bx ipcp state, DR_cx/DR_dx our
			   address (low/high), DR_si/DR_di peer's, DR_bp: the
			   authentication done (bit 0 PAP, bit 1 CHAP) */
    PC_DETACH,
    PC_SEND		/* DR_farPtr an IP datagram, DR_cx its length: out through PPP */
};

typedef struct {
    const char *user;
    const char *secret;
} PppTestUser;

#endif /* _PPPGLUE_H_ */
