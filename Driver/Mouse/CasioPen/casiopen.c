/*
 * casiopen.c -- the device part of the Casio Zoomer pen driver
 * (casiopen.asm), with Driver/Mouse/mouseCommon.c.  dos32 only (the
 * Zoomer's BIOS).
 *
 * The pen is the Zoomer BIOS's: int 15h, ah = 70h, al = the function.
 * The BIOS scans the pen and calls the driver's handler (a far routine;
 * a GHAL real-mode callback here) with the pen's status, the position
 * adjusted by the BIOS's calibration in cx/dx and the raw one in si/di,
 * and the handler answers whether to go on scanning.  A position below
 * the 320 lines of the screen is a hard icon of the Zoomer: its release
 * is told to the input process as a notification (the table below).
 *
 * Not ported: MOUSE_PTR_FLAGS, RECORD_PEN_EVENTS.  The calibration of geos.ini
 * ([mouse] calibration) is given to the BIOS at DRE_SET_DEVICE.
 */
#include "../mouseCommon.h"

#include <ghal.h>
#include <initfile.h>
#include <geoworks.h>
#include <Internal/im.h>
#include <string.h>

MOUSE_DRIVER_TABLE(1, 0);		/* MOUSE_NUM_BUTTONS, no flags */

static const char *const mouseNames[] = { "Zoomer Pen" };
static const word mouseInfo[] = { MEI_CALIBRATE };
const DriverDeviceTable DriverDevices = { 1, mouseNames, mouseInfo, 0 };

const byte mouseRates[] = { 0 };
const word mouseNumRates = 0;

#define CASIO_DISPLAY_Y		320
#define CASIO_INTERRUPT		0x15
#define CASIO_FUNCTION		0x70

#define CPF_READ_PEN_STATUS	0x02
#define CPF_CALIBRATION_POINTS	0x04	/* get */
#define CPF_PEN_MODE		0x01	/* get/set: bh PEN_GET/SET */
#define CPF_PEN_HANDLER		0x03	/* get/set: bh PEN_GET/SET */
#define CPF_CALIBRATION_RESULTS	0x05	/* bh CPC_SET_CALIBRATION */
#define PEN_GET			0x00
#define PEN_SET			0x01
#define PEN_MODE_DISABLE	0x00
#define PEN_MODE_ENABLE		0x01
#define CPC_SET_CALIBRATION	0x01

#define CPS_PEN_ON		0x01
#define CPS_PEN_OFF		0x02
#define CPS_RESERVED		0x03
#define CPR_CONTINUE		0x00
#define CPR_DISCONTINUE		0x01

/* KMSG_META_NOTIFY (Library/Kernel/kernelC.h), the root class's message */
#define CASIO_MSG_META_NOTIFY	35

typedef struct {
    sword leftEdge;			/* of the icon (inclusive) */
    word  type;				/* GeoWorksNotificationType */
    word  data;				/* HardIconBarFunction, app index */
} HardIcon;

static const HardIcon hardIconTable[] = {
    { (sword) 0x8000, GWNT_HARD_ICON_BAR_FUNCTION, HIBF_TOGGLE_EXPRESS_MENU },
    { 24,  GWNT_STARTUP_INDEXED_APP, 0 },
    { 50,  GWNT_STARTUP_INDEXED_APP, 1 },
    { 76,  GWNT_STARTUP_INDEXED_APP, 2 },
    { 102, GWNT_STARTUP_INDEXED_APP, 3 },
    { 128, GWNT_STARTUP_INDEXED_APP, 4 },
    { 154, GWNT_STARTUP_INDEXED_APP, 5 },
    { 180, GWNT_HARD_ICON_BAR_FUNCTION, HIBF_TOGGLE_MENU_BAR },
    { 206, GWNT_HARD_ICON_BAR_FUNCTION, HIBF_DISPLAY_FLOATING_KEYBOARD },
    { 232, GWNT_HARD_ICON_BAR_FUNCTION, HIBF_DISPLAY_HELP }
};

static uint16_t cbSeg, cbOff;		/* the pen handler */
static uint16_t oldSeg, oldOff;		/* the BIOS's own */
static Boolean on;
static Boolean hardIconDown;
static word lastPosAdj[2], lastPosRaw[2];	/* of the last pen up */
static volatile int inHandler;

