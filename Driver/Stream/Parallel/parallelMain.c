/*
 * parallelMain.c -- the parallel driver (parallel.geo) in C, beside
 * parallelMain.asm: the strategy routine, opening and closing the
 * ports, the functions of DR_PARALLEL_*.  See parallel.h for what
 * Port32 changed (Port32/ABI.md section 13aw).
 *
 * A port's data go into a stream the driver makes at the open; the
 * printer is fed from its reading side: by the interrupt code (the
 * reader's special data notifier, ParallelNotify, sends the first byte;
 * each interrupt the next one), or by a thread (dos32, a port without
 * an interrupt).
 */
#include "parallel.h"
#include <Internal/powerDr.h>

ParallelPortData lpt[PARALLEL_NUM_PORTS];
word numPorts;
word deviceMap;
ParallelVectorData primaryVec, alternateVec, weird1Vec, weird2Vec;

static Boolean ParallelStrategy(word function, DriverRegs *r);

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(ParallelStrategy), DA_CHARACTER, DRIVER_TYPE_STREAM
};

/* the ParallelPortData of a unit; NULL if there is no such unit */
ParallelPortData *ParallelGetPortData(word unit)
{
    if ((unit & 1) || unit > PARALLEL_LPT4)
	return NULL;
    return &lpt[unit / 2];
}

/* ----------------------------------------------------- the power driver */

/* NotifyPowerDriver: the port is on (or off); TRUE if it refused */
static Boolean NotifyPowerDriver(ParallelPortData *ppd, Boolean on)
{
    GeodeHandle gh = GeodeGetDefaultDriver(GDDT_POWER_MANAGEMENT);
    DriverInfoStruct *dis;
    DriverRegs r;

    if (!gh || !(dis = GeodeInfoDriver(gh)))
	return FALSE;
    memset(&r, 0, sizeof(r));
    r.DR_ax = PDT_PARALLEL_PORT;
    r.DR_bx = (word) (ppd - lpt);
    r.DR_cx = on;
    return ((DriverStrategy *) (void *) dis->DIS_strategy)
	(DR_POWER_DEVICE_ON_OFF, &r);
}

/* ------------------------------------------------------- open, close */

#ifdef GEOS_HOST_DOS32
/* ParallelFindVector: the vector of the port's level; NULL if it has
 * no interrupt or none is free */
static ParallelVectorData *ParallelFindVector(ParallelPortData *ppd)
{
    byte irq = ppd->PPD_irq;

    if (irq <= 1)
	return NULL;
    if (irq == SDI_PARALLEL)
	return &primaryVec;
    if (irq == SDI_PARALLEL_ALT)
	return &alternateVec;
    if (!weird1Vec.PVD_port)
	return &weird1Vec;
    if (!weird2Vec.PVD_port)
	return &weird2Vec;
    return NULL;
}
#endif

static void DestroyStream(ParallelPortData *ppd, sword linger)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = (dword) linger;
    r.DR_bx = ppd->PPD_stream;
    (void) StreamStrategy(DR_STREAM_DESTROY, &r);
}

/* ParallelTakeInterrupt: the port's interrupt (dos32: its line; other
 * hosts: the host device opened); TRUE if that failed */
static Boolean ParallelTakeInterrupt(ParallelPortData *ppd)
{
#ifdef GEOS_HOST_DOS32
    ParallelVectorData *vd = ParallelFindVector(ppd);

    if (!vd)
	return TRUE;
    vd->PVD_irq = ppd->PPD_irq;
    vd->PVD_port = ppd;
    ppd->PPD_vector = vd;
    if (ghal_irq_attach(GHAL_IRQ_HW(vd->PVD_irq), ParallelVectorInt, vd,
			&vd->PVD_source) != GHAL_OK) {
	vd->PVD_source = NULL;
	vd->PVD_port = NULL;
	ppd->PPD_vector = NULL;
	return TRUE;
    }
    return FALSE;
#else
    ppd->PPD_pending = FALSE;
    if (ghal_parallel_open(ppd->PPD_path, &ppd->PPD_host) != GHAL_OK) {
	ppd->PPD_host = NULL;
	return TRUE;
    }
    if (ghal_irq_attach(GHAL_IRQ_PARALLEL, ParallelHostInt, ppd,
			&ppd->PPD_hostIrq) != GHAL_OK) {
	ppd->PPD_hostIrq = NULL;
	ghal_parallel_close(ppd->PPD_host, FALSE);
	ppd->PPD_host = NULL;
	return TRUE;
    }
    return FALSE;
#endif
}

