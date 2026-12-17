/*
 * tcpipInt.h -- the TCP/IP socket driver (Driver/Socket/TCPIP) in C: what
 * its files share (tcpip.def, tcpipGlobal.def and the variables of
 * tcpipEntry.asm).
 *
 * The 16-bit driver has C files (the protocols: ip, udp, icmp, tcp) and
 * asm files (the driver interface tcpipEntry, the links tcpipLink, the TCP
 * sockets tcpipSocket, the C stubs tcpipUtils, the DHCP client tcpipDhcp,
 * the address controller tcpipAddrCtrl).  The port has a C file for each
 * asm file and builds the protocol files from the original sources
 * (GEOS_PORT32 sections where the 16-bit layout cannot be kept).
 *
 * What differs from the asm (Port32/ABI.md section 13db):
 *  - the state is C structures and variables, not LMem chunk arrays (the
 *    link table);
 *  - the driver's thread is a thread with a mailbox (messages with "call"
 *    semantics), not a process class; the half-second timer is the
 *    mailbox's timeout;
 *  - a socket driver is a C driver, registers in DriverRegs
 *    (Include/Internal/socketDr.def, CInclude/Internal/socketDr.h).
 */
#ifndef _TCPIPINT_H_
#define _TCPIPINT_H_

#include <geos.h>
#include <ec.h>
#include <geode.h>
#include <library.h>
#include <chunkarr.h>
#include <driver.h>
#include <geosdriver.h>
#include <heap.h>
#include <lmem.h>
#include <medium.h>
#include <sem.h>
#include <thread.h>
#include <timer.h>
#include <file.h>
#include <initfile.h>
#include <resource.h>
#include <sockmisc.h>
#include <Ansi/string.h>
#include <Internal/socketDr.h>
#include <geoMisc.h>
#include <netutils32.h>
/* the 16-bit calling convention words and the data segment loads of the
 * C files of the protocols */
#define CALLCONV
#include <ip.h>
#include <tcp.h>
#include <udp.h>
#include <icmp.h>
#include <rawIp.h>
#include <tcpip.h>
#include <tcpipLog.h>

/* tcpip.def */
#define TCP_LINK_OPEN_WAIT_TIME		(60*60*2)
#define HUGELMEM_ALLOC_WAIT_TIME	30
#define DEFAULT_OUTPUT_QUEUE_MAX	4096
#define TCPIP_NO_WAITER			0
#define TCPIP_WAITER_EXISTS		1
#define TCPIP_TIMEOUT_INTERVAL		30	/* ticks: half a second */
#define MIN_OPTIMAL_BLOCK_SIZE		100
#define MAX_OPTIMAL_BLOCK_SIZE		8000
#define TCPIP_MAX_INPUT_QUEUE		500
#define TCPIP_THREAD_STACK_SIZE		16384
#define TCPIP_SEQUENCED_PACKET_HDR_SIZE	(2 + sizeof(SequencedHeader))
#define TCPIP_DATAGRAM_PACKET_HDR_SIZE \
	(sizeof(struct udpiphdr) + sizeof(DatagramHeader))
#define LOOPBACK_LOCAL_IP_ADDR		0x010200c0UL
#define GEOS_WELL_KNOWN_TCP_PORT	0xdead
#define LOOPBACK_NET			127

/* (resource.h declares GeodeLoadDGroup before this) */
#define GeodeLoadDGroup(x)	((void) 0)

#define TCPIP_PROTO_MAJOR		SOCKET_PROTO_MAJOR
#define TCPIP_PROTO_MINOR		SOCKET_PROTO_MINOR

/* RegisterStatus: the client handle is the mask */
#define RS_DATA		0x01
#define RS_LINK		0x02
#define RS_RAW_IP	0x04

typedef struct {
    word		CI_domain;	/* domain handle of the client */
    SocketClientStrategy *CI_entry;	/* its client strategy */
} ClientInfo;

typedef struct {
    ClientInfo	TCI_data;	/* TCP/IP as a data driver */
    ClientInfo	TCI_link;	/* as a link driver */
    ClientInfo	TCI_rawIp;	/* raw IP */
} TcpipClientInfo;

/* links: the index in the link table is the domain handle */
#define MAIN_LINK_DOMAIN_HANDLE		1
#define NUM_FIXED_LINK_ENTRIES		2
#define DEFAULT_LINK_MTU		1500
#define MAX_LINK_MTU			65535
#define MAX_LINKS			16

