/*
 * spoolVariable.c -- after spoolVariable.def: the variables of the
 * spooler (declared in spoolLocal.h).
 */
#include "spoolLocal.h"

MemHandle	queueHandle;
SemaphoreHandle	queueSemaphore;
word		spoolStateFlags;
word		nextJobID;
word		customQueueID;
ThreadLockHandle errorThreadLock;
word		errorBoxCount;
word		spoolAckID;
optr		spoolAckOD;
Boolean		spoolDetachHeld;	/* Port32: a detach waits for the queues */
word		uiOptions;		/* SpoolUIOptions */
MemHandle	printerControlPanelBlock;
word		monikerHeight;
word		avgFontWidth;
TimerHandle	panelTimer;
word		panelTimerID;		/* Port32: TimerStop needs the ID */
ReservationHandle controlPanelReserve;
DriverStrategy	*parallelStrategy;
DriverStrategy	*serialStrategy;
/* (fileStrategy: processFile.c calls its driver through the job,
 * CallPort, as the asm did everywhere but for DR_STREAM_SET_NOTIFY) */
