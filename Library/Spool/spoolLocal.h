/*
 * spoolLocal.h -- the spool library in C: the C form of spoolConstant.def,
 * spoolVariable.def, spoolGlobal.def and Process/processConstant.def, as
 * far as the C files beside the asm need them.
 *
 * Port32 (Port32/ABI.md section 13w): the spooler is a library with a
 * process (spool32.gp), as in DOS16; of its UI so far only the
 * PageSizeControl (UI/uiPageSizeCtrl.goc, section 13ax), not yet the
 * PrintControl, the printer control panel and the error boxes.  What it
 * does:
 *   - the queues and their threads (Process/processQueue.c,
 *     processUtils.c, processLoop.c, processLockQueue.c);
 *   - printing a spool file on a PDL printer (processThread.c,
 *     processPDL.c); graphics and text modes come with the printer
 *     drivers that need them;
 *   - the ports: file (processFile.c, filestr.geo), custom
 *     (processCustom.c, e.g. cups.geo), nothing (processNothing.c),
 *     serial (processSerial.c) and parallel (processParallel.c), the
 *     last two through serial.geo and parallel.geo; the routines of
 *     each kind of port are in the tables of processTables.c, the
 *     notifications of the port drivers come in through processPort.c;
 *   - the printers of the ini file (Lib/libPrinter.c) and the spool
 *     files (Lib/libMisc.c).
 * The build options of the default spooler: no labels, no printing
 * dialog, no dual-threaded printing, no non-spooled printing.
 */
#ifndef SPOOLLOCAL_H
#define SPOOLLOCAL_H

#include <geos.h>
#include <heap.h>
#include <lmem.h>
#include <chunkarr.h>
#include <file.h>
#include <fileEnum.h>
#include <geode.h>
#include <driver.h>
#include <geosdriver.h>
#include <initfile.h>
#include <sem.h>
#include <thread.h>
#include <timer.h>
#include <timedate.h>
#include <system.h>
#include <char.h>
#include <graphics.h>
#include <gstring.h>
#include <font.h>
#include <print.h>
#include <streamC.h>
#ifndef SPOOL_TYPES_FROM_GOH
#include <spoolC.h>
#else
/* a .goc file of the Process module (Process/processInt.goh): spool.goh
 * has the types and routines of spoolC.h, but not these */
#define SJP_NOT_PRINTING		0x00
#define SJP_PRINTING_NO_PAGE_INFO	0xff
#define SJP_PRINTING			0xfe
#endif
#include <Internal/streamDr.h>
#include <Internal/printDr.h>
#include <Internal/parallDrFn.h>
#include <Internal/serialDrFn.h>

/* ---------------------------------------------------------------------
 * processConstant.def
 * ------------------------------------------------------------------- */

#define SPOOL_FILE_BUFFER_SIZE		1024
#define SPOOL_PARALLEL_BUFFER_SIZE	1024
#define SPOOL_SERIAL_OUTPUT_BUFFER_SIZE	1024
#define SPOOL_SERIAL_INPUT_BUFFER_SIZE	128
#define SPOOL_INVALID_JOB_ID		0xffff

/* SpoolPrintState */
#define SPS_TIRAMISU_PRINTING	0x20	/* fax printing */
#define SPS_FORM_FEED		0x10	/* FormFeedFlag */
#define SPS_TILED		0x08	/* TiledFlag */
#define SPS_ROTATED		0x04	/* RotatedFlag */
#define SPS_SMARTS		0x03	/* PrinterSmart */

/* OrientBits: the index of CalcDocOrientation's routines */
#define OB_PDL			0x08
#define OB_ROTATE		0x04
#define OB_SCALE_TO_FIT		0x02

/* SpoolInterruptions (QI_error) */
#define SI_KEEP_GOING		0
#define SI_PAUSE		1	/* pause while an error is up */
#define SI_ABORT		2	/* abort the current job */
#define SI_DETACH		3	/* detaching while printing */
#define SI_ERROR		4	/* encountered an error */

