/*
 * candtpen.c -- the device part of the C and T handheld pen driver
 * (candtpen.asm), with Driver/Mouse/mouseCommon.c.  dos32 only (the
 * handheld's digitizer: ports 100h-104h, IRQ 7).
 *
 * The digitizer is read on its interrupt: status (pen near, pen down,
 * barrel switch), 12 bits of X and 12 of Y.  The pad is rotated, so the
 * digitizer's Y is the screen's X.  The raw position is scaled by the
 * factors of [mouse] in geos.ini (scaleX/scaleXfrac, scaleY/scaleYfrac,
 * offsetX, offsetY) to the 256 x 320 screen.  A position off the screen
 * goes to the hard icons: the message and object of [mouse] message,
 * handle and chunk, which an application sets after the driver is up.
 */
#include "../mouseCommon.h"

#include <ghal.h>
#include <initfile.h>

MOUSE_DRIVER_TABLE(2, 0);		/* MOUSE_NUM_BUTTONS */

static const char *const mouseNames[] = { "C and T Pen" };
static const word mouseInfo[] = { 0 };
const DriverDeviceTable DriverDevices = { 1, mouseNames, mouseInfo, 0 };

const byte mouseRates[] = { 0 };
const word mouseNumRates = 0;		/* the report rate cannot be set */

#define DIGITIZER_MAX_X		313
#define DIGITIZER_MAX_Y		414
#define SCREEN_MAX_X		255
#define SCREEN_MAX_Y		319

#define DIGITIZER_BASE		0x100
#define DIGITIZER_CLEAR		(DIGITIZER_BASE)
#define DIGITIZER_STATUS	(DIGITIZER_BASE + 1)
#define DIGITIZER_X_HI		(DIGITIZER_BASE + 2)
#define DIGITIZER_X_Y		(DIGITIZER_BASE + 3)
#define DIGITIZER_Y_LO		(DIGITIZER_BASE + 4)
#define CANDT_IRQ		7

#define PS_PEN_DOWN		0x10
#define PS_NEAR			0x20
#define PS_BARREL_SWITCH	0x40

static const char category[] = "mouse";

static ghal_irq_source *irq;
static word coordX, coordY, offsetX, offsetY;
static dword scaleX, scaleY;		/* WWFixed as 16.16 */
static word offScreenMessage;
static optr hardIconOD;
static Boolean hardIconState;

static word FetchIniData(const char *key, word def)
{
    word v = def;

    (void) InitFileReadInteger(category, key, &v);
    return v;
}

/* GazelleCalibrate: the scale factors and offsets of geos.ini */
static void Calibrate(void)
{
    scaleX = ((dword) FetchIniData("scaleX", 7) << 16) |
	FetchIniData("scaleXfrac", 8192);
    scaleY = ((dword) FetchIniData("scaleY", 7) << 16) |
	FetchIniData("scaleYfrac", 26214);
    offsetX = FetchIniData("offsetX", 0x2a0);
    offsetY = FetchIniData("offsetY", 0x2f0);
}

/* one axis: translate, scale down (GrUDivWWFixed), turn around */
static word Correct(word raw, word offset, dword scale, word max)
{
    sword d = (sword) (raw - offset);
    dword q;

    if (d < 0)
	d = 0;
    q = ((dword) (word) d << 16) / scale;
    return q > max ? 0 : (word) (max - q);
}

/* GazelleCorrectCoords: the pad is rotated, x and y are switched */
static void CorrectCoords(word *cx, word *dx)
{
    word x = Correct(coordY, offsetX, scaleX, DIGITIZER_MAX_X);
    word y = Correct(coordX, offsetY, scaleY, DIGITIZER_MAX_Y);

    *cx = x;
    *dx = y;
}

static void MouseDevHandler(void *ctx)
{
    byte st, hi, mid, bh;
    word cx, dx;

    (void) ctx;
    st = ghal_io_in8(DIGITIZER_STATUS);
    if (st & PS_NEAR) {
	bh = MOUSE_BUTTONS_UP;
	if (st & PS_PEN_DOWN)
	    bh &= (byte) ~MOUSE_B0;
	if (st & PS_BARREL_SWITCH)
	    bh &= (byte) ~MOUSE_B2;
	hi = ghal_io_in8(DIGITIZER_X_HI);
	mid = ghal_io_in8(DIGITIZER_X_Y);
	coordX = (word) (((hi << 8) | mid) >> 4);
	coordY = (word) (((mid & 0x0f) << 8) | ghal_io_in8(DIGITIZER_Y_LO));
	CorrectCoords(&cx, &dx);
	if (cx <= SCREEN_MAX_X && dx <= SCREEN_MAX_Y) {
	    MouseSendEvents(bh, (sword) cx, (sword) dx, TRUE);
	} else {
	    if (!hardIconState) {
		/* the hard icon object is told by an application, later */
		offScreenMessage = FetchIniData("message", 0);
		if (offScreenMessage) {
		    word h = FetchIniData("handle", 0);
		    word c = FetchIniData("chunk", 0);

		    hardIconOD = ConstructOptr(h, c);
		    hardIconState = TRUE;
		}
	    }
	    if (hardIconState) {
		IMParams p;

		/* MSG_META_PTR: the buttons in bp, as the asm (bh 0ffh) */
		p.IMP_cx = cx;
		p.IMP_dx = dx;
		p.IMP_bp = (word) (0xf0 | bh);
		p.IMP_si = 0;
		CObjMessageP(MF_FORCE_QUEUE, hardIconOD, offScreenMessage,
			     &p, sizeof(p), NULL, 0);
	    }
	}
    }
    (void) ghal_io_in8(DIGITIZER_CLEAR);	/* resets the digitizer */
}

/* DR_INIT: the digitizer is taken by DRE_SET_DEVICE */
Boolean MouseDevInit(void)
{
    return FALSE;
}

static Boolean DigitizerOn(void)
{
    byte m;

    if (!irq && ghal_irq_attach(GHAL_IRQ_HW(CANDT_IRQ), MouseDevHandler,
				NULL, &irq) != GHAL_OK) {
	irq = NULL;
	return TRUE;
    }
    m = ghal_io_in8(0x21);
    ghal_io_out8(0x21, (byte) (m & 0x7f));	/* IRQ 7 on */
    Calibrate();
    hardIconState = FALSE;
    InitFileWriteInteger(category, "message", 0);
    (void) ghal_io_in8(DIGITIZER_CLEAR);
    return FALSE;
}

Boolean MouseDevExit(void)
{
    if (irq) {
	ghal_irq_detach(irq);
	irq = NULL;
    }
    return FALSE;
}

word MouseTestDevice(DriverRegs *r)
{
    (void) r;
    return DP_PRESENT;
}

Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    return DigitizerOn();
}
