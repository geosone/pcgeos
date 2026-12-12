/*
 * vidcomChars.c -- DR_VID_PUTSTRING (after vidcomChars.asm: VidPutString,
 * PutStringLow, KernChar).  VidBuildChar is in vidcomFont.c.
 *
 * Each character's picture (CharData: rows of bits, MSB first) is drawn
 * at the pen plus its offsets in the text attributes, a run of set bits
 * at a time; the pen moves by the character's width, the space padding
 * (TM_PAD_SPACES) and the kerning (TM_TRACK_KERN, TM_PAIR_KERN: the
 * track kerning and the pair's value, a width only when it stays
 * positive), in 1/256 pixel.  A character outside the font, or not in
 * it, is the default character.
 *
 * A character the font driver has not built yet (CHAR_NOT_BUILT) is
 * built first (VidBuildChar: DR_FONT_GEN_CHAR of the font's maker); the
 * font block may move, the new address goes back in VPS_font.
 *
 * With TM_DRAW_CONTROL_CHARS a character up to C_SPACE is drawn as its
 * sign (PSL_doCtrlCharMap): a space as C_CNTR_DOT, a carriage return as
 * C_PARAGRAPH, a tab as C_LOGICAL_NOT, a column break as C_DBLDAGGER, a
 * section break as C_SECTION.  The pen still moves by the width of the
 * character itself (PSL_doCtrlCharAdjustment).
 *
 * A large character is a region (FBF_IS_REGION, CharLowRegion): its
 * RegionCharData's region drawn at the pen, rounded to the pixel, plus
 * the character's offsets, through the window's mask (as VidDrawRegion
 * does); a region whose bounds start with EOREGREC is empty.
 *
 * Not yet: CHAR_NOT_LOADED (the default character instead), greyscale
 * characters (FBF_IS_GREY), rotated text (GS_complexOpcode),
 * GS_textDrawOffset.
 */
#include "vidcom.h"
#include <Internal/fontDr.h>
#include <char.h>

static CharTableEntry *Entry(const FontBuf *fb, byte ch)
{
    CharTableEntry *cte = FB_CHAR_TABLE(fb);

    if (ch < fb->FB_firstChar || ch > fb->FB_lastChar ||
	cte[ch - fb->FB_firstChar].CTE_dataOffset <= CHAR_MISSING)
	ch = fb->FB_defaultChar;
    return &cte[ch - fb->FB_firstChar];
}

/* PSL_doCtrlCharMap: the sign drawn for a control character */
static byte CtrlCharMap(byte ch)
{
    switch (ch) {
    case C_SPACE:
	return C_CNTR_DOT;
    case C_CR:
	return C_PARAGRAPH;
    case C_TAB:
	return C_LOGICAL_NOT;
    case C_CTRL_L:			/* C_COLUMN_BREAK */
	return C_DBLDAGGER;
    case C_CTRL_K:			/* C_SECTION_BREAK */
	return C_SECTION;
    default:
	return ch;
    }
}

/* the font with ch built (CHAR_NOT_BUILT) */
static const FontBuf *Built(GState *gs, VidPutStringArgs *a,
			    const FontBuf *fb, byte ch)
{
    if (ch >= fb->FB_firstChar && ch <= fb->FB_lastChar &&
	FB_CHAR_TABLE(fb)[ch - fb->FB_firstChar].CTE_dataOffset ==
	CHAR_NOT_BUILT) {
	fb = VidBuildChar(gs, fb, ch);
	a->VPS_font = (FontBuf *) fb;
    }
    return fb;
}

/* KernChar: the pair's value (BBFixed) in 1/256 */
static sdword PairKern(const FontBuf *fb, byte prev, byte ch)
{
    const KernPair *kp = (const KernPair *) ((const byte *) fb +
					     fb->FB_kernPairPtr);
    const byte *kv = (const byte *) fb + fb->FB_kernValuePtr;
    word i;

    for (i = 0; i < fb->FB_kernCount; i++)
	if (kp[i].KP_char1 == ch && kp[i].KP_char2 == prev)
	    return ((sdword) (sbyte) kv[2 * i + 1] << 8) + kv[2 * i];
    return 0;
}

typedef struct {
    Window		*w;
    const VidDrawState	*ds;
} RegionCharCtx;

static void FillRegionChar(sword l, sword t, sword r, sword b, void *ctx)
{
    RegionCharCtx *c = ctx;

    VidFillClipped(c->w, l, t, r, b, c->ds);
}

/* CharLowRegion: a region character with the pen at x, y (1/256) */
static void DrawRegionChar(Window *w, const FontBuf *fb,
			   const CharTableEntry *cte, sdword x, sdword y,
			   const VidDrawState *ds)
{
    const RegionCharData *rcd;
    RegionCharCtx c;
    sword px = (sword) (x >> 8), py = (sword) (y >> 8);

    if (cte->CTE_dataOffset <= CHAR_MISSING ||
	(cte->CTE_flags & CTF_NO_DATA))
	return;
    rcd = (const RegionCharData *) ((const byte *) fb + cte->CTE_dataOffset);
    if ((word) rcd->RCD_bounds.R_left == EOREGREC)
	return;				/* (nullRegion) */
    if ((x & 0xff) >= 0x80)
	px++;
    if ((y & 0xff) >= 0x80)
	py++;
    c.w = w;
    c.ds = ds;
    VidRegionWalk((const word *) &rcd->RCD_bounds, NULL,
		  (sword) (px + rcd->RCD_xoff), (sword) (py + rcd->RCD_yoff),
		  FillRegionChar, &c);
}

