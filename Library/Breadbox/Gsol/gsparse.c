/*
 * gsparse.c -- gsparse.asm in C: My_GrParseGString, GrParseGString with
 * the data of the GSOL parser (its memory handle, the parsing gstate)
 * handed to the element callback.  The asm's callback thunk got them in
 * registers; the callback of Port32's GrParseGString has the element
 * alone, so they are kept here, under the library's thread lock (two
 * geodes may parse at the same time).
 */
#include <geos.h>
#include <graphics.h>
#include <gstring.h>
#include <sem.h>
#include "gsolInt.h"

/* made by the library's entry, gsol.goc */
ThreadLockHandle gsolParseLock;

static GStateHandle parseGState;
static MemHandle parseData;

/* the callback: GSOLOneGStringElement(element, gstate, data) */
static Boolean ParseCallback(void *element)
{
    return GSOLOneGStringElement((byte *) element, parseGState, parseData);
}

void _pascal
My_GrParseGString(GStateHandle gstate, GStateHandle gstring, word flags,
		  MemHandle h)
{
    GStateHandle prevGState;
    MemHandle prevData;

    ThreadGrabThreadLock(gsolParseLock);
    prevGState = parseGState;
    prevData = parseData;
    parseGState = gstate;
    parseData = h;
    GrParseGString(gstate, gstring, (GSControl) flags, ParseCallback);
    parseGState = prevGState;
    parseData = prevData;
    ThreadReleaseThreadLock(gsolParseLock);
}
