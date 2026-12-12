/*
 * dumbcomUtils.c -- after dumbcomUtils.asm (SetDither, ShiftPattern)
 * and SetResetColor of vidcomUtils.asm for the monochrome drivers; with
 * the way to the video memory (the asm's CalcScanLine and NextScan of
 * the drivers' Macro.def files).
 *
 * As in the asm: a color is GrMapColorToGrey's pattern of it (the
 * kernel's grey levels) XOR resetColor, its bytes turned right by the
 * window's pattern position x and its lines moved down by y.
 * resetColor is 1s for a white background, 0s with CMM_ON_BLACK; an
 * inverse device (the invertImage patch of the asm) has it the other
 * way round.  setColor is the inverse of resetColor.
 */
#include "dumbcom.h"

DumbScreen dumbScreen;
Boolean dumbOpen;
byte dumbShadow[DUMB_MAX_BPL * DUMB_MAX_HEIGHT];
static byte *dumbMem;			/* the video memory */
static dword dumbMemSize;

Boolean DumbOpen(const DumbScreen *s)
{
    void *p;
    dword size;

    if (s->DS_bpl > DUMB_MAX_BPL || s->DS_height > DUMB_MAX_HEIGHT ||
	!s->DS_banks)
	return TRUE;
    if (s->DS_banks == 1)
	size = (dword) s->DS_bpl * (dword) s->DS_height;
    else
	size = (dword) s->DS_bankOffset * s->DS_banks;
    if (dumbMem && size != dumbMemSize)
	DumbClose();
    if (!dumbMem) {
	if (ghal_phys_map(s->DS_buffer, size, &p) != GHAL_OK)
	    return TRUE;
	dumbMem = p;
	dumbMemSize = size;
    }
    dumbScreen = *s;
    /* the mode set cleared the screen: 0s everywhere */
    memset(dumbShadow, 0, sizeof(dumbShadow));
    dumbOpen = TRUE;
    vidDevPalette = DumbPalette;
    DumbPtrReset();
    return FALSE;
}

void DumbClose(void)
{
    if (dumbMem)
	ghal_phys_unmap(dumbMem, dumbMemSize);
    dumbMem = NULL;
    dumbOpen = FALSE;
}

/* CalcScanLine: the line's bank, its place in the bank */
static volatile byte *ScanLine(sword y)
{
    word b = dumbScreen.DS_banks;

    return dumbMem + (dword) (y % b) * dumbScreen.DS_bankOffset +
	   (dword) (y / b) * dumbScreen.DS_bpl;
}

void DumbWriteRaw(sword y, word bx0, word bx1, const byte *b)
{
    volatile byte *line;
    word bx;

    if (!dumbOpen || y < 0 || y >= dumbScreen.DS_height || bx0 > bx1 ||
	bx0 >= dumbScreen.DS_bpl)
	return;
    if (bx1 >= dumbScreen.DS_bpl)
	bx1 = (word) (dumbScreen.DS_bpl - 1);
    line = ScanLine(y);
    for (bx = bx0; bx <= bx1; bx++)
	line[bx] = *b++;
}

void DumbWriteBytes(sword y, word bx0, word bx1)
{
    if (y >= 0 && y < DUMB_MAX_HEIGHT && bx0 < DUMB_MAX_BPL)
	DumbWriteRaw(y, bx0, bx1, DumbShadowAt(bx0, y));
}

/* SetResetColor (vidcomUtils.asm) */
static void SetResetColor(byte mapMode, DumbPattern *p)
{
    Boolean onBlack = (mapMode & CMM_ON_BLACK) != 0;

    if (dumbScreen.DS_inverse)
	onBlack = !onBlack;
    p->DP_reset = onBlack ? 0 : 0xff;
    p->DP_set = (byte) ~p->DP_reset;
}

/* GrMapColorToGrey XOR resetColor, then ShiftPattern */
static void Pattern(const CommonAttr *ca, word pattPos, DumbPattern *p)
{
    const byte *g;
    byte m[8], rx = (byte) (pattPos & 7), ry = (byte) ((pattPos >> 8) & 7);
    word i;

    SetResetColor((byte) ca->CA_mapMode, p);
    g = GrMapColorToGrey(ca);
    for (i = 0; i < 8; i++)
	m[i] = (byte) (g[i] ^ p->DP_reset);
    /* each byte turned right by x, line i to line i + y */
    for (i = 0; i < 8; i++)
	p->DP_pattern[(i + ry) & 7] =
	    (byte) (rx ? (m[i] >> rx) | (m[i] << (8 - rx)) : m[i]);
}