/* PortErrors */
#define PE_PORT_NOT_OPENED	0
#define PE_PORT_INIT_ERROR	1

/* PrintStatusChangeType of gcnlist.goh (MSG_PRINT_STATUS_CHANGE), for
 * the C files */
#define SPOOL_PSCT_NEW_PAGE	0	/* data: the physical page */
#define SPOOL_PSCT_COMPLETE	1
#define SPOOL_PSCT_CANCELED	2
#define SPOOL_PSCT_ERROR	3

/* SpoolJobAction */
#define SJA_HURRY		0
#define SJA_DELAY		2
#define SJA_PRIORITY		4

/* spoolConstant.def: SpoolerState */
#define SS_DETACHING		0x8000
#define SS_DETACH_DIALOG	0x4000

/* the heap space a queue's thread reserves (spoolConstant.def) */
#define SPOOL_STANDARD_RESERVATION	50

/* the answers of SpoolErrorBox: InteractionCommand values of
 * Objects/gInterC.h, which needs the UI */
#define SPOOL_IC_DISMISS	1
#define SPOOL_IC_OK		5
#define SPOOL_IC_YES		6
#define SPOOL_IC_NO		7
#define SPOOL_IC_NULL		0	/* the box was not put up */

/* the printer control panel (processConstant.def,
 * Process/processControlPanel.goc) */
#define SPOOL_TITLE_JOB_ID		0xfffe	/* the list's title */
#define SPOOL_CONTROL_PANEL_RESERVATION	11	/* 11K */
#define PRINTER_STATUS_MAX_LEN		12
/* a printer's name plus "on LPT?" */
#define PRINTER_NAME_PORT_LENGTH	(GEODE_MAX_DEVICE_NAME_SIZE + 10)

typedef struct {
    char		BPI_nameString[PRINTER_NAME_PORT_LENGTH];
    PrintPortInfo	BPI_portInfo;
} BasicPrinterInfo;

/* SelectedJobInfo */
#define SJI_PRINTING	0x08	/* the selected job is printing */
#define SJI_NEXT	0x04	/* it is the next one to print */
#define SJI_LAST	0x02	/* it is the last one */
#define SJI_NONE	0x01	/* no job selected: an empty queue */

typedef struct {
    ChunkHandle	PCP_printerList;	/* chunk array of BasicPrinterInfo */
    word	PCP_numberOfPrinters;
    word	PCP_currentPrinter;	/* element shown */
    word	PCP_numberOfJobs;	/* jobs in the list */
    byte	PCP_selectedJobInfo;	/* SelectedJobInfo */
} PrinterControlPanelData;

typedef struct {
    LMemBlockHeader		PCPLH_header;
    PrinterControlPanelData	PCPLH_data;
} PrinterControlPanelLMemHeader;

/* the swath of graphics printing: 256K (processConstant.def) */
#define SPOOL_SWATH_DATA_SIZE	0x40000UL

/* ---------------------------------------------------------------------
 * The print queue: an LMem block of the spooler, shared by all threads
 * (LockQueue).  Its chunks are the queues (one per port, each with its
 * thread) and their jobs.
 * ------------------------------------------------------------------- */

typedef struct {
    ChunkHandle		JIS_next;	/* next job in the queue */
    ChunkHandle		JIS_queue;	/* the queue it is in */
    SpoolTimeStruct	JIS_time;	/* time stamp */
    word		JIS_jobID;
    JobParameters	JIS_info;	/* JP_size bytes, as passed */
} JobInfoStruct;

#define JIS_SIZE(jpSize) \
    ((word) (offsetof(JobInfoStruct, JIS_info) + (jpSize)))

struct _SpoolJobInfo;

