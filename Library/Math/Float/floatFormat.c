/*
 * floatFormat.c -- after floatFormat.asm: the format string of a format
 * (FloatGenerateFormatStr) and a number formatted with a format token
 * (FloatFormatNumber).
 *
 * The asm's FloatGenerateFormatStr took the frame of its caller (bp)
 * and the sign in al; here the frame is passed.  FloatFormatNumber
 * returns the length (the asm's far routine did, in cx; its C stub
 * returned nothing).
 */
#include <string.h>
#include "fpstack.h"
#include <heap.h>
#include <math.h>
#include <ec.h>
#include "floatConstant.h"
#include "floatFloatToAscii.h"
#include "../mathGlobals.h"

/* FloatGenerateFormatStr: e.g. "#,##0.00" with the signs, header and
 * trailer of the format, of a positive number (positive) or a negative
 * one; " << 3" or " >> 3" after it for a decimal offset */
void _pascal FloatGenerateFormatStr(FFA_stackFrame *frame,
                                    char *resultLocation, Boolean positive)
{
    FloatFloatToAsciiParams *p = &frame->FFA_float.FFA_params;
    char *o = resultLocation;
    int di = 0;
    char c;

    frame->FFA_float.FFA_saveDI = 0;
    Float1();                           /* a number of that sign */
    if (!positive)
        FloatNegate();
    di = FloatFFADoPreNumeric(frame, o, di);

    if (p->formatFlags & FFAF_SCIENTIFIC) {
        c = '0';                        /* "normalized": always a 0 */
    } else {
        if (p->formatFlags & FFAF_USE_COMMAS) {
            o[di++] = '#';
            o[di++] = ',';
            o[di++] = '#';
            o[di++] = '#';
        }
        c = (p->formatFlags & FFAF_NO_LEAD_ZERO) ? '#' : '0';
    }
    o[di++] = c;

    if (p->decimalLimit) {
        int n = p->decimalLimit;
        o[di++] = '.';
        c = (p->formatFlags & FFAF_NO_TRAIL_ZEROS) ? '#' : '0';
        while (n--)
            o[di++] = c;
    }
    if (p->formatFlags & FFAF_SCIENTIFIC) {
        o[di++] = 'E';
        o[di++] = '+';
        o[di++] = '0';
        o[di++] = '0';
    }
    di = FloatFFADoPostNumeric(frame, o, di);

    if (p->decimalOffset != 0) {
        sword off = (sbyte)p->decimalOffset;
        o[di++] = ' ';
        c = off > 0 ? '<' : '>';
        o[di++] = c;
        o[di++] = c;
        o[di++] = ' ';
        if (off < 0)
            off = (sword)-off;
        di = FloatFFAConvertWordToAscii(o, di, (word)off);
    }
    o[di] = '\0';
    FloatDrop();
}

/* FloatFormat_PreDef: the parameters of a pre-defined format; the token
 * is the byte offset of its FormatParams in the table */
static void FloatFormat_PreDef(FormatIdType token,
                               FloatFloatToAsciiParams_Union *params)
{
    word off = (word)(token & ~FORMAT_ID_PREDEF);

    EC_ERROR_IF(off % sizeof(FormatParams), FORMAT_BAD_PRE_DEF_TOKEN);
    EC_ERROR_IF(off >= sizeof(FormatParams) * NUM_FORMAT_PARAMS,
                FORMAT_BAD_PRE_DEF_TOKEN);
    /* (FP_params is at the start of a FormatParams) */
    memcpy(params, (const byte *)FormatPreDefTbl + off,
           sizeof(FloatFloatToAsciiParams));
}

/* FloatFormat_UserDef: the parameters of a format of the user, in the
 * format array of a document */
static void FloatFormat_UserDef(FormatIdType token, VMBlockHandle blk,
                                VMFileHandle file,
                                FloatFloatToAsciiParams_Union *params)
{
    MemHandle h = MemAlloc(sizeof(FormatInfoStruc), HF_SWAPABLE,
                           HAF_LOCK | HAF_ZERO_INIT);
    FormatInfoStruc *fis = MemDeref(h);

    fis->FIS_signature = FORMAT_INFO_STRUC_ID;
    fis->FIS_childBlk = (MemHandle)-1;
    fis->FIS_userDefFmtArrayBlkHan = blk;
    fis->FIS_userDefFmtArrayFileHan = file;
    fis->FIS_curToken = token;
    FloatFormatGetFormatParamsWithToken(fis, &fis->FIS_curParams);
    memcpy(params, &fis->FIS_curParams.FP_params,
           sizeof(FloatFloatToAsciiParams_Union));
    MemFree(h);
}

/* FloatFormatNumber: the number at floatNum formatted with a format */
word _pascal FloatFormatNumber(FormatIdType formatToken,
                               VMBlockHandle userDefBlkHan,
                               VMFileHandle userDefFileHan,
                               FloatNum *floatNum, char *resultLocation)
{
    FFA_stackFrame frame;

    memset(&frame, 0, sizeof frame);
    if (formatToken & FORMAT_ID_PREDEF)
        FloatFormat_PreDef(formatToken, (FloatFloatToAsciiParams_Union *)
                           &frame.FFA_float.FFA_params);
    else
        FloatFormat_UserDef(formatToken, userDefBlkHan, userDefFileHan,
                            (FloatFloatToAsciiParams_Union *)
                            &frame.FFA_float.FFA_params);
    frame.FFA_float.FFA_params.formatFlags |= FFAF_FROM_ADDR;
    return FloatFloatToAscii(&frame, resultLocation, floatNum);
}