void DumbSetDither(const VidDrawState *ds, DumbPattern *p)
{
    CommonAttr ca;

    memset(&ca, 0, sizeof(ca));
    ca.CA_colorRGB.RGB_red = (byte) (ds->VDS_color >> 16);
    ca.CA_colorRGB.RGB_green = (byte) (ds->VDS_color >> 8);
    ca.CA_colorRGB.RGB_blue = (byte) ds->VDS_color;
    if (ds->VDS_index == VID_NO_INDEX) {
	/* no attributes (vidcom's own states): the RGB's grey */
	ca.CA_mapMode = CMM_MAP_TYPE;
    } else {
	ca.CA_colorIndex = (byte) ds->VDS_index;
	ca.CA_mapMode = ds->VDS_map;
    }
    Pattern(&ca, ds->VDS_index == VID_NO_INDEX ? 0 : ds->VDS_pattPos, p);
}

void DumbSetDitherRGB(dword rgb, DumbPattern *p)
{
    CommonAttr ca;

    memset(&ca, 0, sizeof(ca));
    ca.CA_colorRGB.RGB_red = (byte) (rgb >> 16);
    ca.CA_colorRGB.RGB_green = (byte) (rgb >> 8);
    ca.CA_colorRGB.RGB_blue = (byte) rgb;
    ca.CA_mapMode = CMM_MAP_TYPE;
    Pattern(&ca, 0, p);
}

/* ModeRoutines of dumbcomOutput.asm on a byte: m the bits to draw
 * (the draw mask and the span), pat the pattern's */
byte DumbMix(byte d, byte m, byte pat, const DumbPattern *p, MixMode mix)
{
    switch (mix) {
    case MM_CLEAR:	return (byte) ((d & ~m) | (m & p->DP_reset));
    case MM_COPY:	return (byte) ((d & ~m) | (m & pat));
    case MM_NOP:	return d;
    case MM_AND:	return (byte) (d & ((m & pat) | ~m));
    case MM_INVERT:	return (byte) (d ^ m);
    case MM_XOR:
	if (dumbScreen.DS_inverse)
	    pat = (byte) ~pat;
	return (byte) (d ^ (m & pat));
    case MM_SET:	return (byte) ((d & ~m) | (m & p->DP_set));
    case MM_OR:		return (byte) (d | (m & pat));
    default:		return (byte) ((d & ~m) | (m & pat));
    }
}

/*
 * The parts of vidcomInfo.asm the device part keeps, the same for all
 * the monochrome drivers: the video mode before GEOS (VidInit asked
 * the loader; the C kernel does not know it, so the BIOS is asked) and
 * VidExit giving it back; a cleanup function gives it back when GEOS
 * ends without DR_EXIT (a fatal error, a fault).  The device tests, the
 * mode sets and the screen on/off are the drivers' (xxxAdmin.c).
 */
static byte prevVideoMode = 3;

void DumbBios(ghal_dos_regs *r)
{
    ghal_dos_int(VIDEO_BIOS, r);
}

void DumbSetVMode(byte mode)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = (SET_VMODE << 8) | mode;
    DumbBios(&r);
}

static void DumbRestoreAtEnd(void *ctx)
{
    (void) ctx;
    DumbSetVMode(prevVideoMode);
}

Boolean VidDevInit(void)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = GET_VMODE << 8;
    if (ghal_dos_int(VIDEO_BIOS, &r) == GHAL_OK)
	prevVideoMode = (byte) (r.eax & 0x7f);
    return FALSE;
}

VideoDriverInfo *VidDevInfo(DriverRegs *r)
{
    (void) r;
    return &DriverTable;
}

void VidDevBegin(DriverRegs *r)
{
    (void) r;
}

/* the drawing goes straight to the video memory */
void VidDevUpdate(void)
{
}

void VidDevExit(void)
{
    if (!dumbOpen)
	return;
    ghal_cleanup_remove(DumbRestoreAtEnd, NULL);
    DumbClose();
    DumbSetVMode(prevVideoMode);
}

/* after the mode set: the screen, and the way back to text mode */
Boolean DumbStart(const DumbScreen *s)
{
    Boolean was = dumbOpen;

    if (DumbOpen(s))
	return TRUE;
    if (!was)
	(void) ghal_cleanup_add(DumbRestoreAtEnd, NULL);
    return FALSE;
}

/* EnumerateDevice: the passed name against the start of each name */
word DumbEnumerate(const char *const *names, word n, const char *name)
{
    word i;
    const char *a, *b;

    if (!name)
	return 0xffff;
    for (i = 0; i < n; i++) {
	for (a = name, b = names[i]; *a && *a == *b; a++, b++)
	    ;
	if (!*a)
	    return i;
    }
    return 0xffff;
}

/* VidScreenOff / VidScreenOn's count: TRUE when the device must be
 * switched */
Boolean DumbScreenCount(Boolean on)
{
    static sbyte videoEnabled = 1;

    if (on) {
	if (++videoEnabled > 1)
	    return FALSE;
	videoEnabled = 1;
	return TRUE;
    }
    if (--videoEnabled < 0) {
	videoEnabled = 0;
	return FALSE;
    }
    return videoEnabled == 0;
}
