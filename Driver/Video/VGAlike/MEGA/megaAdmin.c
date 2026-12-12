/*
 * megaAdmin.c -- after megaAdmin.asm (VidScreenOff, VidScreenOn,
 * VidTestMEGA, VidSetMEGA, VidSetMEGAInverse) and the routine tables of
 * megaTables.asm.
 *
 * As in the asm: the EGA is there when the BIOS's EGA information
 * (int 10h, 12h, bl 10h) tells 256K of memory (bl 3); the mode is BIOS
 * mode 0Fh with the drawing going to plane 0 only (the sequencer's map
 * mask), the inverse device draws black as 1s (the pointer it leaves as
 * vgacomPointer.asm drew it: DS_ptrPlain); the screen goes off with
 * all the palette registers 0 and on with them back.  The BIOS calls go
 * through ghal_dos_int (the palette through a DOS buffer), the ports
 * through ghal_io.
 *
 * A difference: the asm loaded the 17 palette registers from
 * dumbcomPalette.asm's currentPalette (the RGB of white and black and
 * what followed it in memory), which made 0s and 1s alike; here they
 * are the BIOS's own of mode 0Fh (0 black, 1 video on), which the mode
 * set leaves, and the screen comes on with them.  The asm's
 * VidSetMEGAInverse patched SetResetColor for good; here each device
 * set takes its own (DS_inverse).
 */
#include "mega.h"

/* megaConstant.def / vgacomConstant.def / vidcomConstant.def */
#define GR02_6435	0x0f		/* 640x350 mono graphics */
#define SET_PALREGS	0x1002
#define GET_CONFIG	0x12
#define GR_SEQUENCER	0x3c4
#define MAP_MASK_0	0x0102		/* plane 0 only */
#define PALETTE_SIZE	17		/* EGAPalette */

/* the BIOS's palette registers of mode 0Fh, and the overscan */
static const byte modePalette[PALETTE_SIZE] = {
    0x00, 0x08, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00,
    0x00, 0x08, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00
};
static ghal_dos_mem palBuf;

/* SET_PALREGS from a DOS buffer */
static void SetPalRegs(const byte *pal)
{
    ghal_dos_regs r;

    if (!palBuf.ptr && ghal_dos_mem_alloc(PALETTE_SIZE, 0, &palBuf) !=
	GHAL_OK)
	return;
    if (!palBuf.ptr)
	return;
    memcpy(palBuf.ptr, pal, PALETTE_SIZE);
    memset(&r, 0, sizeof(r));
    r.eax = SET_PALREGS;
    r.es = palBuf.segment;
    r.edx = 0;
    DumbBios(&r);
}

/* VidTestMEGA: the EGA's information, 256K */
static word VidTestMEGA(void)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = GET_CONFIG << 8;
    r.ebx = 0x10;			/* return EGA info */
    DumbBios(&r);
    if ((byte) r.ebx == 0x10 || (byte) r.ebx != 3)
	return DP_NOT_PRESENT;
    return DP_PRESENT;
}

word VidDevTest(const char *name)
{
    if (DumbEnumerate(megaDeviceNames, megaNumDevices, name) == 0xffff)
	return DP_INVALID_DEVICE;
    return VidTestMEGA();
}

Boolean VidDevSet(const char *name)
{
    static word curDevice = 0xffff;
    DumbScreen s = { 640, 350, 80, 0xa0000UL, 1, 0, FALSE, TRUE };
    word d = DumbEnumerate(megaDeviceNames, megaNumDevices, name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    DumbSetVMode(GR02_6435);		/* VidSetMEGA */
    ghal_io_out16(GR_SEQUENCER, MAP_MASK_0);
    s.DS_inverse = d == VD_MEGA_INVERSE;
    if (DumbStart(&s))
	return TRUE;
    curDevice = d;
    return FALSE;
}

/* VidScreenOff / VidScreenOn: counted, through the palette registers */
void VidDevScreen(Boolean on)
{
    static const byte off[PALETTE_SIZE];

    if (DumbScreenCount(on))
	SetPalRegs(on ? modePalette : off);
}
