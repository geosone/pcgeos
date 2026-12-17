/*
 * pppEntry.c -- the driver table and strategy of the PPP driver.  Stage 1
 * (Port32/ABI.md 13dm): the strategy has the standard functions and the
 * control hook of pppGlue.h that a test uses to drive the core with a
 * software peer; the socket driver functions (pppMain.asm) come with the
 * serial driver and the TCP/IP client.
 */
#include <ppp.h>
#include <driver.h>
#include <geosdriver.h>
#include <heap.h>
#include <string.h>
#include "pppGlue.h"

extern void PPPSetup(void);
extern void PPPSetUsername(int unit, Handle name, int len);
extern void PPPSetSecret(int unit, Handle secret, int len);
extern void PPPProcessInput(unsigned char *read_buffer, unsigned short len);
extern void PPPHandleTimeout(void);
extern void PPPReset(void);
extern void ppp_ip_output(int unit, PACKET *packet);

static Boolean PppStrategy(word function, DriverRegs *r);
extern Boolean PppSocketStrategy(word function, DriverRegs *r);

SocketDriverInfoStruct DriverTable = {
    { DRIVER_STRATEGY(PppStrategy), 0, DRIVER_TYPE_SOCKET },
    NULL, 0, 0
};

static Handle
CopyString(const char *s, int *len)
{
    MemHandle mh;
    char *p;

    *len = s ? (int) strlen(s) : 0;
    if (!*len)
	return 0;
    mh = MemAlloc(*len, HF_SWAPABLE | HF_SHARABLE, 0);
    if (!mh)
	return 0;
    p = MemDeref(mh);
    memcpy(p, s, *len);
    return mh;
}

static void
Control(DriverRegs *r)
{
    switch (r->DR_ax) {
    case PC_ATTACH:
	PppGlueAttach((const PppGlueOps *) r->DR_farPtr);
	PPPSetup();
	break;
    case PC_USER: {
	const PppTestUser *u = (const PppTestUser *) r->DR_farPtr;
	int l;
	Handle h;

	h = CopyString(u->user, &l);
	PPPSetUsername(0, h, l);
	h = CopyString(u->secret, &l);
	PPPSetSecret(0, h, l);
	break;
    }
    case PC_OPEN:
	PppGlueDeviceOpened();
	lcp_open(0);
	lcp_lowerup(0);
	break;
    case PC_CLOSE:
	lcp_close(0);
	break;
    case PC_INPUT:
	PPPProcessInput((unsigned char *) r->DR_farPtr, (word) r->DR_cx);
	break;
    case PC_TICK:
	PPPHandleTimeout();
	break;
    case PC_STATE:
	r->DR_ax = lcp_fsm[0].state;
	r->DR_bx = ipcp_fsm[0].state;
	r->DR_cx = (word) ipcp_gotoptions[0].ouraddr;
	r->DR_dx = (word) (ipcp_gotoptions[0].ouraddr >> 16);
	r->DR_si = (word) ipcp_heroptions[0].heraddr;
	r->DR_di = (word) (ipcp_heroptions[0].heraddr >> 16);
	r->DR_bp = (pap[0].us_clientstate == PAPCS_OPEN ? 1 : 0) |
		   (chap[0].us_client_state == CHAP_OPEN ? 2 : 0);
	break;
    case PC_SEND: {
	PACKET *p = PPPAllocBuffer((word) r->DR_cx);

	if (p) {
	    memcpy(PACKET_DATA(p), r->DR_farPtr, r->DR_cx);
	    ppp_ip_output(0, p);
	}
	r->DR_ax = p != NULL;
	break;
    }
    case PC_DETACH:
	PPPReset();
	PppGlueDetach();
	break;
    }
}

static Boolean
PppStrategy(word function, DriverRegs *r)
{
    if (function == PPP_CONTROL) {
	Control(r);
	return FALSE;
    }
    return PppSocketStrategy(function, r);
}