typedef enum { LS_CLOSED, LS_CLOSING, LS_OPENING, LS_OPEN } LinkState;
#define LO_ALWAYS_BUSY	0x01

typedef struct {
    byte	LCB_state;		/* LinkState */
    GeodeHandle	LCB_drvr;		/* the link driver */
    DriverStrategy *LCB_strategy;	/* its strategy routine */
    byte	LCB_minHdr;		/* min header size of its protocol */
    word	LCB_mtu;		/* max transmission unit */
    dword	LCB_localAddr;		/* local address of the connection */
    word	LCB_connection;		/* link connection handle */
    word	LCB_clientHan;		/* client handle */
    byte	LCB_options;		/* LO_ALWAYS_BUSY */
    word	LCB_semCount;		/* blockers on LCB_sem */
    SemaphoreHandle LCB_sem;		/* for the main link to open */
    word	LCB_closeCount;
    SemaphoreHandle LCB_closeSem;	/* for the main link to close */
    word	LCB_error;		/* error for the main link's opens */
    word	LCB_lastError;
    word	LCB_openCount;
    word	LCB_linkSize;		/* size of the link address */
    byte	*LCB_linkAddr;		/* the link address (malloc) */
} LinkControlBlock;

/* the messages of the driver's thread (tcpip.goc's MSG_TCPIP_*) */
typedef enum {
    MSG_TCPIP_OPEN_CONNECTION_ASM = 1,
    MSG_TCPIP_CLOSE_CONNECTION_ASM,
    MSG_TCPIP_RESET_CONNECTION_ASM,
    MSG_TCPIP_ACCEPT_CONNECTION_ASM,
    MSG_TCPIP_SEND_DATA_ASM,
    MSG_TCPIP_SEND_DATAGRAM_ASM,
    MSG_TCPIP_RECEIVE_DATA_ASM,
    MSG_TCPIP_TIMEOUT_OCCURRED_ASM,
    MSG_TCPIP_DELETE_LINK_ASM,
    MSG_TCPIP_DESTROY_CONNECTIONS_ASM,
    MSG_TCPIP_SEND_RAW_IP_ASM,
    MSG_TCPIP_DHCP_RENEW_TIMER_ASM,
    MSG_TCPIP_DHCP_RENEW_NOW_ASM
} TcpipMessage;

/* the C library's malloc lists belong to the geode of the thread that calls
 * it: the driver's blocks are the driver's own (its thread, the socket
 * library's threads and the link drivers' threads all use them) */
static inline void *Alloc(word n)
{ return _Malloc(n, GeodeGetCodeProcessHandle(), 1); }
static inline void *ReAlloc(void *p, word n)
{ return _ReAlloc(p, n, GeodeGetCodeProcessHandle()); }
static inline void Free(void *p)
{ if (p) _Free(p, GeodeGetCodeProcessHandle()); }

/*
 * The TCP connections (tcpip.def's TcpSocket): a record in a list, found by
 * its handle (a word the socket library keeps).  The output queue holds the
 * data buffers (HugeLMem chunks) that are not acked yet; a link connection
 * (local port GEOS_WELL_KNOWN_TCP_PORT) has an input queue of the buffers
 * that do not make a packet yet.
 */
#define TCB_BLOCK_SIZE			512
#define CONNECTION_DESTRUCT_TIME	6	/* 30 intervals is 3 secs */

typedef enum {
    TSS_NEW = 1, TSS_OPEN, TSS_CONNECTING, TSS_DISCONNECTING, TSS_CLOSED,
    TSS_CONNECT_REQUESTED, TSS_DEAD
} TcpSocketState;

typedef struct TcpBufElt {
    struct TcpBufElt *next;
    optr	data;
} TcpBufElt;

typedef struct TcpSocket {
    struct TcpSocket *next;
    word	handle;
    byte	state;		/* TcpSocketState */
    word	localPort, remotePort;
    dword	localAddr, remoteAddr;
    word	link;		/* domain handle of the link */
    optr	tcb;
    TcpBufElt	*outHead, *outTail;	/* the output queue */
    word	outSize;	/* bytes in it */
    word	maxData;	/* its approximate maximum */
    word	pendingData;	/* bytes that wait for room in it */
    SemaphoreHandle sendSem;
    Boolean	linkConn;	/* has an input queue */
    TcpBufElt	*inHead, *inTail;
    word	packetSize;	/* size of the next packet, 0: unknown */
    word	bytesRecvd;	/* bytes in the input queue */
    SemaphoreHandle sem;	/* the driver calls wait on it */
    byte	waiter;		/* a thread waits on sem */
    word	destructTime;
    word	error;		/* SocketDrError */
} TcpSocket;