/* ParallelGiveInterrupt: the reverse (linger: what the host still has
 * goes out first) */
static void ParallelGiveInterrupt(ParallelPortData *ppd, Boolean linger)
{
#ifdef GEOS_HOST_DOS32
    ParallelVectorData *vd = ppd->PPD_vector;

    (void) linger;
    if (!vd)
	return;
    if (vd->PVD_source)
	(void) ghal_irq_detach(vd->PVD_source);
    vd->PVD_source = NULL;
    vd->PVD_port = NULL;
    ppd->PPD_vector = NULL;
#else
    if (ppd->PPD_hostIrq)
	(void) ghal_irq_detach(ppd->PPD_hostIrq);
    ppd->PPD_hostIrq = NULL;
    if (ppd->PPD_host)
	ghal_parallel_close(ppd->PPD_host, linger);
    ppd->PPD_host = NULL;
#endif
}

/*
 * ParallelInitPort: the stream (size: dx), the interrupt or the thread,
 * the printer selected; TRUE if it failed (*err)
 */
static Boolean ParallelInitPort(ParallelPortData *ppd, word size, word *err)
{
    DriverRegs r;
    byte ctrl;

    memset(&r, 0, sizeof(r));
    r.DR_ax = size;
    r.DR_bx = GeodeGetProcessHandle();
    r.DR_cx = HF_FIXED;
    if (StreamStrategy(DR_STREAM_CREATE, &r)) {
	*err = (word) r.DR_ax;
	return TRUE;
    }
    ppd->PPD_stream = (StreamToken) r.DR_bx;
    if (NotifyPowerDriver(ppd, TRUE)) {
	*err = STREAM_POWER_ERROR;
	goto failed;
    }
    ctrl = ppd->PPD_ctrl;
#ifdef GEOS_HOST_DOS32
    ctrl = ghal_io_in8((word) (ppd->PPD_base + PP_ctrl));
#endif
    if (ParallelUsesInts(ppd) && !ParallelTakeInterrupt(ppd)) {
	/* the first byte through the reader's special notifier, the rest
	 * by interrupts */
	r.DR_bx = ppd->PPD_stream;
	r.DR_ax = SNT_READER | (SNE_DATA << SNT_EVENT_OFFSET) | SNM_ROUTINE;
	r.DR_bp = ppd->PPD_portNum;
	r.DR_farPtr = (void *) ParallelNotify;
	(void) StreamStrategy(DR_STREAM_SET_NOTIFY, &r);
	r.DR_bx = ppd->PPD_stream;
	r.DR_ax = (dword) STREAM_READ;
	r.DR_cx = 1;
	(void) StreamStrategy(DR_STREAM_SET_THRESHOLD, &r);
	ctrl |= PC_IEN;
    } else {
#ifdef GEOS_HOST_DOS32
	if (ParallelStartThread(ppd)) {
	    *err = STREAM_CANNOT_ALLOC;
	    (void) NotifyPowerDriver(ppd, FALSE);
	    goto failed;
	}
	ctrl &= ~PC_IEN;
#else
	*err = STREAM_NO_DEVICE;	/* the host device is not there */
	(void) NotifyPowerDriver(ppd, FALSE);
	goto failed;
#endif
    }
    ctrl = (byte) ((ctrl | PC_SLCTIN | PC_INIT) & ~(PC_AUTOFEED | PC_STROBE));
    ParallelWriteCtrl(ppd, ctrl);
    ppd->PPD_counter = 0;
    return FALSE;

failed:
    DestroyStream(ppd, STREAM_DISCARD);
    ppd->PPD_stream = 0;
    return TRUE;
}

/* DR_STREAM_OPEN: ax StreamOpenFlags, bx the unit, dx the buffer size,
 * bp the timeout */
