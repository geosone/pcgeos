/*
 * processPort.c -- the port a queue prints to (the C port of
 * processPort.asm): loading its stream driver, opening and closing the
 * port, SpoolVerifyPrinterPort, and the notifications of the port
 * drivers.
 *
 * The port drivers are those of processTables.c (portNameTable), from
 * the system directory: serial.geo, parallel.geo, filestr.geo; a custom
 * port names its driver in the printer's category (key "portDriver"),
 * the nothing port needs none.  Port32: the non-EC names only (one
 * build).  The routines of each kind of port are called through the
 * tables of processTables.c, as in the asm.
 *
 * The notifications: a port gives its driver StreamErrorHandler as the
 * error notifier (and the serial port StreamInputHandler for incoming
 * data), with the queue's chunk handle as the data.  They come on the
 * driver's thread, so they only send MSG_SPOOL_COMM_ERROR (_INPUT) to
 * the spooler's process (processApp.goc), which calls
 * CommPortErrorHandler (CommPortInputHandler) with the queue locked.
 * The C file and CUPS drivers notify of nothing: they keep a write error
 * with the unit and fail the writes, so the printer driver's call fails
 * and the job ends with an error.
 */
#include "spoolLocal.h"
#include <string.h>

/* LoadPortDriverCommon: the port's driver, 0 if it cannot be loaded */
static GeodeHandle LoadPortDriverCommon(PrinterPortType type,
					const char *category)
{
    char name[FILE_LONGNAME_BUFFER_SIZE];
    const char *n = NULL;
    GeodeLoadError e;
    GeodeHandle gh = 0;
    word size;

    if ((word) type / 2 < SPOOL_NUM_PORT_TYPES)
	n = portNameTable[type / 2];
    if (!n) {
	if (!category ||
	    InitFileReadStringBuffer(category, "portDriver", name,
				     sizeof(name), &size))
	    return 0;
	n = name;
    }
    FilePushDir();
    FileSetStandardPath(SP_SYSTEM);
    gh = GeodeUseDriver(n, 0, 0, &e);
    FilePopDir();
    return gh;
}

/* LoadPortDriver: once per queue; TRUE (carry) on an error */
Boolean LoadPortDriver(SpoolJobInfo *j)
{
    GeodeHandle gh = 0;

    if (j->SJI_sHan)
	return FALSE;
    if (j->SJI_info.JP_portInfo.PPI_type != PPT_NOTHING) {
	gh = LoadPortDriverCommon(j->SJI_info.JP_portInfo.PPI_type,
				  j->SJI_info.JP_printerName);
	if (!gh) {
	    SpoolErrorBox(SERROR_NO_PORT_DRIVER, j->SJI_qHan);
	    return TRUE;
	}
    }
    j->SJI_sHan = gh;
    LockQueue();
    QUEUE(j->SJI_qHan)->QI_portHan = gh;
    UnlockQueue();
    return FALSE;
}

/* InitPrinterPort: TRUE and a PortErrors on an error */
Boolean InitPrinterPort(SpoolJobInfo *j, word *portError)
{
    word t = (word) j->SJI_info.JP_portInfo.PPI_type / 2;

    if (j->SJI_sHan)
	j->SJI_stream = DriverStrategyOf(GeodeInfoDriver(j->SJI_sHan));
    if (t >= SPOOL_NUM_PORT_TYPES) {
	*portError = PE_PORT_NOT_OPENED;
	return TRUE;
    }
    return portInitTable[t](j, portError);
}

void ClosePrinterPort(SpoolJobInfo *j)
{
    word t = (word) j->SJI_info.JP_portInfo.PPI_type / 2;

    if (t < SPOOL_NUM_PORT_TYPES)
	portExitTable[t](j);
}

/* SpoolVerifyPrinterPort: nothing and custom ports are not checked (a
 * custom port would need the printer's category); the others load
 * their driver and ask it (portVerifyTable).  Port32: the asm kept the
 * driver loaded; it is freed. */
SpoolOpStatus SpoolVerifyPrinterPort(PrintPortInfo *portInfo)
{
    GeodeHandle gh;
    Boolean bad;

    if (portInfo->PPI_type >= PPT_NOTHING)
	return SPOOL_OPERATION_SUCCESSFUL;
    gh = LoadPortDriverCommon(portInfo->PPI_type, NULL);
    if (!gh) {
	SpoolErrorBox(SERROR_CANT_LOAD_PORT_DRIVER, 0);
	return SPOOL_CANT_VERIFY_PORT;
    }
    bad = portVerifyTable[portInfo->PPI_type / 2]
	      (portInfo, DriverStrategyOf(GeodeInfoDriver(gh)));
    GeodeFreeDriver(gh);
    return bad ? SPOOL_CANT_VERIFY_PORT : SPOOL_OPERATION_SUCCESSFUL;
}

/* ---------------------------------------------------------------------
 * The notifications of the port drivers
 * ------------------------------------------------------------------- */

/* StreamErrorHandler: an error of the port of a queue; on the driver's
 * thread, so it only tells the spooler's process */
void _pascal StreamErrorHandler(word queue, word error, word side)
{
    (void) side;
    SpoolSendCommError((ChunkHandle) queue, error);
}

/* StreamInputHandler: data came in on the port of a queue (the serial
 * port: a printer that talks back) */
void _pascal StreamInputHandler(word queue, word count, word side)
{
    (void) count;
    (void) side;
    SpoolSendCommInput((ChunkHandle) queue);
}

/* CommPortErrorHandler: the error routine of the queue's port; if its
 * job was aborted already, the port is just closed, so that the queue's
 * thread, which is probably blocked writing to it, wakes up */
Boolean CommPortErrorHandler(ChunkHandle queue, word error)
{
    QueueInfo *q = QUEUE(queue);
    word t = (word) q->QI_portInfo.PPI_type / 2;

    if (t >= SPOOL_NUM_PORT_TYPES)
	return FALSE;
    if (q->QI_error == SI_ABORT) {
	portCloseTable[t](queue);
	return FALSE;
    }
    return portErrorTable[t](queue, error);
}

void CommPortInputHandler(ChunkHandle queue)
{
    word t = (word) QUEUE(queue)->QI_portInfo.PPI_type / 2;

    if (t < SPOOL_NUM_PORT_TYPES)
	portInputTable[t](queue);
}
