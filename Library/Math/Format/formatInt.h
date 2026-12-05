/*
 * formatInt.h -- the older format array routines of Format/
 * (formatMain.c, formatUtils.c).
 *
 * In the asm they are dead code: no manager includes formatMain.asm or
 * formatUtils.asm, the FloatCtrlInfoStruc they take is defined nowhere,
 * and FLOAT_FORMAT_ADD_ENTRY / _DELETE_ENTRY are no messages.  They are
 * ported as plain functions (not exported) with the structure as their
 * comments describe it; the controller (UI/) uses its own routines.
 */
#ifndef __FORMAT_INT_H
#define __FORMAT_INT_H

/* FloatCtrlInfoStruc, as formatMain.asm uses it */
typedef struct {
    word                FCIS_listEntryNum;
    MemHandle           FCIS_fmtArrayHan;
    FormatArrayHeader  *FCIS_fmtArray;          /* FCIS_fmtArraySeg */
    word                FCIS_fmtToken;
    MemHandle           FCIS_fmtParamsHan;
} FloatCtrlInfoStruc;

extern FormatEntry *FloatFormatUseFreeFormatEntry(MemHandle mem,
                                                  FormatArrayHeader **array);
extern void FloatFormatGetFormatParams(FloatCtrlInfoStruc *info);
extern void FloatFormatGetNumFormats(FloatCtrlInfoStruc *info,
                                     word *preDef, word *userDef);
extern word FloatFormatAddEntry(MemHandle array, MemHandle params);
extern void FloatFormatDeleteEntry(MemHandle array, word token);

#endif
