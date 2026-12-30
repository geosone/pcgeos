/*
 * portemulatorClose.c -- closing the port (portemulatorClose.asm).
 * Port32/ABI.md 13ii.
 */
#include "../ircommInt.h"

void PortEmulatorDisconnect(IrSerialPortData *p)
{
    (void) IrCommDisconnectRequest(p);	/* IDR_USER_REQUEST */
}

static void DestroyStream(StreamToken s, sword how)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_bx = s;
    r.DR_ax = (dword) how;
    (void) StreamStrategy(DR_STREAM_DESTROY, &r);
}

static StreamToken TakeStream(StreamToken *which)
{
    StreamToken s;

    ghal_crit_enter();
    s = *which;
    *which = 0;
    ghal_crit_leave();
    return s;
}

/*
 * PortEmulatorDestroyStreams: the streams go (how: STREAM_LINGER or
 * STREAM_DISCARD); with STREAM_LINGER the data are sent (the asm ends
 * the thread first, and the stream lingers on a rest that only the
 * flush timer would send), and then we wait until all that was sent is
 * acknowledged.
 */
void PortEmulatorDestroyStreams(IrSerialPortData *p, sword how)
{
    StreamToken in, out;

    (void) ThreadPSem(streamSemaphore);
    in = TakeStream(&p->ISPD_inStream);
    if (in)
	DestroyStream(in, how);
    if (p->ISPD_outStream) {
	if (how != STREAM_DISCARD) {
	    (void) ThreadPSem(outputSem);
	    PortEmulatorFlushData(p);
	    ThreadVSem(outputSem);
	}
	p->ISPD_send &= (byte) ~ICSF_TIMER;
	out = TakeStream(&p->ISPD_outStream);
	if (out)
	    DestroyStream(out, how);
    }
    IrCommStopThread();			/* PortEmulatorDestroyQueue */
    if (how != STREAM_DISCARD && p->ISPD_client) {
	/* wait for the data to be acknowledged (the asm asks as fast as
	 * the answers come) */
	while (IrCommStatusRequest(p))
	    TimerSleep(6);
    }
    ThreadVSem(streamSemaphore);
}

void PortEmulatorClearNotifiers(IrSerialPortData *p)
{
    p->ISPD_modemEvent.SN_type = SNM_NONE;
    p->ISPD_dataEvent.SN_type = SNM_NONE;
    p->ISPD_errorEvent.SN_type = SNM_NONE;
    p->ISPD_passiveEvent.SN_type = SNM_NONE;
}

/* PortEmulatorCleanup: the TinyTP client goes (and its IAS entry) */
void PortEmulatorCleanup(IrSerialPortData *p)
{
    ClientHandle c;

    ghal_crit_enter();
    c = p->ISPD_client;
    p->ISPD_client = 0;
    ghal_crit_leave();
    if (c)
	(void) TTPUnregister(c);
}

/*
 * ICPIrcommDisconnect (MSG_IRCOMM_DISCONNECT): the peer has gone: the
 * streams are destroyed, what is not read is lost
 */
void IrCommThreadDisconnectWork(void)
{
    IrSerialPortData *p = &irPort;

    PortEmulatorDestroyStreams(p, STREAM_DISCARD);
    if (p->ISPD_state == ICFS_WAITI)
	ThreadVSem(connectionSem);
}
