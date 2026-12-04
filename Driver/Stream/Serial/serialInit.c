/*
 * serialInit.c -- the serial driver's initialization (serialInit.asm):
 * which ports there are, their interrupt levels, their media; defining
 * a port later (DR_SERIAL_DEFINE_PORT); the exit.
 *
 * dos32 finds the ports as the asm did: the BIOS's table, COM3 and COM4
 * where the ini file names them and their UART answers; the interrupt
 * level of a port is found at its first open by making it interrupt
 * (SerialCheckPort).
 *
 * The other hosts have the ports the ini file gives a host device:
 *
 *	[serial]
 *	device1 = /dev/ttyUSB0	; COM1 is this host device
 *	device2 = /dev/pts/7	; COM2 ...
 *	port2 = -1		; (as on DOS: the port is off)
 *
 * deviceN (N = 1 ... 8) is the path of a terminal device of the host
 * (a serial port, a USB adapter, a pseudo terminal); nothing is
 * probed.  Such a port has no I/O address: its SPD_base is N, its
 * interrupt level 0.
 */
#include "serial.h"

static const char serialCategory[] = "serial";
static const char mediaCategory[] = "media";

#ifdef GEOS_HOST_DOS32
static const word portBases[4] = {
    COM1_BASE, COM2_BASE, COM3_BASE, COM4_BASE
};

/* the port SerialCheckPort makes interrupt, and who heard it */
static Semaphore irqMutex, initSem;
static SerialPortData *initPort;

typedef struct {
    byte		IV_irq;
    ghal_irq_source	*IV_source;
} SerialInitVec;
#endif

/* the port DR_SERIAL_DEFINE_PORT defines, with its interrupt level */
static Semaphore definingPortSem;
static word definingPort = SERIAL_PORT_DOES_NOT_EXIST;
static byte definingIRQ;

/* -------------------------------------------------------- the ini file */

/* "port1" ... "port8", "com1" ... "com8", "device1" ... "device8" */
static void PortKey(char *buf, const char *prefix, word unit)
{
    word i = 0;

    while (prefix[i]) {
	buf[i] = prefix[i];
	i++;
    }
    buf[i++] = (char) ('1' + ((unit & ~SERIAL_PASSIVE) >> 1));
    buf[i] = 0;
}

/*
 * SerialGetUserInterrupt: the interrupt level the user gave the port
 * ([serial] portN, or DR_SERIAL_DEFINE_PORT's); FALSE if none (-1: the
 * port is off)
 */
static Boolean SerialGetUserInterrupt(word unit, byte *irq)
{
    char key[8];
    word v;

    if ((unit & ~SERIAL_PASSIVE) == definingPort) {
	*irq = definingIRQ;
	return TRUE;
    }
    PortKey(key, "port", unit);
    if (InitFileReadInteger(serialCategory, key, &v))
	return FALSE;
    *irq = (byte) v;
    return TRUE;
}

/*
 * SerialLookForMedium: the media of a port ([media] comN: MediumTypes);
 * a serial cable if none (but not for a port being defined: it keeps
 * what it had)
 */
static void SerialLookForMedium(word unit)
{
    static const MediumType cable = { GMID_SERIAL_CABLE,
				      MANUFACTURER_ID_GEOWORKS };
    MediumType media[SERIAL_MAX_MEDIA];
    char key[8];
    word size = 0, err;

    PortKey(key, "com", unit);
    if (!InitFileReadDataBuffer(mediaCategory, key, media, sizeof(media),
				&size)) {
	(void) SerialSetMedium(unit, media,
			       (word) (size / sizeof(MediumType)), &err);
	return;
    }
    if (unit != definingPort)
	(void) SerialSetMedium(unit, &cable, 1, &err);
}

/* the port is there: in the device map */
static void SerialAddPort(word unit)
{
    deviceMap |= (word) (1 << unit);
    numPorts++;
}

/* --------------------------------------------------- finding the IRQ */

/*
 * SerialCheckExists: is there a UART at the base?  (The bits of the
 * IID register that are always 0 on one; a PCMCIA card may take a
 * moment.)  TRUE if not.
 */
