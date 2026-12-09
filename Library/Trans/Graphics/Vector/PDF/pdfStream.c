/*
 * pdfStream.c -- the native helpers of pdf.lib (the C port of
 * pdfStream.asm): the spooler stream write, and what the kernel keeps
 * in the GState and in the font driver -- the text width, the dash
 * pairs, the script baseline, a window for a saved GState, a font's
 * outline flag, a glyph's path and the TrueType face.
 *
 * As in the asm:
 *   - a stream write fails on the carry and on a short write;
 *   - the font calls first lock and unlock the GState's font, so the
 *     kernel substitutes a missing font ID before it is read;
 *   - the script displacement is rounded as each maker's driver does
 *     (TrueType truncates, Bitstream rounds signed, Nimbus unsigned).
 */
#include <geos.h>
#include <heap.h>
#include <lmem.h>
#include <graphics.h>
#include <font.h>
#include <streamC.h>
#include <Internal/streamDr.h>
#include <geosdriver.h>
#include <Internal/gstate.h>
#include <Internal/fontDr.h>
#include <string.h>
#include "pdfStream.h"

/* PDFSTREAMWRITE: DR_STREAM_WRITE with STREAM_BLOCK */
word _pascal PDFSTREAMWRITE(PdfToken token, PdfStrategy strategy,
                            const void *data, word size)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_BLOCK;
    r.DR_bx = token;
    r.DR_cx = size;
    r.DR_dsSi = (void *) data;
    /* the stream driver can also report a short write without carry */
    if (!strategy || strategy(DR_STREAM_WRITE, &r) || r.DR_cx != size)
        return 1;
    return 0;
}

/* PDFTEXTWIDTHFIXED: GrTextWidthWBFixed, the 16.8 width in the upper 24
 * bits (GrTextWidthWWFixed is that on Port32) */
dword _pascal PDFTEXTWIDTHFIXED(GStateHandle gs, const char *textP, word count)
{
    return GrTextWidthWWFixed(gs, textP, count);
}

/* PDFGETDASH: GS_numOfDashPairs, GS_dashSkipDistance and the pairs, a
 * byte each (the kernel keeps them so) */
void _pascal PDFGETDASH(GStateHandle gs, byte *dashP)
{
    GState *g = MemLock(gs);

    dashP[0] = g->GS_numOfDashPairs;
    dashP[1] = g->GS_dashSkipDistance;
    memcpy(dashP + 2, g->GS_dashPairArray, MAX_DASH_ARRAY_PAIRS * 2);
    MemUnlock(gs);
}

/* a WBFixed as 1/256 */
static sdword WB(WBFixed v)
{
    return (sdword) v.WBF_int * 256 + v.WBF_frac;
}

/* PDFSCRIPTY: (height + heightAdjust) times the native fraction; for
 * superscript less the baseline; rounded as the maker does */
sdword _pascal PDFSCRIPTY(GStateHandle gs)
{
    GState *g = MemLock(gs);
    TextStyle style = g->GS_fontAttr.FCA_textStyle;
    FontBuf *fb = FontDrLockFont(gs);
    sdword v;
    sword i;
    byte frac;

    if (!fb) {
        MemUnlock(gs);
        return 0;
    }
    v = (sdword) GrMulWWFixed((WWFixedAsDWord)
                              ((WB(fb->FB_height) + WB(fb->FB_heightAdjust))
                               * 256),
                              (style & TS_SUBSCRIPT) ? 0x1a00 : 0x6000);
    if (!(style & TS_SUBSCRIPT))
        v -= (WB(fb->FB_baselinePos) + WB(fb->FB_baseAdjust)) * 256;
    i = (sword) (v >> 16);
    frac = (byte) (v >> 8);
    if (fb->FB_maker == FM_TRUETYPE)
        ;				/* arithmetic truncation */
    else if (fb->FB_maker == FM_BITSTREAM) {
        if (frac > 0x80 || (frac == 0x80 && i >= 0))
            i++;			/* rndwbf */
    } else if (frac >= 0x80)
        i++;				/* rnduwbf: ties upward */
    FontDrUnlockFont(gs);
    MemUnlock(gs);
    return i;
}