/* CallCasio: ah = 70h, al = function; the registers as the BIOS leaves
 * them; TRUE if the BIOS is not there */
static Boolean CallCasio(byte function, ghal_dos_regs *r)
{
    r->eax = (word) ((CASIO_FUNCTION << 8) | function);
    return ghal_dos_int(CASIO_INTERRUPT, r) != GHAL_OK;
}

static void SetAl(ghal_dos_regs *r, byte al)
{
    r->eax = (r->eax & ~0xffu) | al;
}

/*
 * MouseDevHandler: the BIOS's call.  al the status, (cx, dx) the adjusted
 * position; al out: continue the scan or not.  (The raw position in
 * si/di only went to the debugging history.)
 */
static void MouseDevHandler(ghal_dos_regs *r, void *ctx)
{
    byte al = (byte) (r->eax & CPS_RESERVED);
    sword cx = (sword) (word) r->ecx, dx = (sword) (word) r->edx;
    byte bh;

    (void) ctx;
    if (inHandler) {
	SetAl(r, CPR_CONTINUE);
	return;
    }
    inHandler = 1;
    if (al == CPS_RESERVED)
	goto discontinue;
    if (dx > CASIO_DISPLAY_Y &&
	(al == CPS_PEN_ON || hardIconDown)) {
	int i;

	/* a hard icon: only its release counts */
	hardIconDown = TRUE;
	if (al != CPS_PEN_OFF)
	    goto done;
	hardIconDown = FALSE;
	for (i = (int) (sizeof(hardIconTable) / sizeof(hardIconTable[0])) - 1;
	     i > 0 && cx < hardIconTable[i].leftEdge; i--)
	    ;
	MouseSendToOutput(CASIO_MSG_META_NOTIFY, MANUFACTURER_ID_GEOWORKS,
			  hardIconTable[i].type, hardIconTable[i].data);
	goto discontinue;
    }
    if (!hardIconDown) {		/* a screen event */
	if (al == CPS_PEN_OFF) {
	    bh = MOUSE_BUTTONS_UP;
	    lastPosAdj[0] = (word) cx;
	    lastPosAdj[1] = (word) dx;
	    lastPosRaw[0] = (word) r->esi;
	    lastPosRaw[1] = (word) r->edi;
	} else {
	    bh = (byte) ~MOUSE_B0;	/* B0 down, the others up */
	}
	MouseSendEvents(bh, cx, dx, TRUE);
    }
done:
    if (al != CPS_PEN_OFF) {
	SetAl(r, CPR_CONTINUE);
	inHandler = 0;
	return;
    }
discontinue:
    hardIconDown = FALSE;
    SetAl(r, CPR_DISCONTINUE);
    inHandler = 0;
}

/* ReadCalibrationDataFromIni: [mouse] calibration, 4 points of 4 bytes,
 * to the BIOS */
static void ReadCalibration(void)
{
    char buf[100];
    word size = 0;
    ghal_dos_mem m;
    ghal_dos_regs r;

    if (InitFileReadDataBuffer("mouse", "calibration", buf, sizeof(buf),
			       &size) || size >> 2 != 4)
	return;
    if (ghal_dos_mem_alloc(size, 0, &m) != GHAL_OK)
	return;
    memcpy(m.ptr, buf, size);
    memset(&r, 0, sizeof(r));
    r.ebx = CPC_SET_CALIBRATION << 8;
    r.edx = m.segment;
    r.ecx = 0;				/* dx:cx the buffer */
    (void) CallCasio(CPF_CALIBRATION_RESULTS, &r);
    ghal_dos_mem_free(&m);
}

static void SetPenMode(byte mode)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.ebx = (PEN_SET << 8) | mode;
    (void) CallCasio(CPF_PEN_MODE, &r);
}

/* DR_INIT: the pen is taken by DRE_SET_DEVICE */
Boolean MouseDevInit(void)
{
    return FALSE;
}