Boolean SerialCheckExists(word base)
{
#ifdef GEOS_HOST_DOS32
    word tries;

    for (tries = 0; tries < 3; tries++) {
	if (!(ghal_io_in8((word) (base + SP_iid)) & SIID_ALWAYS_0))
	    return FALSE;
	TimerSleep(2);
    }
    return TRUE;
#else
    (void) base;
    return FALSE;
#endif
}

#ifdef GEOS_HOST_DOS32
/* SerialIDPort: an interrupt while a port is probed: if it was the
 * port's, its level is found */
static void SerialIDPort(void *ctx)
{
    SerialInitVec *iv = ctx;
    SerialPortData *spd = initPort;

    if (!spd || (SerialIn(spd, SP_iid) & SIID_IRQ))
	return;				/* not ours */
    SerialOut(spd, SP_iid, 0);
    spd->SPD_irq = iv->IV_irq;
    KSemV(&initSem);
}

/* SerialCheckPortPC: make the port interrupt (transmitter empty) until
 * one of the handlers hears it; the base 0 if none does */
static void SerialCheckPortPC(SerialPortData *spd)
{
    byte ien;
    word tries;

    ghal_crit_enter();
    spd->SPD_initState.SPS_modem = SerialIn(spd, SP_modemCtrl);
    SerialOut(spd, SP_modemCtrl, SMC_OUT2);	/* the IRQ line gated */
    ien = SerialIn(spd, SP_ien);
    SerialOut(spd, SP_ien, 0);
    /* pending interrupts out of the way */
    (void) SerialIn(spd, SP_status);
    (void) SerialIn(spd, SP_data);
    (void) SerialIn(spd, SP_iid);
    (void) SerialIn(spd, SP_modemStatus);
    ghal_crit_leave();
    for (tries = 0; tries < 30; tries++) {
	ghal_crit_enter();
	SerialOut(spd, SP_ien, SIEN_TRANSMIT);
	SerialOut(spd, SP_ien, SIEN_TRANSMIT);
	ghal_crit_leave();
	if (KSemP(&initSem, 2) == SE_NO_ERROR)
	    break;
	SerialOut(spd, SP_ien, 0);
    }
    if (tries == 30)
	spd->SPD_base = 0;		/* not there */
    ghal_crit_enter();
    SerialOut(spd, SP_ien, ien);
    SerialOut(spd, SP_modemCtrl, spd->SPD_initState.SPS_modem);
    ghal_crit_leave();
}
#endif

/*
 * SerialCheckPort: the port's interrupt level (the standard ones and
 * the user's tried); the port in the device map.  TRUE if it is not
 * there.
 */
Boolean SerialCheckPort(SerialPortData *spd, word unit)
{
#ifdef GEOS_HOST_DOS32
    SerialInitVec vecs[3];
    word i, n = 2;
    byte irq;

    unit &= ~SERIAL_PASSIVE;
    (void) KSemP(&irqMutex, SEM_FOREVER);
    initPort = spd;
    initSem.Sem_value = 0;
    vecs[0].IV_irq = SDI_ASYNC;
    vecs[1].IV_irq = SDI_ASYNC_ALT;
    if (SerialGetUserInterrupt(unit, &irq) && irq != SDI_ASYNC &&
	irq != SDI_ASYNC_ALT && irq < GHAL_IRQ_HW_LINES)
	vecs[n++].IV_irq = irq;
    for (i = 0; i < n; i++)
	if (ghal_irq_attach(GHAL_IRQ_HW(vecs[i].IV_irq), SerialIDPort,
			    &vecs[i], &vecs[i].IV_source) != GHAL_OK)
	    vecs[i].IV_source = NULL;
    SerialCheckPortPC(spd);
    for (i = n; i-- > 0; )
	if (vecs[i].IV_source)
	    (void) ghal_irq_detach(vecs[i].IV_source);
    initPort = NULL;
    KSemV(&irqMutex);
#else
    unit &= ~SERIAL_PASSIVE;
    spd->SPD_irq = 0;
#endif
    if (!spd->SPD_base)
	return TRUE;
    deviceMap |= (word) (1 << unit);
    return FALSE;
}

/* ------------------------------------------------------------ init */

