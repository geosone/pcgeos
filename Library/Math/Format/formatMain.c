/*
 * formatMain.c -- after formatMain.asm: the older format array routines
 * (a format array in a memory block): the parameters of a list entry,
 * the number of formats, an entry added and deleted.  Dead code in the
 * asm build (formatInt.h); kept here as the asm has it.
 */
#include <geos.h>
#include <heap.h>
#include <math.h>
#include <ec.h>
#include <string.h>     /* memcpy */
#include "../mathGlobals.h"
#include "../mathConstants.h"
#include "formatInt.h"

#define FORMAT_ENTRY(base, off) ((FormatEntry *)((byte *)(base) + (off)))

/* FloatFormatGetFormatParams: the format of FCIS_listEntryNum: its token
 * (FCIS_fmtToken) and a copy of its parameters in a new block
 * (FCIS_fmtParamsHan) */
void FloatFormatGetFormatParams(FloatCtrlInfoStruc *info)
{
    MemHandle h = MemAlloc(sizeof(FormatParams), HF_SHARABLE,
                           HAF_ZERO_INIT | HAF_LOCK);
    FormatParams *p = MemDeref(h);
    word entry = info->FCIS_listEntryNum, token;

    info->FCIS_fmtParamsHan = h;
    if (entry < NUM_PRE_DEF_FORMATS) {
        memcpy(p, &FormatPreDefTbl[entry], sizeof(FormatParams));
        token = (word)(entry * sizeof(FormatParams)) | FORMAT_ID_PREDEF;
    } else {
        FormatArrayHeader *a = info->FCIS_fmtArray;
        word si = sizeof(FormatArrayHeader);

        EC_ERROR_IF(a->FAH_signature != FORMAT_ARRAY_HDR_SIG,
                    FLOAT_FORMAT_BAD_FORMAT_ARRAY);
        for (;;) {
            FormatEntry *e = FORMAT_ENTRY(a, si);
            if (e->FE_used) {
                EC_ERROR_IF(e->FE_used != 0xff, FLOAT_FORMAT_BAD_FORMAT_ENTRY);
                if (e->FE_listEntryNumber == entry)
                    break;
            }
            si += sizeof(FormatEntry);
            EC_ERROR_IF(si >= a->FAH_formatArrayEnd,
                        FLOAT_FORMAT_BAD_FORMAT_LIST);
        }
        memcpy(p, &FORMAT_ENTRY(a, si)->FE_params, sizeof(FormatParams));
        token = si;
    }
    info->FCIS_fmtToken = token;
    MemUnlock(h);
}

/* FloatFormatGetNumFormats: the pre-defined and the user's formats */
void FloatFormatGetNumFormats(FloatCtrlInfoStruc *info, word *preDef,
                              word *userDef)
{
    FormatArrayHeader *a = info->FCIS_fmtArray;

    EC_ERROR_IF(a->FAH_signature != FORMAT_ARRAY_HDR_SIG,
                FLOAT_FORMAT_BAD_FORMAT_ARRAY);
    *preDef = NUM_PRE_DEF_FORMATS;
    *userDef = a->FAH_numUserDefEntries;
}

/* FloatFormatAddEntry: the FormatParams of a block added to the format
 * array; its token.  QUIRK: the asm did not check that an entry was
 * found (the carry of FloatFormatUseFreeFormatEntry); here 0 then. */
word FloatFormatAddEntry(MemHandle array, MemHandle params)
{
    FormatParams *p = MemLock(params);
    FormatArrayHeader *a = MemLock(array);
    FormatEntry *e;
    word token = 0;

    EC_ERROR_IF(a->FAH_signature != FORMAT_ARRAY_HDR_SIG,
                FLOAT_FORMAT_BAD_FORMAT_ARRAY);
    e = FloatFormatUseFreeFormatEntry(array, &a);
    if (e) {
        e->FE_listEntryNumber = (word)(a->FAH_numUserDefEntries +
                                       NUM_PRE_DEF_FORMATS);
        a->FAH_numUserDefEntries++;
        token = (word)((byte *)e - (byte *)a);
        memcpy(&e->FE_params, p, sizeof(FormatParams));
    }
    MemUnlock(array);
    MemUnlock(params);
    return token;
}

/* FloatFormatDeleteEntry: the entry at the token deleted, the list
 * entries of the entries before it after its one less.  (The asm also
 * called FloatFormatDeleteFormatUpdateListEntries, which exists nowhere;
 * its loop below does that, over the entries before the deleted one, as
 * it has it.) */
void FloatFormatDeleteEntry(MemHandle array, word token)
{
    FormatArrayHeader *a = MemLock(array);
    word n, di;

    EC_ERROR_IF(a->FAH_signature != FORMAT_ARRAY_HDR_SIG,
                FLOAT_FORMAT_BAD_FORMAT_ARRAY);
    FORMAT_ENTRY(a, token)->FE_used = 0;
    EC_ERROR_IF(a->FAH_numUserDefEntries == 0, FLOAT_FORMAT_ASSERTION_FAILED);
    a->FAH_numUserDefEntries--;
    n = FORMAT_ENTRY(a, token)->FE_listEntryNumber;
    for (di = sizeof(FormatArrayHeader); di < token; di += sizeof(FormatEntry)) {
        FormatEntry *e = FORMAT_ENTRY(a, di);
        if (!e->FE_used)
            continue;
        EC_ERROR_IF(n == e->FE_listEntryNumber, FLOAT_FORMAT_BAD_FORMAT_LIST);
        if ((sword)n > (sword)e->FE_listEntryNumber)
            continue;
        e->FE_listEntryNumber--;
    }
    MemUnlock(array);
}