static Boolean ParallelDrOpen(ParallelPortData *ppd, DriverRegs *r)
{
    word flags = (word) r->DR_ax, err;

    if (!ppd->PPD_base) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    if (flags & (STREAM_OPEN_NO_BLOCK | STREAM_OPEN_TIMEOUT)) {
	dword timeout = (flags & STREAM_OPEN_TIMEOUT) ? (word) r->DR_bp : 0;

	if (KSemP(&ppd->PPD_openSem, timeout) != SE_NO_ERROR) {
	    r->DR_ax = STREAM_DEVICE_IN_USE;
	    return TRUE;
	}
    } else
	(void) KSemP(&ppd->PPD_openSem, SEM_FOREVER);
    if (ParallelInitPort(ppd, (word) r->DR_dx, &err)) {
	KSemV(&ppd->PPD_openSem);
	r->DR_ax = err;
	return TRUE;
    }
    ppd->PPD_portStatus |= PPS_OPEN;
    return FALSE;
}

/* DR_STREAM_CLOSE: ax STREAM_LINGER or STREAM_DISCARD */
static Boolean ParallelDrClose(ParallelPortData *ppd, DriverRegs *r)
{
    sword linger = (sword) r->DR_ax;
    DriverRegs d;

    ppd->PPD_portStatus &= ~PPS_OPEN;
    ghal_crit_enter();
    if (ParallelUsesInts(ppd) && !linger)
	/* no more interrupts for a stream that goes */
	ParallelWriteCtrl(ppd, (byte) (ppd->PPD_ctrl & ~PC_IEN));
    ghal_crit_leave();
    memset(&d, 0, sizeof(d));
    d.DR_ax = (dword) linger;
    d.DR_bx = ppd->PPD_stream;
    if (StreamStrategy(DR_STREAM_DESTROY, &d))
	return FALSE;			/* closed by another */
    ppd->PPD_stream = 0;
    ParallelGiveInterrupt(ppd, linger != 0);
    ParallelWriteCtrl(ppd, (byte) (ppd->PPD_ctrl & ~(PC_IEN | PC_SLCTIN)));
    ppd->PPD_timeout = DEFAULT_TIMEOUT;
    ppd->PPD_errMask = 0xffff;
    ppd->PPD_counter = 0;
    (void) NotifyPowerDriver(ppd, FALSE);
    KSemV(&ppd->PPD_openSem);
    return FALSE;
}

/* ------------------------------------------------------- the stream */

/* DR_STREAM_SET_NOTIFY: always for the writer's side */
static Boolean ParallelDrSetNotify(ParallelPortData *ppd, DriverRegs *r)
{
    r->DR_ax &= ~(dword) SNT_READER;
    r->DR_bx = ppd->PPD_stream;
    return StreamStrategy(DR_STREAM_SET_NOTIFY, r);
}

/* GET_ERROR, SET_ERROR, FLUSH, SET_THRESHOLD, QUERY: as the writer */
static Boolean ParallelHandOffAsWriter(word function, ParallelPortData *ppd,
				       DriverRegs *r)
{
    r->DR_ax = STREAM_WRITE;
    r->DR_bx = ppd->PPD_stream;
    return StreamStrategy(function, r);
}

/*
 * DR_STREAM_WRITE, DR_STREAM_WRITE_BYTE: the stream kept from going
 * while we are in it (a close waits for us)
 */
static Boolean ParallelDrWriteCommon(word function, ParallelPortData *ppd,
				     DriverRegs *r)
{
    StreamData *sd;
    Boolean carry;

    ghal_crit_enter();
    if (!(ppd->PPD_portStatus & PPS_OPEN) || !ppd->PPD_stream) {
	ghal_crit_leave();
	r->DR_ax = STREAM_CLOSED;
	return TRUE;
    }
    sd = StreamDataOf(ppd->PPD_stream);
    sd->SD_useCount++;
    ghal_crit_leave();
    r->DR_bx = ppd->PPD_stream;
    carry = StreamStrategy(function, r);
    ghal_crit_enter();
    if (!--sd->SD_useCount && (sd->SD_state & SS_NUKING))
	KSemV(&sd->SD_closing);
    ghal_crit_leave();
    return carry;
}

/* ------------------------------------------------- DR_PARALLEL_* */

/* DR_PARALLEL_QUERY: ax the ParallelStatus (busy set if busy) */
static void ParallelPortQuery(ParallelPortData *ppd, DriverRegs *r)
{
    word st = ParallelCheckError(ppd);

    st ^= PS_BUSY;
    r->DR_ax = st & (PS_SELECT | PS_ERROR | PS_BUSY | PS_NOPAPER);
}