/* the ports' data as the asm's idata had them */
static void SerialInitPortData(void)
{
    word i;

    for (i = 0; i < SERIAL_NUM_PORTS; i++) {
	SerialPortData *a = &com[i], *p = &comPassive[i];

	memset(a, 0, sizeof(*a));
	memset(p, 0, sizeof(*p));
	a->SPD_portNum = (word) (i * 2);
	p->SPD_portNum = (word) (i * 2) | SERIAL_PASSIVE;
	p->SPD_passive = SPS_PASSIVE;
	a->SPD_otherPortData = p;
	p->SPD_otherPortData = a;
	a->SPD_socket = p->SPD_socket = -1;
	a->SPD_irq = p->SPD_irq = (byte) -1;
	a->SPD_mode = p->SPD_mode = SF_INPUT | SF_OUTPUT | SF_SOFTWARE;
	a->SPD_stopCtrl = p->SPD_stopCtrl = SMC_RTS;
	a->SPD_stopSignal = p->SPD_stopSignal = SMS_CTS;
	a->SPD_byteMask = p->SPD_byteMask = 0x7f;
	a->SPD_handlers = p->SPD_handlers = QuickHandlerTbl;
	KSemInit(&a->SPD_openSem, 1);
	KSemInit(&p->SPD_openSem, 1);
#ifndef GEOS_HOST_DOS32
	a->SPD_host = p->SPD_host = &serialHost[i];
	memset(&serialHost[i], 0, sizeof(serialHost[i]));
#endif
    }
#ifdef GEOS_HOST_DOS32
    KSemInit(&irqMutex, 1);
    KSemInit(&initSem, 0);
#endif
    KSemInit(&definingPortSem, 1);
    numPorts = deviceMap = 0;
}

#ifdef GEOS_HOST_DOS32
/* a port from the BIOS's table: its slot (COM1 ... COM4 by the
 * address, others from COM3 on) */
static void SerialInitBiosPort(word base)
{
    word unit;
    byte irq;

    for (unit = 0; unit < 4; unit++)
	if (portBases[unit] == base)
	    break;
    if (unit == 4) {
	for (unit = 2; unit < SERIAL_NUM_PORTS; unit++)
	    if (!com[unit].SPD_base)
		break;
	if (unit == SERIAL_NUM_PORTS)
	    return;
    }
    if (SerialGetUserInterrupt((word) (unit * 2), &irq) && irq == (byte) -1)
	return;				/* the user turned it off */
    com[unit].SPD_base = base;
    SerialLookForMedium((word) (unit * 2));
    SerialAddPort((word) (unit * 2));
}

/* COM3, COM4 where the BIOS does not know them: if the ini file names
 * them and the UART is there */
static void SerialInitOldPort(word i)
{
    byte irq;

    if (com[i].SPD_base ||
	!SerialGetUserInterrupt((word) (i * 2), &irq) || irq == (byte) -1 ||
	SerialCheckExists(portBases[i]))
	return;
    com[i].SPD_base = portBases[i];
    SerialLookForMedium((word) (i * 2));
    SerialAddPort((word) (i * 2));
}
#endif

/* DR_INIT: the ports there are */
Boolean SerialInit(void)
{
    word i;

    SerialInitPortData();
#ifdef GEOS_HOST_DOS32
    for (i = 0; i < 4; i++) {
	word base = ghal_bios_word((unsigned) (BIOS_SERIAL_PORTS + i * 2));

	if (base)
	    SerialInitBiosPort(base);
    }
    SerialInitOldPort(2);
    SerialInitOldPort(3);
#else
    for (i = 0; i < SERIAL_NUM_PORTS; i++) {
	SerialHostPort *h = &serialHost[i];
	char key[10];
	word size = 0;
	byte irq;

	PortKey(key, "device", (word) (i * 2));
	if (InitFileReadStringBuffer(serialCategory, key, h->SH_path,
				     sizeof(h->SH_path) & IFRF_SIZE, &size) ||
	    !h->SH_path[0])
	    continue;
	if (SerialGetUserInterrupt((word) (i * 2), &irq) &&
	    irq == (byte) -1)
	    continue;
	com[i].SPD_base = (word) (i + 1);
	com[i].SPD_irq = 0;
	SerialLookForMedium((word) (i * 2));
	SerialAddPort((word) (i * 2));
    }
#endif
    for (i = 0; i < SERIAL_NUM_PORTS; i++) {
	comPassive[i].SPD_base = com[i].SPD_base;
	comPassive[i].SPD_irq = com[i].SPD_irq;
    }
    return FALSE;
}

