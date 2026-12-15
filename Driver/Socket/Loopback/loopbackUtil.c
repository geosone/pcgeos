/*
 * loopbackUtil.c -- after loopbackUtil.asm: the loopback connections.  The
 * asm keeps them in a chunk list of the driver's information block; here
 * they are a table (a connection is an entry, its handle the entry's
 * number plus one) under the driver's lock.  A connection is one end:
 * the one it is connected to is its remote connection.
 */
#include "loopbackInt.h"

static LoopbackConn Conns[LOOPBACK_MAX_CONNECTIONS];
static SemaphoreHandle ConnLock;

void
LoopbackInitConnections(void)
{
    ConnLock = ThreadAllocSem(1);
    HandleModifyOwner(ConnLock, GeodeGetCodeProcessHandle());
}

void
LoopbackExitConnections(void)
{
    if (ConnLock) {
	ThreadFreeSem(ConnLock);
	ConnLock = 0;
    }
}

void
LoopbackLock(void)
{
    ThreadPSem(ConnLock);
}

void
LoopbackUnlock(void)
{
    ThreadVSem(ConnLock);
}

/* a new connection (the lock is held); the remote port is as the asm's dx */
LoopbackConn *
LoopbackAddConnection(word remotePort)
{
    word i;

    for (i = 0; i < LOOPBACK_MAX_CONNECTIONS; i++)
	if (!Conns[i].handle) {
	    memset(&Conns[i], 0, sizeof(LoopbackConn));
	    Conns[i].handle = i + 1;
	    Conns[i].localPort = i + 1;
	    Conns[i].remotePort = remotePort;
	    return &Conns[i];
	}
    return NULL;
}

/* the lock is held */
LoopbackConn *
LoopbackFindConnection(word handle)
{
    if (!handle || handle > LOOPBACK_MAX_CONNECTIONS ||
	Conns[handle - 1].handle != handle)
	return NULL;
    return &Conns[handle - 1];
}

/* the lock is held */
void
LoopbackRemoveConnection(word handle)
{
    LoopbackConn *c = LoopbackFindConnection(handle);

    if (c)
	c->handle = 0;
}

/* are there connections? (the lock is held) */
Boolean
LoopbackHasConnections(void)
{
    word i;

    for (i = 0; i < LOOPBACK_MAX_CONNECTIONS; i++)
	if (Conns[i].handle)
	    return TRUE;
    return FALSE;
}

void
LoopbackDestroyAllConnections(void)
{
    word i;

    LoopbackLock();
    for (i = 0; i < LOOPBACK_MAX_CONNECTIONS; i++)
	Conns[i].handle = 0;
    LoopbackUnlock();
}

/* SCOIndicationNew: the call of the library on a thread of its own, the
 * thread of a driver that does not wait for it */
typedef struct {
    Boolean	used;
    word	op;
    DriverRegs	regs;
} NewCall;

static NewCall NewCalls[LOOPBACK_MAX_NEW_CALLS];

static word
LoopbackNewThread(word idx)
{
    DriverRegs r = NewCalls[idx].regs;
    word op = NewCalls[idx].op;

    NewCalls[idx].used = FALSE;
    LoopbackIndication(op, &r);
    return 0;
}

void
LoopbackIndicationNew(word op, DriverRegs *r)
{
    word i;

    LoopbackLock();
    for (i = 0; i < LOOPBACK_MAX_NEW_CALLS && NewCalls[i].used; i++)
	;
    if (i == LOOPBACK_MAX_NEW_CALLS) {
	LoopbackUnlock();
	return;
    }
    NewCalls[i].used = TRUE;
    NewCalls[i].op = op;
    NewCalls[i].regs = *r;
    LoopbackUnlock();
    if (!ThreadCreate(PRIORITY_STANDARD, i, LoopbackNewThread,
		      LOOPBACK_THREAD_STACK_SIZE, GeodeGetCodeProcessHandle()))
	NewCalls[i].used = FALSE;
}