/* MouseDevInit of the asm */
static Boolean PenOn(void)
{
    ghal_dos_regs r;

    if (on)
	return FALSE;
    if (ghal_dos_callback_alloc(MouseDevHandler, NULL, &cbSeg, &cbOff) !=
	GHAL_OK)
	return TRUE;
    ReadCalibration();
    SetPenMode(PEN_MODE_DISABLE);
    memset(&r, 0, sizeof(r));
    r.ebx = PEN_GET << 8;
    (void) CallCasio(CPF_PEN_HANDLER, &r);
    oldSeg = (uint16_t) r.edx;
    oldOff = (uint16_t) r.ecx;
    memset(&r, 0, sizeof(r));
    r.ebx = PEN_SET << 8;
    r.edx = cbSeg;
    r.ecx = cbOff;
    (void) CallCasio(CPF_PEN_HANDLER, &r);
    SetPenMode(PEN_MODE_ENABLE);
    on = TRUE;
    MouseSendEvents(MOUSE_BUTTONS_UP, 256 / 2, CASIO_DISPLAY_Y / 2, TRUE);
    return FALSE;
}

Boolean MouseDevExit(void)
{
    ghal_dos_regs r;

    if (on) {
	SetPenMode(PEN_MODE_DISABLE);
	memset(&r, 0, sizeof(r));
	r.ebx = PEN_SET << 8;
	r.edx = oldSeg;
	r.ecx = oldOff;
	(void) CallCasio(CPF_PEN_HANDLER, &r);
	ghal_dos_callback_free(cbSeg, cbOff);
	on = FALSE;
    }
    return FALSE;
}

/* DR_MOUSE_GET_CALIBRATION_POINTS: the BIOS fills 4 points */
word MouseGetCalibrationPoints(void *buf)
{
    ghal_dos_mem m;
    ghal_dos_regs r;

    if (ghal_dos_mem_alloc(16, 0, &m) != GHAL_OK)
	return 0;
    memset(&r, 0, sizeof(r));
    r.edx = m.segment;			/* dx:cx the buffer */
    (void) CallCasio(CPF_CALIBRATION_POINTS, &r);
    memcpy(buf, m.ptr, 16);
    ghal_dos_mem_free(&m);
    return 4;
}

/* DR_MOUSE_SET_CALIBRATION_POINTS: to the BIOS, and to geos.ini */
void MouseSetCalibrationPoints(const void *buf, word count)
{
    ghal_dos_mem m;
    ghal_dos_regs r;

    if (count > 4 || ghal_dos_mem_alloc(16, 0, &m) != GHAL_OK)
	return;
    memcpy(m.ptr, buf, count * 4u);
    memset(&r, 0, sizeof(r));
    r.ebx = CPC_SET_CALIBRATION << 8;
    r.edx = m.segment;
    (void) CallCasio(CPF_CALIBRATION_RESULTS, &r);
    ghal_dos_mem_free(&m);
    InitFileWriteData("mouse", "calibration", buf, (word) (count * 4u));
}

/* DR_MOUSE_GET_RAW_COORDINATE: the pen now (ax, bx raw; cx, dx adjusted),
 * or where it was last up */
Boolean MouseGetRawCoordinate(DriverRegs *d)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    (void) CallCasio(CPF_READ_PEN_STATUS, &r);
    if ((byte) r.ebx) {
	d->DR_ax = (word) r.esi;
	d->DR_bx = (word) r.edi;
	d->DR_cx = (word) r.ecx;
	d->DR_dx = (word) r.edx;
    } else {
	d->DR_ax = lastPosRaw[0];
	d->DR_bx = lastPosRaw[1];
	d->DR_cx = lastPosAdj[0];
	d->DR_dx = lastPosAdj[1];
    }
    return FALSE;
}

void MouseStartCalibration(void)
{
}

void MouseStopCalibration(void)
{
}

/* the BIOS's pen status: bl 0 is a pen (the asm: "not 0 or 1" is an error
 * but it takes bl >= 1 for it) */
word MouseTestDevice(DriverRegs *r)
{
    ghal_dos_regs g;

    (void) r;
    memset(&g, 0, sizeof(g));
    if (CallCasio(CPF_READ_PEN_STATUS, &g))
	return DP_NOT_PRESENT;
    return (byte) g.ebx >= 1 ? DP_NOT_PRESENT : DP_PRESENT;
}

Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    return PenOn();
}
