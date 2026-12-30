/*
 * ircommMain.c -- the IrCOMM driver's calls to TinyTP (ircommMain.asm,
 * IrCommAPICode): connect, data, disconnect, status, credit.
 * Port32/ABI.md 13ii.
 */
#include "../ircommInt.h"

SemaphoreHandle connectionSem;	/* blocks until the connect is answered */
SemaphoreHandle statusSem;	/* blocks until the status is in */
word connStatus;		/* the ConnectionStatus the last answer had */

void IrCommMainInit(void)
{
    connectionSem = ThreadAllocSem(0);
    statusSem = ThreadAllocSem(0);
}

void IrCommMainExit(void)
{
    ThreadFreeSem(connectionSem);
    ThreadFreeSem(statusSem);
}

/*
 * IrCommConnectRequest: the TinyTP connection (the client is the port's);
 * the data of the request is the control length byte (0).  Blocks until
 * the connect is confirmed or refused; the IAS client of the discovery
 * (ias) is let go whatever the result.  Returns 0, or an error (the
 * client is unregistered then).
 */
IrlmpError IrCommConnectRequest(IrSerialPortData *p, ClientHandle ias,
				IrlmpConnectArgs *ca)
{
    optr buf;
    IrlmpError e;

    ca->ICA_dataSize = CONTROL_LENGTH_SIZE;
    ca->ICA_dataOffset = TTP_HEADER_SIZE;
    if (HugeLMemAllocLock(vmFile, TTP_HEADER_SIZE + CONTROL_LENGTH_SIZE,
			  FOREVER_WAIT, &buf)) {
	e = IE_NO_FREE_LSAP_SEL;
	goto disconnectIas;
    }
    *((byte *) LMemDeref(buf) + TTP_HEADER_SIZE) = 0;	/* clen = 0 */
    HugeLMemUnlock(OptrToHandle(buf));	/* Irlmp will lock it... */
    ca->ICA_data = buf;
    p->ISPD_state = ICFS_WAITI;
    e = TTPConnectRequest(p->ISPD_client, ca);
    if (e) {
	(void) HugeLMemFree(ca->ICA_data);
	p->ISPD_state = ICFS_IDLE;
	goto disconnectIas;
    }
    (void) ThreadPSem(connectionSem);	/* wait for the confirmation */
    if (p->ISPD_state != ICFS_CONN) {
	ClientHandle c = p->ISPD_client;

	p->ISPD_client = 0;
	p->ISPD_state = ICFS_IDLE;
	(void) TTPUnregister(c);
	e = IE_LSAP_DISCONNECTED;
    }
disconnectIas:
    (void) IrlmpDisconnectIas(ias);
    (void) IrlmpUnregister(ias);
    return e;
}

/*
 * IrCommDataRequest: data (a HugeLMem chunk, the header room in front,
 * size bytes behind it) to the peer, once TinyTP has room.  The asm spins
 * until TTPTxQueueGetFreeCount is not 0 (for ever if the connection is
 * gone); here the loop sleeps a tick and ends when the connection has.
 */
IrlmpError IrCommDataRequest(IrSerialPortData *p, optr data, word size)
{
    IrlmpDataArgs da;
    IrlmpError e;

    memset(&da, 0, sizeof(da));
    da.IDA_dataSize = size;
    da.IDA_dataOffset = TTP_HEADER_SIZE;
    da.IDA_data = data;
    while (!TTPTxQueueGetFreeCount(p->ISPD_client)) {
	if (p->ISPD_state != ICFS_CONN) {
	    e = IE_LSAP_DISCONNECTED;
	    goto lost;
	}
	TimerSleep(1);
    }
    e = TTPDataRequest(p->ISPD_client, &da);
    if (!e)
	return 0;
lost:
    /* the data are ours to free */
    if (size)
	(void) HugeLMemFree(data);
    return e;
}

/* IrCommDisconnectRequest: the TinyTP connection ended (no data) */
IrlmpError IrCommDisconnectRequest(IrSerialPortData *p)
{
    IrlmpDataArgs da;
    IrlmpError e;

    memset(&da, 0, sizeof(da));
    e = TTPDisconnectRequest(p->ISPD_client, &da);
    p->ISPD_state = ICFS_IDLE;
    return e;
}

/*
 * IrCommStatusRequest: TRUE if there are unacknowledged data (the status
 * confirmation says so); none if the connection is gone
 */
Boolean IrCommStatusRequest(IrSerialPortData *p)
{
    if (TTPStatusRequest(p->ISPD_client))
	return FALSE;
    (void) ThreadPSem(statusSem);
    return (connStatus & CS_UNACKED_DATA) != 0;
}

void IrCommAdvanceTTPCredit(IrSerialPortData *p, word credits)
{
    if (p->ISPD_client && credits)
	TTPAdvanceCredit(p->ISPD_client, credits);
}