typedef struct {
    ChunkHandle		QI_next;	/* next queue */
    ThreadHandle	QI_thread;	/* the queue's thread */
    char		QI_device[MAX_DEVICE_NAME_SIZE];
    PrintPortInfo	QI_portInfo;
    ChunkHandle		QI_curJob;	/* the current job */
    struct _SpoolJobInfo *QI_threadInfo;	/* the thread's job */
    FileHandle		QI_fileHan;	/* gstring file */
    dword		QI_filePos;	/* where the current page starts */
    word		QI_curPage;	/* current page number */
    byte		QI_error;	/* SpoolInterruptions */
    word		QI_timeout;	/* unused */
    byte		QI_maxRetry;	/* retries to begin with */
    byte		QI_curRetry;	/* retries left */
    PrinterResend	QI_resend;
    GeodeHandle		QI_portHan;	/* port driver */
    GeodeHandle		QI_pdHan;	/* printer driver */
    word		QI_numPhysPgs;	/* physical pages of the job */
    word		QI_curPhysPg;	/* the current physical page */
} QueueInfo;

typedef struct {
    LMemBlockHeader	PQ_header;
    word		PQ_numQueues;	/* active queues */
    word		PQ_numJobs;	/* jobs in all queues */
    ChunkHandle		PQ_firstQueue;
    /* Port32: the jobs added while their port had no queue, until the
     * process has made one (MSG_SPOOL_CREATE_THREAD), chained by
     * JIS_next; SpoolInfo, SpoolDelJob find them (the asm's did not) */
    ChunkHandle		PQ_pendingJobs;
} PrintQueue;

/* the job a queue's thread prints: on its stack, as the asm's curJob */
typedef struct _SpoolJobInfo {
    ChunkHandle		SJI_qHan;	/* our queue */
    JobParameters	SJI_info;	/* copied from the job */
    FileHandle		SJI_fHan;	/* spool file */
    dword		SJI_fPos;	/* where the current page starts */
    DriverStrategy	*SJI_stream;	/* port driver strategy */
    GeodeHandle		SJI_sHan;	/* port driver */
    DriverStrategy	*SJI_pDriver;	/* printer driver strategy */
    GeodeHandle		SJI_pdHan;	/* printer driver */
    GeodeHandle		SJI_prev_pdHan;	/* the previous job's */
    GStateHandle	SJI_gstring;	/* the spool file's gstring */
    MemHandle		SJI_pstate;	/* PState + JobParameters */
    GStateHandle	SJI_gstate;	/* to draw to */
    word		SJI_pXres, SJI_pYres;	/* resolution (dpi) */
    WWFixedAsDWord	SJI_pXscale, SJI_pYscale;
    word		SJI_bandW;	/* band width (pixels) */
    word		SJI_bandH;	/* band height (pixels) */
    word		SJI_swathH;	/* swath height (pixels) */
    dword		SJI_pageH;	/* page height (pixels) */
    dword		SJI_curScan;
    byte		SJI_numCopies;	/* copies left (uncollated) */
    BMFormat		SJI_colorFormat;
    word		SJI_colorCorrection;
    TransMatrix		SJI_oldMatrix;
    TransMatrix		SJI_defMatrix;	/* CalcDocOrientation's */
    TransMatrix		SJI_xloopTM;
    TransMatrix		SJI_yloopTM;
    byte		SJI_printState;	/* SpoolPrintState */
    word		SJI_xPages;	/* sheets across */
    word		SJI_curxPage;
    word		SJI_yPages;	/* sheets down */
    word		SJI_curyPage;
    word		SJI_printWidth;	/* printable area of the paper */
    word		SJI_printHeight;
    dword		SJI_docWidth;	/* printable area of the document */
    dword		SJI_docHeight;
    /* graphics modes (processGraphics.c): the swath's bitmap in a
     * temporary VM file of SP_SPOOL, its window */
    char		SJI_bmFileName[16];
    VMFileHandle	SJI_bmFileHan;
    VMBlockHandle	SJI_bmHan;
    WindowHandle	SJI_bmWinHan;
    /* text modes (processText.c; the asm shared the graphics fields) */
    MemHandle		SJI_tsHan;	/* the TextStrings block */
    word		SJI_textTileX;	/* the sheet's left edge */
    word		SJI_textTileXright; /* and right one */
    dword		SJI_textTileY;	/* its top */
    word		SJI_textXPosition; /* the place of a style run */
    word		SJI_textYPosition;
} SpoolJobInfo;

