/*
 * processDualThread.c -- after processDualThread.asm, printing a swath
 * on a second thread while the next is rendered (PrintSwathNoBlocking,
 * PrintThreadPrintSwaths, PrintBlockOnPrintThread).  It is assembled
 * only with DUAL_THREADED_PRINTING defined (_DUAL_THREADED_PRINTING of
 * spoolConstant.def), which no product does: processGraphics.c prints
 * each swath on the queue's thread, as the default spooler.  Nothing is
 * in use.
 */
#include "spoolLocal.h"
