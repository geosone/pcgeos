/*
 * parallel.h -- the parallel driver's own definitions (the C form of
 * parallel.def), for parallelMain.c, parallelInit.c, parallelInt.c.
 *
 * Port32 (Port32/ABI.md section 13aw, Port32/GHAL-Concept.md 4.9):
 *   - dos32 drives the PC's printer ports as the asm did: the
 *     registers through ghal_io, the interrupt of a port as a
 *     GHAL_IRQ_HW line; a port without an interrupt (level 0 or 1) is
 *     served by a thread: level 1 writes to DOS's "LPTn" device, level 0
 *     polls the port (the asm called the BIOS, int 17h, which does the
 *     same);
 *   - the other hosts have no printer port: a port is a device or a
 *     file of the host ([parallel] device1 ... device4 of the ini file),
 *     written through ghal_parallel; it works as an interrupt-driven
 *     port: GHAL_IRQ_PARALLEL comes when the host took the bytes, in
 *     place of the printer's acknowledge;
 *   - the stream, the watchdog, the error debouncing and the verify
 *     are the same code on every host.
 */
#ifndef PARALLEL_H
#define PARALLEL_H

#include <geos.h>
#include <driver.h>
#include <geosdriver.h>
#include <geode.h>
#include <heap.h>
#include <timer.h>
#include <thread.h>
#include <initfile.h>
#include <file.h>
#include <system.h>
#include <sysstats.h>
#include <ghal.h>
#include <string.h>
#include <streamC.h>
#include <parallDr.h>
#include <Internal/semInt.h>
#include <Internal/strDrInt.h>
#include <Internal/parallDrFn.h>

#define PARALLEL_NUM_PORTS	4

/* ParallelPorts: the registers, from the base */
#define PP_data		0
#define PP_status	1
#define PP_ctrl		2

/* ParallelStatus */
#define PS_BUSY		0x80	/* 0 if busy (active low) */
#define PS_ACK		0x40
#define PS_NOPAPER	0x20
#define PS_SELECT	0x10	/* 1 if on line */
#define PS_ERROR	0x08	/* 0 if error (active low) */
#define PS_IRQ		0x04	/* 0 if interrupting (MCA) */

/* ParallelControl */
#define PC_IEN		0x10
#define PC_SLCTIN	0x08
#define PC_INIT		0x04	/* 0 resets the printer */
#define PC_AUTOFEED	0x02
#define PC_STROBE	0x01

/* ParallelError: all bits */
#define PARALLEL_ERROR	(PE_FATAL | PE_TIMEOUT | PE_NOPAPER | PE_OFFLINE | \
			 PE_ERROR)

#define SDI_PARALLEL		7	/* LPT1's interrupt level */
#define SDI_PARALLEL_ALT	5
#define BIOS_PRINTER_PORTS	8	/* 0040:0008 */

#define WATCHDOG_INTERVAL	60	/* ticks: a second */
#define DEFAULT_TIMEOUT		5	/* seconds */
#define ERROR_CONFIRM_COUNT	3	/* times an error must be seen */
#define DEBOUNCE_INTERVAL	15	/* ticks between those */

/* ParallelPortStatus */
#define PPS_OPEN	0x01

typedef struct _ParallelVectorData ParallelVectorData;

typedef struct {
    word		PPD_base;	/* 0: no port (not dos32: the port's
					 * number + 1 if it has a device) */
    StreamToken		PPD_stream;	/* the data to print */
    word		PPD_biosNum;	/* 0 ... 3 */
    word		PPD_errMask;	/* ParallelErrors not masked */
    byte		PPD_lastSent;	/* for a restart */
    byte		PPD_timeout;	/* seconds */
    sbyte		PPD_counter;	/* seconds to the timeout; 0: none
					 * pending; -1: error, restart once
					 * it is gone */
    Semaphore		PPD_openSem;
    byte		PPD_irq;	/* 0: thread with the port polled
					 * (BIOS), 1: thread with DOS's
					 * device; else interrupts */
    byte		PPD_ctrl;	/* ParallelControl for strobing */
    ParallelVectorData	*PPD_vector;
    byte		PPD_errCount;	/* error confirmations left */
    ThreadHandle	PPD_thread;
    Semaphore		PPD_sem;	/* the thread's start, the verify */
    byte		PPD_verCount;	/* verify: bytes still to go */
    word		PPD_verRes;	/* verify: the ParallelError */
    byte		PPD_portStatus;	/* PPS_OPEN */
    word		PPD_portNum;	/* ParallelPortNum */
#ifndef GEOS_HOST_DOS32
    char		PPD_path[128];	/* [parallel] deviceN */
    ghal_parallel	*PPD_host;	/* while open */
    ghal_irq_source	*PPD_hostIrq;
    Boolean		PPD_pending;	/* PPD_lastSent still to go: the
					 * host's ring was full */
#endif
} ParallelPortData;

struct _ParallelVectorData {
    ParallelPortData	*PVD_port;	/* the port on it */
    byte		PVD_irq;
    ghal_irq_source	*PVD_source;
};

/* a port interrupts (else a thread serves it) */
#ifdef GEOS_HOST_DOS32
#define ParallelUsesInts(ppd)	((ppd)->PPD_irq > 1)
#else
#define ParallelUsesInts(ppd)	TRUE
#endif

/* ------------------------------------------------------ parallelMain.c */

extern ParallelPortData lpt[PARALLEL_NUM_PORTS];
extern word numPorts;
extern word deviceMap;		/* ParallelDeviceMap */
extern ParallelVectorData primaryVec, alternateVec, weird1Vec, weird2Vec;

extern ParallelPortData *ParallelGetPortData(word unit);

/* ------------------------------------------------------ parallelInit.c */

extern Boolean ParallelRealInit(void);
extern void ParallelRealExit(void);
extern byte machine;		/* SysMachineType */

/* ------------------------------------------------------- parallelInt.c */

extern word ParallelCheckError(ParallelPortData *ppd);
extern Boolean ParallelDoRestart(ParallelPortData *ppd);
extern Boolean ParallelSendAndNotify(ParallelPortData *ppd, byte b);
extern StreamSpecialDataNotifyRoutine ParallelNotify;
extern TimerRoutine ParallelWatchdog;
extern void ParallelVectorInt(void *vector);
extern Boolean ParallelSuspend(void);
extern void ParallelUnsuspend(void);
extern Boolean ParallelStartThread(ParallelPortData *ppd);
extern void ParallelWriteCtrl(ParallelPortData *ppd, byte ctrl);
#ifndef GEOS_HOST_DOS32
extern void ParallelHostInt(void *port);
#endif

#endif /* PARALLEL_H */