/* the state of the driver (the asm's dgroup) */
typedef struct {
    ThreadHandle	driverThread;	/* the thread of the driver, or 0 */
    SemaphoreHandle	mbLock;		/* the thread's mailbox */
    SemaphoreHandle	mbSem;		/* counts the messages */
    struct TcpipMsgRec	*mbHead, *mbTail;
    Boolean		mbQuit;		/* the thread ends */
    SemaphoreHandle	exitSem;	/* the thread has ended */
    HugeLMemHandle	hugeLMemBlock;
    SemaphoreHandle	taskSem;	/* TcpipGainAccess */
    SemaphoreHandle	regSem;		/* registrations */
    word		regStatus;	/* RS_* */
    TcpipClientInfo	clients;
    byte		minDgramHdr;
    /* the link table */
    SemaphoreHandle	linkLock;
    LinkControlBlock	*links[MAX_LINKS];
    word		numLinks;
    /* the input queue: packets the links gave us */
    SemaphoreHandle	inLock;
    struct TcpipInEntry	*inHead, *inTail;
    word		inCount;
    /* the TCP connections (tcpipSocket.c) */
    SemaphoreHandle	sockLock;
    TcpSocket		*sockets;
    word		numSockets;
    word		lastHandle;
    /* DHCP (tcpipDhcp.goc) */
    ThreadHandle	dhcpThread;
    DriverStrategy	*dhcpStrategy;
    dword		dhcpCookie;
    dword		dhcpRenewTime, dhcpRebindTime, dhcpExpireTime;
    dword		dhcpTimerDeadline;	/* ticks, 0: no timer */
    dword		dhcpTimerPeriod;	/* ticks, 0: one shot */
    word		dhcpTimerMsg;
    byte		dhcpServerIp[4];
    SemaphoreHandle	dhcpLock;
#ifdef ERROR_CHECK
    word		dropCount;
#endif
} TcpipState;

extern TcpipState Tcpip;

/* tcpipEntry.c */
extern Boolean TcpipStrategy(word function, DriverRegs *r);
extern Boolean TcpipClientStrategy(word operation, DriverRegs *r);
extern void TcpipGainAccess(void);
extern void TcpipReleaseAccess(void);
extern Boolean TcpipCreateThread(void);
extern void TcpipDestroyThread(void);
extern word TcpipSendMsg(TcpipMessage msg, word cx, word dx, optr buf,
			 Boolean call);
extern Boolean TcpipOnDriverThread(void);
extern Boolean TcpipCheckLinkIsMain(const char *domain, GeodeHandle drvr,
				    word clientHan, word minHdr,
				    DriverStrategy *strategy);

/* tcpipProc.c: the driver's thread (tcpip.goc) */
extern word TcpipThread(word arg);
extern word TcpipProcessMessage(TcpipMessage msg, word cx, word dx,
				optr buf);
extern void TcpipConfigureProtocols(void);
extern void IpInit(void);
extern void IpExit(void);
extern void UdpInit(void);
extern void IpTimeoutHandler(void);

/* tcpipLink.c: the link table (the asm leaves it locked after
 * LinkTableGetEntry: LinkTableUnlock) */
extern Boolean LinkCreateLinkTable(void);
extern void LinkTableDestroyTable(void);
extern LinkControlBlock *LinkTableGetEntry(word link);
extern void LinkTableUnlock(void);
extern word LinkTableAddEntry(DriverStrategy *strategy, byte minHdr,
			      word clientHan, GeodeHandle drvr);
extern void LinkCloseAllLinks(void);
extern void LinkRemoveEntry(word link);
extern Boolean LinkCheckIfLoopback(const byte *addr, word *link);
extern Boolean LinkCheckOpen(const byte *addr, word *link);
extern Boolean LinkOpenConnection(const byte *addr, word timeout,
				  word *result);
extern Boolean LinkResolveLinkAddr(const byte *linkAddr, word linkSize,
				   byte *buf, word bufSize, word *outSize);