/* a character's picture with its top left at x, y */
static void DrawChar(Window *w, const FontBuf *fb, const CharTableEntry *cte,
		     sword x, sword y, const VidDrawState *ds)
{
    const CharData *cd;
    word row, bpr;

    if (cte->CTE_dataOffset <= CHAR_MISSING ||
	(cte->CTE_flags & CTF_NO_DATA))
	return;
    cd = (const CharData *) ((const byte *) fb + cte->CTE_dataOffset);
    bpr = (word) ((cd->CD_pictureWidth + 7) >> 3);
    x = (sword) (x + cd->CD_xoff);
    y = (sword) (y + cd->CD_yoff);
    for (row = 0; row < cd->CD_numRows; row++) {
	const byte *bits = cd->CD_data + row * bpr;
	word i = 0;
	while (i < cd->CD_pictureWidth) {
	    word start;
	    while (i < cd->CD_pictureWidth &&
		   !(bits[i >> 3] & (0x80 >> (i & 7))))
		i++;
	    if (i == cd->CD_pictureWidth)
		break;
	    start = i;
	    while (i < cd->CD_pictureWidth &&
		   (bits[i >> 3] & (0x80 >> (i & 7))))
		i++;
	    VidFillClipped(w, (sword) (x + start), (sword) (y + row),
			   (sword) (x + i - 1), (sword) (y + row), ds);
	}
    }
}

void VidPutString(DriverRegs *r)
{
    GState *gs = r->DR_dsSi;
    Window *w = r->DR_esDi;
    VidPutStringArgs *a = r->DR_bpPtr;
    const FontBuf *fb;
    const char *s;
    sdword x, y;
    word n;
    byte prev = 0;
    CharTableFlags pf = 0;
    VidDrawState ds;

    if (!gs || !w || !a || !a->VPS_font)
	return;
    fb = a->VPS_font;
    x = ((sdword) (sword) (word) r->DR_ax << 8) | (byte) r->DR_dx;
    y = ((sdword) (sword) (word) r->DR_bx << 8) | (byte) (r->DR_dx >> 8);
    VidSetupDraw(gs, &gs->GS_textAttr, w, &ds);
    VidDevCondHidePtr(w->W_maskRect.R_left, w->W_maskRect.R_top,
		      w->W_maskRect.R_right, w->W_maskRect.R_bottom);
    for (s = a->VPS_string, n = a->VPS_numChars; n && *s; n--, s++) {
	byte ch = (byte) *s, orig;
	const CharTableEntry *cte;
	sdword adv;

	if (ch == C_OPTHYPHEN) {	/* drawn only as the last one */
	    if (!(gs->GS_textMode & TM_DRAW_OPTIONAL_HYPHENS) ||
		(n != 1 && s[1]))
		continue;
	    ch = C_HYPHEN;
	}
	orig = ch;
	if ((gs->GS_textMode & TM_DRAW_CONTROL_CHARS) && ch <= C_SPACE)
	    ch = CtrlCharMap(ch);
	fb = Built(gs, a, fb, orig);
	fb = Built(gs, a, fb, ch);
	/* the pen moves by the character's own width */
	cte = Entry(fb, orig);
	adv = ((sdword) cte->CTE_width.WBF_int << 8) +
	      cte->CTE_width.WBF_frac;
	cte = Entry(fb, ch);
	if (gs->GS_textMode & (TM_TRACK_KERN | TM_PAIR_KERN)) {
	    sdword k = ((sdword) gs->GS_trackKernValue.BBF_int << 8) +
		       gs->GS_trackKernValue.BBF_frac;
	    if ((pf & CTF_IS_FIRST_KERN) &&
		(cte->CTE_flags & CTF_IS_SECOND_KERN))
		k += PairKern(fb, prev, ch);
	    if (adv + k >= 0)
		adv += k;
	    else
		adv = 0;
	    pf = cte->CTE_flags;
	}
	if (fb->FB_flags & FBF_IS_REGION)
	    DrawRegionChar(w, fb, cte, x, y, &ds);
	else
	    DrawChar(w, fb, cte, (sword) (x >> 8), (sword) (y >> 8), &ds);
	if (orig == C_SPACE && (gs->GS_textMode & TM_PAD_SPACES))
	    adv += ((sdword) gs->GS_textSpacePad.WBF_int << 8) +
		   gs->GS_textSpacePad.WBF_frac;
	x += adv;
	prev = ch;
    }
    VidDevCondShowPtr();
    a->VPS_string = s;
    r->DR_ax = (word) (x >> 8);
    r->DR_bx = (word) (y >> 8);
    r->DR_dx = (word) (((y & 0xff) << 8) | (x & 0xff));
}