/* PDFATTACHWINDOW: only a saved GState without a window or a gstring */
word _pascal PDFATTACHWINDOW(GStateHandle gs, WindowHandle window)
{
    GState *g = MemLock(gs);
    word e = PDF_STATE_ERROR;

    if (!g->GS_window && !g->GS_gstring && g->GS_saveStateLink) {
        g->GS_window = window;
        e = 0;
    }
    MemUnlock(gs);
    return e;
}

/* the GState's font ID after the kernel's substitution, and its style */
static FontID EffectiveFont(GStateHandle gs, TextStyle *styleP)
{
    GState *g;
    FontID id;

    if (FontDrLockFont(gs))
        FontDrUnlockFont(gs);
    g = MemLock(gs);
    id = (FontID) g->GS_fontAttr.FCA_fontID;
    if (styleP)
        *styleP = g->GS_fontAttr.FCA_textStyle;
    MemUnlock(gs);
    return id;
}

/* PDFFONTISOUTLINE */
word _pascal PDFFONTISOUTLINE(GStateHandle gs)
{
    FontID id = EffectiveFont(gs, NULL);
    FontInfo *fi = FontDrFindFontInfo(FontDrLockInfoBlock(), id);
    word r = fi ? (fi->FI_family & FA_OUTLINE) : 0;

    FontDrUnlockInfoBlock();
    return r;
}

/* PDFGENCHAR: DR_FONT_GEN_PATH of the font's own maker (even when the
 * current font buffer is a cached bitmap), in PostScript mode; it has no
 * status result */
word _pascal PDFGENCHAR(GStateHandle gs, word character)
{
    FontID id = EffectiveFont(gs, NULL);
    FontInfo *fi = FontDrFindFontInfo(FontDrLockInfoBlock(), id);
    FontMaker maker;
    DriverRegs r;

    if (!fi || !(fi->FI_family & FA_OUTLINE)) {
        FontDrUnlockInfoBlock();
        return PDF_UNSUPPORTED;
    }
    maker = fi->FI_maker;
    FontDrUnlockInfoBlock();
    memset(&r, 0, sizeof(r));
    r.DR_bx = gs;
    r.DR_cx = FGPF_POSTSCRIPT;
    r.DR_dx = character;
    (void) GrCallFontDriverID(maker, DR_FONT_GEN_PATH, &r);
    return 0;
}

/* PDFGETTTFFACE: the TrueTypeOutlineEntry of the header (file name, size,
 * magic), the registry family, the style and the styles the face lacks */
word _pascal PDFGETTTFFACE(GStateHandle gs, PdfFontFace *faceP)
{
    TextStyle style, toDo = 0;
    FontID id = EffectiveFont(gs, &style);
    void *info = FontDrLockInfoBlock();
    FontInfo *fi = FontDrFindFontInfo(info, id);
    OutlineEntry *oe;
    word r = FALSE;

    if (fi && fi->FI_maker == FM_TRUETYPE && (fi->FI_family & FA_OUTLINE)) {
        memcpy(faceP->family, fi->FI_faceName, sizeof(faceP->family));
        oe = FontDrFindOutlineData(fi, style, ODF_HEADER, &toDo);
        faceP->style = style ^ toDo;
        faceP->synthetic = toDo & (TS_BOLD | TS_ITALIC);
        if (oe) {
            /* the TrueType header is a chunk of the info block */
            memcpy(faceP, LMemDerefHandles(MemPtrToHandle(info),
                                           (ChunkHandle) oe->OE_handle),
                   offsetof(PdfFontFace, family));
            r = TRUE;
        }
    }
    FontDrUnlockInfoBlock();
    return r;
}