extern void LinkStopLinkResolve(const byte *linkAddr, word linkSize);
extern GeodeHandle LinkLoadLinkDriver(void);
extern void LinkUnloadLinkDriver(GeodeHandle drvr);
extern Boolean LinkGetMediumAndUnit(DriverRegs *r);
extern Boolean LinkGetMediumAndUnitConnection(const MediumAndUnit *mau,
					      byte *destBuf, word destSize,
					      word *link, word *size);
extern void LinkSendNotification(word type);

/* the types of status notifications (TSNT_*; gcnlist.goh) */
#define TSNT_CLOSED	0
#define TSNT_CLOSING	1
#define TSNT_OPENING	2
#define TSNT_OPEN	3

/* tcpipSocket.c */
extern Boolean TSocketLoadSocketLibrary(byte connType);
extern Boolean TSocketFindSocketOfDomain(word type);
extern Boolean TSocketGetAddr(DriverRegs *r, Boolean local);
extern Boolean TcpipGetAddrCtrl(DriverRegs *r);
extern word TSocketGetNumSockets(void);
extern Boolean TSocketCheckLinkBusy(word link);
extern void TSocketResetConnectionsOnLink(word link, word error);
extern Boolean TSocketCreateSocketList(void);
extern void TSocketDestroySocketList(void);
extern Boolean TSocketCreateConnection(word *result);
extern Boolean TSocketStoreConnectionInfo(word link, word connection,
					  dword remoteAddr, word rport,
					  word lport, word *error);
extern void TSocketDestroyConnection(word connection);
extern word TSocketNewOutputData(word connection, word size, optr data);
extern Boolean TSocketCheckIfConnected(word connection, word error);
extern TcpSocket *TSocketSetStateAndGetSem(word connection, byte state,
					   SemaphoreHandle *sem);
extern Boolean TSocketFindOpenConnection(dword remoteAddr, word lport,
					 word rport, word *connection);
extern Boolean TSocketExists(word connection);
extern word TSocketGetError(word connection);
#define NEW_OUTPUT_FULL		0xffff
extern void TSocketLockList(void);
extern void TSocketUnlockList(void);
extern TcpSocket *TSocketFindHandleNoLock(word connection);
extern Boolean TSocketFindDuplicate(dword remoteAddr, word lport, word rport);

/* tcpUtils.c: the TCB */
extern void TcpInitTCB(struct tcpcb *tcb, dword src, dword dst, word lport,
		       word rport);
extern void TcpFreeTCB(optr tp);
extern void TcpError(TcpSocketRef tcpSocket, optr tp, word code);
extern void TcpSetOption(word connection, word optionType, word optionValue);
extern word TcpGetOption(word connection, word optionType);
extern word TcpOutput(optr tp, word socket);

/* tcpipDhcp.goc: the DHCP client */
extern void TcpipStartDhcp(word link, word domain);
extern void TcpipDhcpTimerCheck(void);
extern void TcpipDhcpStop(void);
/* tcpipEntry.c: what the DHCP client tells the links */
extern void TcpipDhcpLinkOpened(word domain, const byte *addr);
extern void TcpipDhcpLinkClosed(word domain, word error);
extern dword TcpipDhcpLocalAddr(word domain, word *connection);
extern word TcpipDhcpLinkAddr(word domain, byte *buf, word max);

/* tcpipUtils.c: the input queue */
extern Boolean TcpipEnqueuePacket(optr buffer, Boolean *full);
extern void TcpipDestroyInputQueue(void);

/* tcpipEntry.c / tcpipUtils.c */
extern Boolean TcpipCheckValidIPAddr(dword addrNetworkOrder);
extern Boolean TcpipResolveIPAddr(const byte *name, word nameSize,
				  dword *addr, word *error);

/* IpLoopback lives in ipOutput.c */
extern void IpLoopback(optr dataBuffer);

/* the driver's string constants (tcpipEntry.asm's Strings resource) */
#define TCPIP_CATEGORY		"tcpip"
#define TCPIP_LINK_KEY		"link"
#define TCPIP_LINK_PERM_KEY	"linkPermName"
#define TCPIP_LINK_DOMAIN_KEY	"linkDomain"
#define TCPIP_DOMAIN_STRING	"tcpip"
#define TCPIP_LINK_DOMAIN_STRING "tcpip_geos"
#define TCPIP_REFUSE_SUSPEND_STRING "Network connections exist."

#endif /* _TCPIPINT_H_ */
