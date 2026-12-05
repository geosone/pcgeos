/*
 * mainMain.c -- after mainMain.asm: the library's entry routine.
 *
 * LCT_ATTACH reserves the thread-private words of the float stack handle
 * (two words: the handle has 32 bits); every new client thread gets a
 * stack (FloatInit, FP_DEFAULT_STACK_ELEMENTS, growing), and loses it when
 * it exits.
 *
 * Port32 has no coprocessor libraries (int8087.geo, intx87.geo): the
 * stack holds the host's doubles (Float/fpstack.h).  So there is no
 * "coprocessor" key to read, no DetectCoProcessor and no
 * OverwriteRelocationTable, and the idata semaphore and the thread list
 * of mainThread.asm are not needed (Port32/ABI.md 13bg).
 */
#include <geos.h>
#include <library.h>
#include <thread.h>
#include <math.h>
#include "../mathGlobals.h"

#define STACK_HAN_WORDS 2

Boolean _pascal MathLibraryEntry(LibraryCallType ty, GeodeHandle client)
{
    (void)client;
    switch (ty) {
    case LCT_ATTACH:
        stackHanOffset = ThreadPrivAlloc(STACK_HAN_WORDS,
                                         GeodeGetCodeProcessHandle());
        return stackHanOffset == 0;     /* no room: carry */
    case LCT_DETACH:
        if (stackHanOffset)
            ThreadPrivFree(stackHanOffset, STACK_HAN_WORDS);
        stackHanOffset = 0;
        break;
    case LCT_NEW_CLIENT_THREAD:
        FloatInit(FP_DEFAULT_STACK_ELEMENTS, FLOAT_STACK_GROW);
        break;
    case LCT_CLIENT_THREAD_EXIT:
        FloatExit();
        break;
    default:
        break;
    }
    return FALSE;
}
