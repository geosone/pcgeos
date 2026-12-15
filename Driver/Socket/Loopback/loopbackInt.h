/*
 * loopbackInt.h -- the loopback socket driver (Driver/Socket/Loopback) in
 * C: what its files share.  The driver is the one of the asm: a link or
 * data driver (the library says which, DR_SOCKET_REGISTER) whose
 * datagrams and data come back to the socket library as received.
 */
#ifndef _LOOPBACKINT_H_
#define _LOOPBACKINT_H_

#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <geosdriver.h>
#include <heap.h>
#include <lmem.h>
#include <chunkarr.h>
#include <medium.h>
#include <sem.h>
#include <thread.h>
#include <string.h>
#include <Internal/socketDr.h>
#include <netutils32.h>

#define LOOPBACK_CLIENT_HANDLE		1
#define LOOPBACK_THREAD_STACK_SIZE	2048

/* the state of the driver (the asm's dgroup) */
typedef struct {
    SocketClientStrategy *clientStrategy;
    word	domainHandle;
    byte	driverType;
    char	domainName[64];
} LoopbackState;

extern LoopbackState Loopback;

/* loopbackPrefCtrl.goc: the preference controller (SGIT_PREF_CTRL) */
extern ClassStruct LoopbackPreferenceControlClass;

/* the client operation: the library's strategy */
extern Boolean LoopbackIndication(word operation, DriverRegs *r);

/* loopbackUtil.c: the connections */
#define LOOPBACK_MAX_CONNECTIONS	64
#define LOOPBACK_MAX_NEW_CALLS		16
#define LCS_DEAD			0x0001	/* cannot transmit data */
#define LCS_PENDING			0x0002	/* waits for DR_SOCKET_ATTACH */

typedef struct {
    word	handle;			/* 0: not in use */
    word	status;
    SemaphoreHandle sem;
    word	localPort, remotePort;	/* used for data connections */
    word	remote;			/* the handle of the other end */
} LoopbackConn;

extern void LoopbackInitConnections(void);
extern void LoopbackExitConnections(void);
extern void LoopbackLock(void);
extern void LoopbackUnlock(void);
extern LoopbackConn *LoopbackAddConnection(word remotePort);
extern LoopbackConn *LoopbackFindConnection(word handle);
extern void LoopbackRemoveConnection(word handle);
extern Boolean LoopbackHasConnections(void);
extern void LoopbackDestroyAllConnections(void);
extern void LoopbackIndicationNew(word op, DriverRegs *r);

extern Boolean LoopbackStrategy(word function, DriverRegs *r);

#endif