/* DR_PARALLEL_RESTART: ax non-zero to send the last byte again */
static Boolean ParallelPortRestart(ParallelPortData *ppd, DriverRegs *r)
{
    if (!ParallelUsesInts(ppd)) {
	/* the thread: the byte again (it looks at PC_IEN), the timeout
	 * running */
	if (r->DR_ax)
	    ppd->PPD_ctrl |= PC_IEN;
	ppd->PPD_counter = (sbyte) ppd->PPD_timeout;
	return FALSE;
    }
    if (!(word) r->DR_ax) {
	DriverRegs b;

	memset(&b, 0, sizeof(b));
	b.DR_ax = STREAM_NO_BLOCK;
	b.DR_bx = ppd->PPD_stream;
	if (StreamStrategy(DR_STREAM_READ_BYTE, &b)) {
	    /* nothing to send: the next byte comes by the notifier */
	    ppd->PPD_ctrl |= PC_IEN;
	    return TRUE;
	}
	ppd->PPD_lastSent = (byte) b.DR_ax;
    }
    return ParallelDoRestart(ppd);
}

/* DR_PARALLEL_SET_INTERRUPT: al the level (0, 1: a thread); not while
 * open, not one another port has */
static Boolean ParallelDrSetInterrupt(DriverRegs *r)
{
    ParallelPortData *ppd = ParallelGetPortData((word) r->DR_bx);
    byte irq = (byte) r->DR_ax;
    word i;

    if (!ppd || !ppd->PPD_base) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    if (KSemP(&ppd->PPD_openSem, 0) != SE_NO_ERROR) {
	r->DR_ax = STREAM_DEVICE_IN_USE;
	return TRUE;
    }
    if (irq > 1)
	for (i = 0; i < numPorts && i < PARALLEL_NUM_PORTS; i++) {
	    ParallelPortData *o = &lpt[i];

	    if (o == ppd)
		continue;
	    if ((o < ppd && o->PPD_base == ppd->PPD_base) ||
		o->PPD_irq == irq) {
		KSemV(&ppd->PPD_openSem);
		r->DR_ax = STREAM_INTERRUPT_TAKEN;
		return TRUE;
	    }
	}
    ppd->PPD_irq = irq;
    KSemV(&ppd->PPD_openSem);
    return FALSE;
}

/* the verify's notifiers: an error (the result), the room for two bytes
 * (they went out) */
static void _pascal ParallelVerifyError(word data, word error, word side)
{
    ParallelPortData *ppd = ParallelGetPortData(data);

    (void) side;
    ppd->PPD_verRes = error;
    KSemV(&ppd->PPD_sem);
}

static word _pascal ParallelVerifyData(word data, word value, word side)
{
    ParallelPortData *ppd = ParallelGetPortData(data);

    (void) value;
    (void) side;
    if (ppd->PPD_verCount && !--ppd->PPD_verCount)
	KSemV(&ppd->PPD_sem);
    return 0;				/* nothing to write */
}

/*
 * DR_PARALLEL_VERIFY: ax the ParallelError of the printer: the status,
 * then two NULs sent (they make it, or an error comes)
 */
static void ParallelDrVerify(ParallelPortData *ppd, DriverRegs *r)
{
    DriverRegs n;
    byte nul = 0;
    word i;

    ParallelPortQuery(ppd, r);
    if ((word) r->DR_ax & (PS_SELECT | PS_ERROR | PS_NOPAPER)) {
	r->DR_ax = (word) (ParallelCheckError(ppd) & PARALLEL_ERROR);
	if (r->DR_ax)
	    return;
    }
    ppd->PPD_verCount = 2;
    ppd->PPD_sem.Sem_value = 0;
    ppd->PPD_verRes = 0;
    memset(&n, 0, sizeof(n));
    n.DR_ax = (SNE_ERROR << SNT_EVENT_OFFSET) | SNM_ROUTINE;
    n.DR_bp = ppd->PPD_portNum;
    n.DR_farPtr = (void *) ParallelVerifyError;
    (void) ParallelDrSetNotify(ppd, &n);
    memset(&n, 0, sizeof(n));
    n.DR_ax = (SNE_DATA << SNT_EVENT_OFFSET) | SNM_ROUTINE;
    n.DR_bp = ppd->PPD_portNum;
    n.DR_farPtr = (void *) ParallelVerifyData;
    (void) ParallelDrSetNotify(ppd, &n);
    for (i = 0; i < 2; i++) {
	memset(&n, 0, sizeof(n));
	n.DR_ax = STREAM_BLOCK;
	n.DR_cx = nul;
	(void) ParallelDrWriteCommon(DR_STREAM_WRITE_BYTE, ppd, &n);
    }
    (void) KSemP(&ppd->PPD_sem, SEM_FOREVER);
    memset(&n, 0, sizeof(n));
    n.DR_ax = (SNE_DATA << SNT_EVENT_OFFSET) | SNM_NONE;
    (void) ParallelDrSetNotify(ppd, &n);
    memset(&n, 0, sizeof(n));
    n.DR_ax = (SNE_ERROR << SNT_EVENT_OFFSET) | SNM_NONE;
    (void) ParallelDrSetNotify(ppd, &n);
    r->DR_ax = ppd->PPD_verRes;
}

