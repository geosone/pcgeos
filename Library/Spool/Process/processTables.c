/*
 * processTables.c -- the tables of the routines of each kind of port
 * (the C port of processTables.asm), by PrinterPortType / 2: serial,
 * parallel, file, nothing, custom.
 *
 * Port32: the drivers' non-EC names only (one build).  portStrings, the
 * chunks of the port names for the error boxes (GetArgumentStrings of
 * processError.asm), come with the error boxes.
 */
#include "spoolLocal.h"

/* the drivers' permanent names; a custom port names its own */
const char *const portNameTable[SPOOL_NUM_PORT_TYPES] = {
    "serial.geo",		/* PPT_SERIAL */
    "parallel.geo",		/* PPT_PARALLEL */
    "filestr.geo",		/* PPT_FILE */
    NULL,			/* PPT_NOTHING: no driver */
    NULL			/* PPT_CUSTOM: "portDriver" of the printer */
};

SpoolPortVerifyRoutine *const portVerifyTable[SPOOL_NUM_PORT_TYPES] = {
    VerifySerialPort, VerifyParallelPort, VerifyFilePort,
    VerifyNothingPort, VerifyCustomPort
};

SpoolPortInitRoutine *const portInitTable[SPOOL_NUM_PORT_TYPES] = {
    InitSerialPort, InitParallelPort, InitFilePort,
    InitNothingPort, InitCustomPort
};

SpoolPortExitRoutine *const portExitTable[SPOOL_NUM_PORT_TYPES] = {
    ExitSerialPort, ExitParallelPort, ExitFilePort,
    ExitNothingPort, ExitCustomPort
};

/* the keys of the parallel ports in the ini file ([parallel]) */
const char *const parallelPortNames[4] = {
    "port1", "port2", "port3", "port4"
};

SpoolPortErrorRoutine *const portErrorTable[SPOOL_NUM_PORT_TYPES] = {
    ErrorSerialPort, ErrorParallelPort, ErrorFilePort,
    ErrorNothingPort, ErrorCustomPort
};

/* closing the port of an aborted job from the spooler's process
 * (CommPortErrorHandler): as the asm says, most stream drivers would
 * not survive another thread closing their port, so most do nothing */
SpoolPortCloseRoutine *const portCloseTable[SPOOL_NUM_PORT_TYPES] = {
    DoNothing, CloseParallelPort, DoNothing, DoNothing, CloseCustomPort
};

void DoNothing(ChunkHandle queue)
{
    (void) queue;
}

SpoolPortInputRoutine *const portInputTable[SPOOL_NUM_PORT_TYPES] = {
    InputSerialPort, InputNothingPort, InputNothingPort,
    InputNothingPort, InputNothingPort
};