#define PAPER_INFO(j)	((j)->SJI_info.JP_paperSizeInfo)
#define DOC_INFO(j)	((j)->SJI_info.JP_docSizeInfo)

/* ---------------------------------------------------------------------
 * spoolVariable.def
 * ------------------------------------------------------------------- */

extern MemHandle	queueHandle;	/* the PrintQueue (0: none) */
extern SemaphoreHandle	queueSemaphore;
extern word		spoolStateFlags;	/* SpoolerState */
extern word		nextJobID;
extern word		customQueueID;
extern ThreadLockHandle	errorThreadLock;
extern word		errorBoxCount;
extern word		spoolAckID;	/* of the MSG_META_DETACH held back */
extern optr		spoolAckOD;
extern Boolean		spoolDetachHeld;	/* until the threads are gone */
/* the SpoolUIOptions of [spool] uiOptions (spoolConstant.def), read when
 * the spooler starts (processApp.goc); the UI module's .goc files, which
 * cannot include this header (spool.goh has its types), declare them in
 * UI/uiInt.goh */
#define SUIO_SIMPLE			0x8000	/* "simplified" UI */
#define SUIO_PRINT_TO_FILE		0x4000
#define SUIO_TIMEOUT_RETRY		0x2000
#define SUIO_NO_PRINTER_GROUP		0x1000
#define SUIO_NO_MAKE_NEXT_OR_LAST	0x0800
#define DEFAULT_SPOOL_UI_OPTIONS	(SUIO_TIMEOUT_RETRY | SUIO_PRINT_TO_FILE)
extern word		uiOptions;
/* the printer control panel, while it is up (spoolVariable.def) */
extern MemHandle	printerControlPanelBlock;	/* its data */
extern word		monikerHeight;	/* of a line of its job list */
extern word		avgFontWidth;	/* the average width of its font */
extern TimerHandle	panelTimer;	/* (timerHandle) the minute timer */
extern word		panelTimerID;
extern ReservationHandle controlPanelReserve;	/* GeodeRequestSpace */
/* the strategy routines of the open parallel and serial ports, for the
 * port drivers' notifications (processParallel.c, processSerial.c) */
extern DriverStrategy	*parallelStrategy;
extern DriverStrategy	*serialStrategy;

/* the queue, while it is locked */
#define PQ()		((PrintQueue *) MemDeref(queueHandle))
#define QUEUE(ch)	((QueueInfo *) LMemDerefHandles(queueHandle, ch))
#define JOB(ch)		((JobInfoStruct *) LMemDerefHandles(queueHandle, ch))

/* ---------------------------------------------------------------------
 * The routines
 * ------------------------------------------------------------------- */

/* processLockQueue.c: TRUE (carry) if there is no queue; the semaphore
 * is held either way, as in the asm */
extern Boolean LockQueue(void);
extern void UnlockQueue(void);

/* processUtils.c */
extern void AllocPrintQueue(void);
extern ChunkHandle FindRightQueue(const PrintPortInfo *port);
extern void InsertJobIntoQueue(ChunkHandle job, ChunkHandle queue);
extern ChunkHandle MapJobIDtoHandle(word jobID);
/* the job off the list of jobs waiting for their queue; FALSE if it is
 * not on it */
extern Boolean UnlinkPendingJob(ChunkHandle job);
extern void SendJobAddedNotification(ChunkHandle job);
extern void SendJobRemovedNotification(ChunkHandle job);
extern ChunkHandle AllocDeviceQueue(ChunkHandle job);

/* processQueue.c */
extern word SpoolAddJobInternal(const JobParameters *params, word jobID);
extern Boolean SpoolQueueCheckJobsWantingWarning(void);
extern Boolean SpoolCheckJobAndPrinter(const JobInfoStruct *j,
				       const char *printer);
extern SpoolOpStatus SpoolInfoQueueForPrinter(SpoolInfoQueueParams *p,
					      const char *printer);