/* DR_PARALLEL_STAT_PORT: al the level, ah TRUE if open */
static Boolean ParallelDrStatPort(DriverRegs *r)
{
    ParallelPortData *ppd = ParallelGetPortData((word) r->DR_bx);

    if (!ppd || !ppd->PPD_base)
	return TRUE;
    r->DR_ax = (dword) (ppd->PPD_irq |
			(ppd->PPD_openSem.Sem_value <= 0 ? 0xff00 : 0));
    return FALSE;
}

/* ------------------------------------------------------------ strategy */

static Boolean ParallelStrategy(word function, DriverRegs *r)
{
    ParallelPortData *ppd;

    switch (function) {
    case DR_INIT:
	return ParallelRealInit();
    case DR_EXIT:
	ParallelRealExit();
	return FALSE;
    case DR_SUSPEND:
	return ParallelSuspend();
    case DR_UNSUSPEND:
	ParallelUnsuspend();
	return FALSE;
    case DR_STREAM_GET_DEVICE_MAP:
	r->DR_ax = deviceMap;
	return FALSE;
    case DRV_ESC_QUERY_ESC:
	r->DR_ax = 0;
	return FALSE;
    case DR_PARALLEL_SET_INTERRUPT:
	return ParallelDrSetInterrupt(r);
    case DR_PARALLEL_STAT_PORT:
	return ParallelDrStatPort(r);
    default:
	break;
    }
    if (function > DR_PARALLEL_STAT_PORT || (function & 1))
	return TRUE;
    ppd = ParallelGetPortData((word) r->DR_bx);
    if (!ppd) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    if (function == DR_STREAM_OPEN)
	return ParallelDrOpen(ppd, r);
    if (!(ppd->PPD_portStatus & PPS_OPEN)) {
	r->DR_ax = STREAM_CLOSED;
	return TRUE;
    }
    switch (function) {
    case DR_STREAM_CLOSE:
	return ParallelDrClose(ppd, r);
    case DR_STREAM_SET_NOTIFY:
	return ParallelDrSetNotify(ppd, r);
    case DR_STREAM_GET_ERROR:
    case DR_STREAM_SET_ERROR:
    case DR_STREAM_FLUSH:
    case DR_STREAM_SET_THRESHOLD:
    case DR_STREAM_QUERY:
	return ParallelHandOffAsWriter(function, ppd, r);
    case DR_STREAM_READ:
	r->DR_cx = 0;
	return TRUE;			/* a printer port is write only */
    case DR_STREAM_READ_BYTE:
	return TRUE;
    case DR_STREAM_WRITE:
    case DR_STREAM_WRITE_BYTE:
	return ParallelDrWriteCommon(function, ppd, r);
    case DR_PARALLEL_MASK_ERROR:
	ppd->PPD_errMask = (word) ~r->DR_ax;
	return FALSE;
    case DR_PARALLEL_QUERY:
	ParallelPortQuery(ppd, r);
	return FALSE;
    case DR_PARALLEL_TIMEOUT:
	ppd->PPD_timeout = (byte) r->DR_ax;
	return FALSE;
    case DR_PARALLEL_RESTART:
	return ParallelPortRestart(ppd, r);
    case DR_PARALLEL_VERIFY:
	ParallelDrVerify(ppd, r);
	return FALSE;
    default:
	return TRUE;
    }
}
