/*
 * semaphore.c -- after semaphore.asm and the semaphore C stubs of
 * netC.asm: the network-based semaphores (the driver's).
 */
#include "netInt.h"
#include <Ansi/string.h>

static void Regs(DriverRegs *r, word sub)
{
    memset(r, 0, sizeof(*r));
    r->DR_ax = sub;
}

/*
 * NetOpenSem: open (create) the semaphore of the name with the initial
 * value (at most 127) and the poll interval in ticks (0: never wait).
 * Returns the handle, 0 for an error.
 */
MemHandle _pascal NetOpenSem(char *semName, int initValue,
			     word pollIntervalTicks)
{
    DriverRegs r;

    Regs(&r, NSF_OPEN);
    r.DR_dsSi = semName;
    r.DR_cx = (word) initValue;
    r.DR_dx = pollIntervalTicks;
    r.DR_bx = 0;			/* our own PSP */
    if (NetCallDriver(DR_NET_SEMAPHORE_FUNCTION, &r))
	return 0;
    return (MemHandle) (r.DR_cx & 0xffff);
}

/*
 * NetPSem: wait on the semaphore, at most `timeoutTicks'.  TRUE: got it,
 * FALSE: timeout.  (The asm stub returned -1 for the timeout also: its
 * error branch jumped to the line that loads -1.)
 */
Boolean _pascal NetPSem(MemHandle semHandle, word timeoutTicks)
{
    DriverRegs r;

    Regs(&r, NSF_P);
    r.DR_cx = semHandle;
    r.DR_dx = timeoutTicks;
    return !NetCallDriver(DR_NET_SEMAPHORE_FUNCTION, &r);
}

void _pascal NetVSem(MemHandle semHandle)
{
    DriverRegs r;

    Regs(&r, NSF_V);
    r.DR_cx = semHandle;
    (void) NetCallDriver(DR_NET_SEMAPHORE_FUNCTION, &r);
}

void _pascal NetCloseSem(MemHandle semHandle)
{
    DriverRegs r;

    Regs(&r, NSF_CLOSE);
    r.DR_cx = semHandle;
    (void) NetCallDriver(DR_NET_SEMAPHORE_FUNCTION, &r);
}

/* NetVAllSem, NetInfoSem: empty in the asm too */
void _pascal NetVAllSem(MemHandle semHandle)
{
    (void) semHandle;
}

void _pascal NetInfoSem(MemHandle semHandle)
{
    (void) semHandle;
}