/* processLoop.c */
extern word SpoolThreadBirth(word queue);

/* processThread.c */
extern void GetJobInfo(SpoolJobInfo *j);
extern void PrintFile(SpoolJobInfo *j);
extern void StoppedByError(SpoolJobInfo *j);
extern Boolean RemoveJob(SpoolJobInfo *j);
extern Boolean CheckForErrors(SpoolJobInfo *j, byte *interruption);
extern void BumpPageNumber(SpoolJobInfo *j);
extern void BumpPhysPageNumber(SpoolJobInfo *j);
extern word WillDocumentFit(const PageSizeReport *doc,
			    const PageSizeReport *paper);
extern Boolean ProcessStartPage(SpoolJobInfo *j);
extern Boolean ProcessEndPage(SpoolJobInfo *j, GSRetType *ret,
			      word data);
extern Boolean CallPrinter(SpoolJobInfo *j, word function, DriverRegs *r);
extern Boolean CallPort(SpoolJobInfo *j, word function, DriverRegs *r);

/* processPDL.c */
extern word DoPDLInit(SpoolJobInfo *j);
extern void DoPDLCleanup(SpoolJobInfo *j);
extern GSRetType PrintPDLPage(SpoolJobInfo *j);

/* Process/processGraphics.c */
extern word DoGraphicsInit(SpoolJobInfo *j);
extern void DoGraphicsCleanup(SpoolJobInfo *j);
extern GSRetType PrintGraphicsPage(SpoolJobInfo *j);

/* Process/processText.c */
extern word DoTextInit(SpoolJobInfo *j);
extern void DoTextCleanup(SpoolJobInfo *j);
extern GSRetType PrintTextPage(SpoolJobInfo *j);

/* processPort.c */
extern Boolean LoadPortDriver(SpoolJobInfo *j);
extern Boolean InitPrinterPort(SpoolJobInfo *j, word *portError);
extern void ClosePrinterPort(SpoolJobInfo *j);
/* the notifiers the ports give their drivers (SNM_ROUTINE): the data is
 * the queue's chunk handle */
extern void _pascal StreamErrorHandler(word queue, word error, word side);
extern void _pascal StreamInputHandler(word queue, word count, word side);
/* a port driver's error or input, on the spooler's process thread with
 * the queue locked; TRUE (carry) if the job is to be aborted */
extern Boolean CommPortErrorHandler(ChunkHandle queue, word error);
extern void CommPortInputHandler(ChunkHandle queue);

/* processTables.c: the routines of the kinds of port, by
 * PrinterPortType / 2.  Init: TRUE and a PortErrors on an error; verify
 * (the port's driver loaded): TRUE if the port is not usable; error
 * (the queue locked, may be unlocked meanwhile): TRUE if the job is to
 * be aborted; close (the queue locked): the port of a job that was
 * aborted already; input (the queue locked): data came in. */
typedef Boolean SpoolPortInitRoutine(SpoolJobInfo *j, word *portError);
typedef void SpoolPortExitRoutine(SpoolJobInfo *j);
typedef Boolean SpoolPortVerifyRoutine(PrintPortInfo *port,
				       DriverStrategy *strategy);
typedef Boolean SpoolPortErrorRoutine(ChunkHandle queue, word error);
typedef void SpoolPortCloseRoutine(ChunkHandle queue);
typedef void SpoolPortInputRoutine(ChunkHandle queue);
#define SPOOL_NUM_PORT_TYPES	5
extern const char *const portNameTable[SPOOL_NUM_PORT_TYPES];
extern SpoolPortVerifyRoutine *const portVerifyTable[SPOOL_NUM_PORT_TYPES];
extern SpoolPortInitRoutine *const portInitTable[SPOOL_NUM_PORT_TYPES];
extern SpoolPortExitRoutine *const portExitTable[SPOOL_NUM_PORT_TYPES];
extern const char *const parallelPortNames[4];
extern SpoolPortErrorRoutine *const portErrorTable[SPOOL_NUM_PORT_TYPES];
extern SpoolPortCloseRoutine *const portCloseTable[SPOOL_NUM_PORT_TYPES];
extern SpoolPortInputRoutine *const portInputTable[SPOOL_NUM_PORT_TYPES];
extern void DoNothing(ChunkHandle queue);