/* SerialEnsureClosed: a port still open is shut down hard */
static void SerialEnsureClosed(SerialPortData *spd)
{
    if (!spd->SPD_base || !SerialIsOpen(spd) ||
	(spd->SPD_passive & SPS_PREEMPTED))
	return;
    ghal_crit_enter();
    spd->SPD_ien = 0;
    SerialWriteIEN(spd);
    ghal_crit_leave();
    SerialResetVector(spd->SPD_vector, spd);
    SerialResetPort(spd);
}

/* DR_EXIT */
void SerialExit(void)
{
    word i;

    for (i = 0; i < SERIAL_NUM_PORTS; i++) {
	SerialEnsureClosed(&com[i]);
	SerialEnsureClosed(&comPassive[i]);
    }
}

/* ---------------------------------------------------- define a port */

/*
 * SerialDrDefinePort: DR_SERIAL_DEFINE_PORT: ax the base, cl the
 * interrupt level (-1: the port is off), bx the PCMCIA socket (-1);
 * bx the unit back.  (Other hosts: ax is the unit's SPD_base, 1 ... 8;
 * a port without a host device cannot be made.)
 */
Boolean SerialDrDefinePort(DriverRegs *r)
{
    word base = (word) r->DR_ax;
    byte irq = (byte) r->DR_cx;
    sword socket = (sword) r->DR_bx;
    SerialPortData *spd = NULL;
    word unit, old, err;

#ifdef GEOS_HOST_DOS32
    for (unit = 0; unit < 4; unit++)
	if (portBases[unit] == base) {
	    spd = &com[unit];
	    break;
	}
    if (!spd) {
	/* from COM5 on (COM3, COM4 may be defined later): one with the
	 * base (redefined), else the first free one */
	word free = SERIAL_NUM_PORTS;

	for (unit = 4; unit < SERIAL_NUM_PORTS; unit++) {
	    if (com[unit].SPD_base == base)
		break;
	    if (!com[unit].SPD_base && free == SERIAL_NUM_PORTS)
		free = unit;
	}
	if (unit == SERIAL_NUM_PORTS)
	    unit = free;
	if (unit == SERIAL_NUM_PORTS) {
	    r->DR_ax = STREAM_NO_FREE_PORTS;
	    return TRUE;
	}
	spd = &com[unit];
    }
#else
    for (unit = 0; unit < SERIAL_NUM_PORTS; unit++)
	if (base && (word) (unit + 1) == base && serialHost[unit].SH_path[0]) {
	    spd = &com[unit];
	    break;
	}
    if (!spd) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
#endif
    unit = (word) (unit * 2);
    r->DR_bx = unit;
    if (KSemP(&spd->SPD_openSem, 0) != SE_NO_ERROR) {
	r->DR_ax = STREAM_DEVICE_IN_USE;
	return TRUE;
    }
    if (irq == (byte) -1) {
	/* off */
	if (spd->SPD_base) {
	    (void) SerialSetMedium(unit, NULL, 0, &err);
	    deviceMap &= (word) ~(1 << unit);
	    numPorts--;
	}
	spd->SPD_base = 0;
	spd->SPD_otherPortData->SPD_base = 0;
	KSemV(&spd->SPD_openSem);
	return FALSE;
    }
    if (SerialCheckExists(base)) {
	KSemV(&spd->SPD_openSem);
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    old = spd->SPD_base;
    spd->SPD_base = base;
    spd->SPD_socket = socket;
    (void) KSemP(&definingPortSem, SEM_FOREVER);
    definingPort = unit;
    definingIRQ = irq;
    if (SerialCheckPort(spd, unit)) {
	definingPort = SERIAL_PORT_DOES_NOT_EXIST;
	KSemV(&definingPortSem);
	KSemV(&spd->SPD_openSem);
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    if (!old) {
	SerialLookForMedium(unit);
	numPorts++;
    }
    definingPort = SERIAL_PORT_DOES_NOT_EXIST;
    KSemV(&definingPortSem);
    spd->SPD_otherPortData->SPD_base = spd->SPD_base;
    spd->SPD_otherPortData->SPD_irq = spd->SPD_irq;
    spd->SPD_otherPortData->SPD_socket = socket;
    KSemV(&spd->SPD_openSem);
    return FALSE;
}
