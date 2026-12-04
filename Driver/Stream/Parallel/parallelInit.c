/*
 * parallelInit.c -- the parallel driver's initialization and exit
 * (parallelInit.asm): which ports there are, their interrupt levels,
 * the watchdog timer.
 *
 * dos32 finds the ports in the BIOS's table; [parallel] portN gives a
 * port's interrupt level (0: a thread polling the port, 1: a thread
 * writing to DOS's LPTn); without it LPT ports get IRQ 7, then IRQ 5
 * (not on a PC or XT), then none.
 *
 * The other hosts have the ports the ini file gives a device or file:
 *
 *	[parallel]
 *	device1 = /dev/usb/lp0		; LPT1 is this printer device
 *	device2 = /home/me/lpt2.prn	; LPT2 appends to this file
 *
 * deviceN (N = 1 ... 4); nothing is probed.  Such a port's PPD_base is
 * N; it works as an interrupt-driven port (PPD_irq 7 as reported).
 */
#include "parallel.h"

byte machine;

static const char parallelCategory[] = "parallel";
static TimerHandle watchdog;
static word watchdogId;

static void PortKey(char *buf, const char *prefix, word n)
{
    word i = 0;

    while (prefix[i]) {
	buf[i] = prefix[i];
	i++;
    }
    buf[i++] = (char) ('1' + n);
    buf[i] = 0;
}

static void ParallelInitPortData(void)
{
    word i;

    memset(lpt, 0, sizeof(lpt));
    for (i = 0; i < PARALLEL_NUM_PORTS; i++) {
	ParallelPortData *ppd = &lpt[i];

	ppd->PPD_portNum = (word) (i * 2);
	ppd->PPD_biosNum = i;
	ppd->PPD_errMask = 0xffff;
	ppd->PPD_timeout = DEFAULT_TIMEOUT;
	ppd->PPD_errCount = ERROR_CONFIRM_COUNT;
	KSemInit(&ppd->PPD_openSem, 1);
	KSemInit(&ppd->PPD_sem, 1);
    }
    numPorts = deviceMap = 0;
}

#ifdef GEOS_HOST_DOS32
#define USER_IRQ	0x80

/* the level (or the base) another port before this one has */
static Boolean ParallelIRQTaken(ParallelPortData *ppd, byte irq)
{
    ParallelPortData *o;

    for (o = lpt; o < ppd; o++)
	if (o->PPD_base == ppd->PPD_base ||
	    (byte) (o->PPD_irq & ~USER_IRQ) == irq)
	    return TRUE;
    return FALSE;
}

static void ParallelFindPorts(void)
{
    word i;
    ParallelPortData *ppd;

    for (i = 0; i < PARALLEL_NUM_PORTS; i++) {
	word base = ghal_bios_word((unsigned) (BIOS_PRINTER_PORTS + i * 2));
	char key[8];
	word irq;

	if (!base)
	    continue;
	ppd = &lpt[i];
	deviceMap |= (word) (1 << (i * 2));
	numPorts++;
	ppd->PPD_base = base;
	PortKey(key, "port", i);
	if (InitFileReadInteger(parallelCategory, key, &irq))
	    continue;
	if (irq > 1 && ParallelIRQTaken(ppd, (byte) irq))
	    continue;
	ppd->PPD_irq = (byte) (irq | USER_IRQ);
    }
    /* the others get the standard levels while they last */
    for (ppd = lpt; ppd < &lpt[PARALLEL_NUM_PORTS]; ppd++) {
	byte irq;

	if (!ppd->PPD_base)
	    continue;
	irq = ppd->PPD_irq;
	if (!irq) {
	    irq = SDI_PARALLEL;
	    if (ParallelIRQTaken(ppd, irq)) {
		if (machine <= SMT_PC_XT)
		    break;
		irq = SDI_PARALLEL_ALT;
		if (ParallelIRQTaken(ppd, irq))
		    break;
	    }
	}
	ppd->PPD_irq = (byte) (irq & ~USER_IRQ);
    }
    for (; ppd < &lpt[PARALLEL_NUM_PORTS]; ppd++)
	ppd->PPD_irq &= ~USER_IRQ;
}

extern void ParallelSetDelay(word speed);
#endif

/* DR_INIT */
Boolean ParallelRealInit(void)
{
    word i;

    ParallelInitPortData();
    machine = SGC_MACHINE(SysGetConfig());
#ifdef GEOS_HOST_DOS32
    ParallelSetDelay((word) (SysGetInfo(SGIT_CPU_SPEED) / 10));
    ParallelFindPorts();
#else
    for (i = 0; i < PARALLEL_NUM_PORTS; i++) {
	ParallelPortData *ppd = &lpt[i];
	char key[10];
	word size = 0;

	PortKey(key, "device", i);
	if (InitFileReadStringBuffer(parallelCategory, key, ppd->PPD_path,
				     sizeof(ppd->PPD_path) & IFRF_SIZE,
				     &size) || !ppd->PPD_path[0])
	    continue;
	ppd->PPD_base = (word) (i + 1);
	ppd->PPD_irq = SDI_PARALLEL;
	deviceMap |= (word) (1 << (i * 2));
	numPorts++;
    }
#endif
    (void) i;
    if (deviceMap) {
	watchdog = TimerStart(TIMER_ROUTINE_CONTINUAL,
			      TimerRoutineOptr(ParallelWatchdog),
			      WATCHDOG_INTERVAL, 0, WATCHDOG_INTERVAL,
			      &watchdogId);
	if (watchdog)
	    HandleModifyOwner(watchdog, GeodeGetCodeProcessHandle());
    }
    return FALSE;
}

/* DR_EXIT: the watchdog stopped, the interrupts given back */
void ParallelRealExit(void)
{
    word i;

    if (!watchdog)
	return;
    (void) TimerStop(watchdog, watchdogId);
    watchdog = 0;
    for (i = 0; i < PARALLEL_NUM_PORTS; i++) {
	ParallelPortData *ppd = &lpt[i];

	if (!ppd->PPD_base || !(ppd->PPD_portStatus & PPS_OPEN))
	    continue;
	ParallelWriteCtrl(ppd, (byte) (ppd->PPD_ctrl & ~PC_IEN));
#ifdef GEOS_HOST_DOS32
	if (ppd->PPD_vector && ppd->PPD_vector->PVD_source) {
	    (void) ghal_irq_detach(ppd->PPD_vector->PVD_source);
	    ppd->PPD_vector->PVD_source = NULL;
	    ppd->PPD_vector->PVD_port = NULL;
	    ppd->PPD_vector = NULL;
	}
#else
	if (ppd->PPD_hostIrq)
	    (void) ghal_irq_detach(ppd->PPD_hostIrq);
	ppd->PPD_hostIrq = NULL;
	if (ppd->PPD_host)
	    ghal_parallel_close(ppd->PPD_host, FALSE);
	ppd->PPD_host = NULL;
#endif
    }
}