/* the kinds of port (processSerial.c, processParallel.c, processFile.c,
 * processNothing.c, processCustom.c) */
extern Boolean InitSerialPort(SpoolJobInfo *j, word *portError);
extern void ExitSerialPort(SpoolJobInfo *j);
extern Boolean VerifySerialPort(PrintPortInfo *port, DriverStrategy *s);
extern Boolean ErrorSerialPort(ChunkHandle queue, word error);
extern void InputSerialPort(ChunkHandle queue);
extern Boolean InitParallelPort(SpoolJobInfo *j, word *portError);
extern void ExitParallelPort(SpoolJobInfo *j);
extern Boolean VerifyParallelPort(PrintPortInfo *port, DriverStrategy *s);
extern Boolean ErrorParallelPort(ChunkHandle queue, word error);
extern void CloseParallelPort(ChunkHandle queue);
extern Boolean InitFilePort(SpoolJobInfo *j, word *portError);
extern void ExitFilePort(SpoolJobInfo *j);
extern Boolean VerifyFilePort(PrintPortInfo *port, DriverStrategy *s);
extern Boolean ErrorFilePort(ChunkHandle queue, word error);
extern Boolean InitNothingPort(SpoolJobInfo *j, word *portError);
extern void ExitNothingPort(SpoolJobInfo *j);
extern Boolean VerifyNothingPort(PrintPortInfo *port, DriverStrategy *s);
extern Boolean ErrorNothingPort(ChunkHandle queue, word error);
extern void InputNothingPort(ChunkHandle queue);
extern Boolean InitCustomPort(SpoolJobInfo *j, word *portError);
extern void ExitCustomPort(SpoolJobInfo *j);
extern Boolean VerifyCustomPort(PrintPortInfo *port, DriverStrategy *s);
extern Boolean ErrorCustomPort(ChunkHandle queue, word error);
extern void CloseCustomPort(ChunkHandle queue);

/* processError.c: InteractionCommand of the answer */
extern word SpoolErrorBox(word error, ChunkHandle queue);

/* processRestart.c: the start; processApp.goc: the state file of a
 * detach */
extern void SpoolBirth(void);
extern void SaveQueueState(void);

/* processApp.goc: messages to the spooler's process, notifications */
extern void SpoolSendCreateThread(ChunkHandle job);
extern void SpoolSendCommError(ChunkHandle queue, word error);
extern void SpoolSendCommInput(ChunkHandle queue);
extern void SpoolSendJobNotification(Boolean added, word jobID,
				     PrinterPortType type, word portNum);
extern void SpoolSendStatusChange(word type, word jobID, word data);
extern void SpoolSendPrintersChanged(void);

/* Lib/libPrinter.c */
extern PrinterDriverType ReadPrinterDriverType(const char *printer);

/* Lib/libHost.c: the host's printers into the printer list */
extern void SpoolSyncHostPrinters(void);

/* Lib/libPaper.c: the pre-defined paper size of width x height, 0 if
 * none */
extern word SpoolFindPaperSize(word width, word height);

/* the state file of the queue (processApp.goc, processRestart.c) */
#define SPOOL_STATE_FILE	"spoolsta.dat"
#define SPOOL_STATE_MAGIC	0x53505347UL	/* "GSPS" */
#define SPOOL_STATE_VERSION	1

typedef struct {
    dword	SSH_magic;
    word	SSH_version;
    word	SSH_nextJobID;		/* the asm's LMBH_handle */
    word	SSH_numJobs;
    word	SSH_jobParamsSize;	/* sizeof(JobParameters) */
} SpoolStateHeader;

typedef struct {
    word	SSJ_jobID;
    word	SSJ_size;		/* JP_size: the bytes that follow */
} SpoolStateJob;

#endif /* SPOOLLOCAL_H */
