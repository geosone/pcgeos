/*
 * dnsdrv.c -- a socket data driver for the test of the resolver library
 * (Port32/Tests/Library/test_resolver.c): what Driver/Socket/Loopback does
 * for datagrams (the ports swap, the packet comes back to the library),
 * with the two things the TCP/IP driver does that the loopback does not:
 * its medium can be opened (DR_SOCKET_MEDIUM_CONNECT_REQUEST) and its
 * addresses have the size of a TCP/IP address (a link ID and an IP address).
 */
#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <geosdriver.h>
#include <heap.h>
#include <lmem.h>
#include <chunkarr.h>
#include <medium.h>
#include <string.h>
#include <Internal/socketDr.h>
#include <netutils32.h>

static SocketClientStrategy *clientStrategy;
static word domainHandle;

static Boolean DnsStrategy(word function, DriverRegs *r);

SocketDriverInfoStruct DriverTable = {
    { DRIVER_STRATEGY(DnsStrategy), 0, DRIVER_TYPE_SOCKET },
    NULL, 0, 0
};

static Boolean
DnsStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_INIT:
    case DR_EXIT:
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	return FALSE;
    case DR_SOCKET_REGISTER:
	clientStrategy = (SocketClientStrategy *) r->DR_farPtr;
	domainHandle = (word) r->DR_bx;
	r->DR_bx = 1;
	r->DR_cx = (sizeof(SequencedHeader) << 8) | sizeof(DatagramHeader);
	r->DR_ax = SDE_NO_ERROR;
	return FALSE;
    case DR_SOCKET_UNREGISTER:
	r->DR_bx = domainHandle;
	return FALSE;
    case DR_SOCKET_SEND_DATAGRAM: {
	MemHandle han = (MemHandle) r->DR_dx;
	ChunkHandle ch = (ChunkHandle) r->DR_bp;
	DatagramHeader *h;
	word port;
	DriverRegs in;

	HugeLMemLock(han);
	h = LMemDeref(ConstructOptr(han, ch));
	port = h->DH_lport;
	h->DH_lport = h->DH_rport;
	h->DH_rport = port;
	h->DH_common.MH_domain = domainHandle;
	HugeLMemUnlock(han);
	memset(&in, 0, sizeof(in));
	in.DR_cx = han;
	in.DR_dx = ch;
	return clientStrategy(SCO_RECEIVE_PACKET, &in);
    }
    case DR_SOCKET_RESOLVE_ADDR:
	if ((word) r->DR_ax >= (word) r->DR_cx)
	    memcpy(r->DR_esDi, r->DR_dsSi, (word) r->DR_cx);
	return FALSE;
    case DR_SOCKET_MEDIUM_CONNECT_REQUEST:
	return FALSE;
    case DR_SOCKET_GET_INFO:
	switch (r->DR_ax) {
	case SGIT_MEDIA_LIST: {
	    MediumType *m = ChunkArrayAppend(ConstructOptr(r->DR_dx, r->DR_si),
					     sizeof(MediumType));

	    if (!m)
		return TRUE;
	    m->MET_manuf = MANUFACTURER_ID_GEOWORKS;
	    m->MET_id = GMID_LOOPBACK;
	    return FALSE;
	}
	case SGIT_MEDIUM_AND_UNIT:
	    r->DR_cx = MANUFACTURER_ID_GEOWORKS;
	    r->DR_dx = GMID_LOOPBACK;
	    r->DR_bx = MUT_NONE;
	    r->DR_bp = 0;
	    return FALSE;
	case SGIT_ADDR_SIZE:
	    r->DR_ax = 9;
	    return FALSE;
	case SGIT_LOCAL_ADDR:
	case SGIT_REMOTE_ADDR:
	    r->DR_ax = 0;
	    return FALSE;
	}
	return TRUE;
    }
    return TRUE;
}
