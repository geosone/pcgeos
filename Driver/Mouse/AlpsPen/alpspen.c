/*
 * alpspen.c -- the device part of the Alps pen digitizer driver
 * (alpspen.asm, alpspenConstant.def ...), with Driver/Mouse/mouseCommon.c.
 * dos32 only (the digitizer's own ports 200h-206h and IRQ 1).
 *
 * The digitizer is read on its interrupt: X and Y of 10 bits and the
 * switch info (pen down).  A raw point is calibrated to the 480 x 320
 * display with the scale and offset of [mouse] calibration in geos.ini
 * (or the defaults); a point left of the display (x below the offset) is
 * the hard icon area, 8 icons one below the other: a pen that goes down
 * there and comes up is told to the input process as a notification.  The
 * calibration (DR_MOUSE_*_CALIBRATION_POINTS) works from four points the
 * user touched.  The driver registers a power on/off notification with
 * the power driver to stop and start the digitizer.
 *
 * Not ported: MOUSE_PTR_FLAGS (mouseCommon has none yet).  The wait for
 * the digitizer's reset is bounded (the asm waits for ever).
 */
#include "../mouseCommon.h"

#include <ghal.h>
#include <initfile.h>
#include <geoworks.h>
#include <timer.h>
#include <Internal/im.h>
#include <Internal/powerDr.h>
#include <string.h>

MOUSE_DRIVER_TABLE(0, 0);		/* MOUSE_NUM_BUTTONS */

static const char *const mouseNames[] = { "Alps Pen" };
static const word mouseInfo[] = { 0 };
const DriverDeviceTable DriverDevices = { 1, mouseNames, mouseInfo, 0 };

const byte mouseRates[] = { 0 };
const word mouseNumRates = 0;		/* the report rate cannot be set */

#define DIGITIZER_MAX_X		1024
#define DIGITIZER_MAX_Y		1024
#define SCREEN_MAX_X		480
#define SCREEN_MAX_Y		320
#define DEFAULT_OFFSET_X	133
#define DEFAULT_OFFSET_Y	95
#define DEFAULT_SCALE_X		1159
#define DEFAULT_SCALE_Y		768
#define DIGITIZER_IRQ_LEVEL	1
#define DIGITIZER_IRQ_MASK	(1 << DIGITIZER_IRQ_LEVEL)
#define NUMBER_HARD_ICONS	8
#define CALIBRATION_X_INSET	48
#define CALIBRATION_Y_INSET	32

#define DIGITIZER_BASE		0x200
#define DIGITIZER_X_HIGH	(DIGITIZER_BASE)
#define DIGITIZER_X_LOW		(DIGITIZER_BASE + 1)
#define DIGITIZER_Y_HIGH	(DIGITIZER_BASE + 2)
#define DIGITIZER_Y_LOW		(DIGITIZER_BASE + 3)
#define DIGITIZER_SWITCH_INFO	(DIGITIZER_BASE + 4)
#define DIGITIZER_STATUS	(DIGITIZER_BASE + 5)
#define DIGITIZER_COMMAND	(DIGITIZER_BASE + 6)

/* AlpsPenStatus */
#define APS_STOP		0x40
#define APS_CALIBRATE_MODE	0x02
#define APS_RESET		0x01
/* AlpsSwitchInfo */
#define ASI_PEN_DOWN		0x01
/* AlpsPenCommands */
#define APC_INITIALIZE			0xc0
#define APC_READ_RATE_100_CPPS		0xc3
#define APC_NOISE_CANCELLATION_2_DOTS	0xc8
#define APC_STOP_DATA			0xca
#define APC_START_DATA			0xcb

/* AlpsFlags */
#define AF_REGISTERED_WITH_POWER_DRIVER	0x08
#define AF_CALIBRATION_CHANGED		0x04
#define AF_START_IN_HARD_ICON_BAR	0x02
#define AF_CALIBRATING			0x01

/* AlpsCurrentPenCondition */
#define ACPC_PEN_UP		0
#define ACPC_FIRST_PEN_DOWN	1
#define ACPC_PEN_STILL_DOWN	2

/* KMSG_META_NOTIFY (Library/Kernel/kernelC.h), the root class's message */
#define ALPS_MSG_META_NOTIFY	35

/* AlpsCalibrationInfo: the scale and offset as Points */
typedef struct {
    word scaleX, scaleY;	/* (display / digitizer) * 2048 */
    word offsetX, offsetY;
} AlpsCalibrationInfo;

typedef struct {
    word type;			/* GeoWorksNotificationType */
    word data;
} AlpsHardIcon;

static const AlpsHardIcon hardIconTable[NUMBER_HARD_ICONS] = {
    { GWNT_STARTUP_INDEXED_APP, 0 },
    { GWNT_STARTUP_INDEXED_APP, 1 },
    { GWNT_STARTUP_INDEXED_APP, 2 },
    { GWNT_STARTUP_INDEXED_APP, 3 },
    { GWNT_HARD_ICON_BAR_FUNCTION, HIBF_DISPLAY_FLOATING_KEYBOARD },
    { GWNT_HARD_ICON_BAR_FUNCTION, HIBF_DISPLAY_HELP },
    { GWNT_STARTUP_INDEXED_APP, 4 },
    { GWNT_HARD_ICON_BAR_FUNCTION, HIBF_TOGGLE_EXPRESS_MENU }
};

static const char categoryString[] = "mouse";
static const char keyString[] = "calibration";

static ghal_irq_source *irq;
static AlpsCalibrationInfo calibration = {
    DEFAULT_SCALE_X, DEFAULT_SCALE_Y, DEFAULT_OFFSET_X, DEFAULT_OFFSET_Y
};
static byte condFlags;
static byte penCondition = ACPC_PEN_UP;
static word lastRawPoint[2], lastDpyPoint[2];
static word digitizerHardIconSpan, digitizerMaxY;

static void AlpsCommand(byte cmd)
{
    ghal_io_out8(DIGITIZER_COMMAND, cmd);
}

/* AlpsReadRawData: X, Y and the switch info; reading them lets the next
 * point come */
static void AlpsReadRawData(word *x, word *y, byte *sw)
{
    byte xh = ghal_io_in8(DIGITIZER_X_HIGH);
    byte xl = ghal_io_in8(DIGITIZER_X_LOW);
    byte yh = ghal_io_in8(DIGITIZER_Y_HIGH);
    byte yl = ghal_io_in8(DIGITIZER_Y_LOW);

    *x = (word) (((word) (xh & 0x7f) << 7) | xl);
    *y = (word) (((word) yh << 7) | yl);
    *sw = ghal_io_in8(DIGITIZER_SWITCH_INFO);
}

/* one axis of AlpsConvertRawToDisplay: (raw - offset) * scale / 2048;
 * TRUE if off the display (the value then 0 or the maximum) */
static Boolean ConvertAxis(sword raw, word offset, word scale, sword max,
			   word *out)
{
    sword v = (sword) (word) (raw - offset);
    dword p;

    *out = 0;
    if (v < 0)
	return TRUE;
    p = (dword) (word) v * scale;
    v = (sword) (word) (p >> 11);
    if (v > max - 1) {
	*out = (word) (max - 1);
	return TRUE;
    }
    *out = (word) v;
    return FALSE;
}

/* AlpsConvertRawToDisplay: TRUE if either coordinate is off the display */
static Boolean ConvertRawToDisplay(word x, word y, word *dx, word *dy)
{
    Boolean offX = ConvertAxis((sword) x, calibration.offsetX,
			       calibration.scaleX, SCREEN_MAX_X, dx);
    Boolean offY = ConvertAxis((sword) y, calibration.offsetY,
			       calibration.scaleY, SCREEN_MAX_Y, dy);

    return offX || offY;
}

/* PenInHardIconArea: left of the display, within the icons' height */
static Boolean PenInHardIconArea(word x, word y)
{
    return (sword) x < (sword) calibration.offsetX &&
	(sword) y >= (sword) calibration.offsetY &&
	(sword) y < (sword) digitizerMaxY;
}

/* SendHardIconEvent: the icon under the pen */
static void SendHardIconEvent(word x, word y)
{
    word rel, span = digitizerHardIconSpan, i;

    if (!PenInHardIconArea(x, y))
	return;
    rel = (word) (y - calibration.offsetY);
    i = span ? (word) (rel / span) : NUMBER_HARD_ICONS - 1;
    if (i >= NUMBER_HARD_ICONS)
	i = NUMBER_HARD_ICONS - 1;
    MouseSendToOutput(ALPS_MSG_META_NOTIFY, MANUFACTURER_ID_GEOWORKS,
		      hardIconTable[i].type, hardIconTable[i].data);
}

/* CalculateHardIconSpan: the digitizer height of the display */
static void CalculateHardIconSpan(void)
{
    dword h = calibration.scaleY ?
	((dword) SCREEN_MAX_Y << 11) / calibration.scaleY : 0;

    digitizerMaxY = (word) (h + calibration.offsetY);
    digitizerHardIconSpan = (word) (h / NUMBER_HARD_ICONS);
}

/* MouseDevHandler: the digitizer's interrupt */
static void MouseDevHandler(void *ctx)
{
    word x, y, dx, dy;
    byte sw, bh;
    Boolean off;

    (void) ctx;
    if (ghal_io_in8(DIGITIZER_STATUS) & (APS_STOP | APS_CALIBRATE_MODE |
					 APS_RESET))
	return;
    AlpsReadRawData(&x, &y, &sw);
    if (sw & ASI_PEN_DOWN) {
	if (penCondition + 1 <= ACPC_PEN_STILL_DOWN)
	    penCondition++;
    } else {
	penCondition = ACPC_PEN_UP;
    }
    if (condFlags & AF_START_IN_HARD_ICON_BAR) {
	if (penCondition != ACPC_PEN_UP)
	    return;
	SendHardIconEvent(x, y);
	condFlags &= (byte) ~AF_START_IN_HARD_ICON_BAR;
	return;
    }
    off = ConvertRawToDisplay(x, y, &dx, &dy);
    if (condFlags & AF_CALIBRATING) {
	lastRawPoint[0] = x;
	lastRawPoint[1] = y;
	lastDpyPoint[0] = dx;
	lastDpyPoint[1] = dy;
    }
    if (off && penCondition == ACPC_FIRST_PEN_DOWN &&
	!(condFlags & AF_CALIBRATING) && PenInHardIconArea(x, y)) {
	condFlags |= AF_START_IN_HARD_ICON_BAR;
	return;
    }
    bh = (sw & ASI_PEN_DOWN) ? (byte) ~MOUSE_B0 : MOUSE_BUTTONS_UP;
    MouseSendEvents(bh, (sword) dx, (sword) dy, TRUE);
}

/* ---------------------------------------------------------- calibration */

/* MouseReadCalibrationFromIniFile: TRUE if the ini file had a valid one */
static Boolean ReadCalibrationFromIni(void)
{
    AlpsCalibrationInfo c;
    word size = 0;

    if (InitFileReadDataBuffer(categoryString, keyString, &c, sizeof(c),
			       &size) || size != sizeof(c))
	return FALSE;
    calibration = c;
    return TRUE;
}

static void WriteCalibrationToIni(void)
{
    condFlags &= (byte) ~AF_CALIBRATION_CHANGED;
    InitFileWriteData(categoryString, keyString, &calibration,
		      sizeof(calibration));
    InitFileCommit();
}

/* MouseResetCalibration: the ini file's, else the defaults */
static void ResetCalibration(void)
{
    if (!ReadCalibrationFromIni()) {
	calibration.offsetX = DEFAULT_OFFSET_X;
	calibration.offsetY = DEFAULT_OFFSET_Y;
	calibration.scaleX = DEFAULT_SCALE_X;
	calibration.scaleY = DEFAULT_SCALE_Y;
    }
    condFlags &= (byte) ~AF_CALIBRATION_CHANGED;
}

/* the points of the screen the user touches: UL, LL, UR, LR */
static const word calibrationPointList[8] = {
    CALIBRATION_X_INSET, CALIBRATION_Y_INSET,
    CALIBRATION_X_INSET, SCREEN_MAX_Y - CALIBRATION_Y_INSET,
    SCREEN_MAX_X - CALIBRATION_X_INSET, CALIBRATION_Y_INSET,
    SCREEN_MAX_X - CALIBRATION_X_INSET, SCREEN_MAX_Y - CALIBRATION_Y_INSET
};

word MouseGetCalibrationPoints(void *buf)
{
    memcpy(buf, calibrationPointList, sizeof(calibrationPointList));
    return 4;
}

/*
 * MouseSetCalibrationPoints: the digitizer's coordinates of the four
 * points (AlpsCalibrationPointList: UL, LL, UR, LR).  Scale (display
 * units / digitizer units) * 2048 from the average widths and heights,
 * offset from the upper left less its inset; points that are way out of
 * range change nothing.  Count 0: reset.
 */
void MouseSetCalibrationPoints(const void *buf, word count)
{
    const word *p = buf;		/* UL x, y, LL x, y, UR x, y, LR x, y */
    sword w, h;
    word xScale, yScale;

    if (!count) {
	ResetCalibration();
	return;
    }
    if (count != 4)
	return;
    w = (sword) (word) (((p[4] + p[6]) >> 1) - ((p[0] + p[2]) >> 1));
    if (w < DIGITIZER_MAX_X / 4 || w >= DIGITIZER_MAX_X)
	return;
    xScale = (word) (((dword) (SCREEN_MAX_X - CALIBRATION_X_INSET * 2) <<
		      11) / (word) w);
    h = (sword) (word) (((p[3] + p[7]) >> 1) -
		       ((p[1] + p[5]) >> 1));
    if (h < DIGITIZER_MAX_Y / 4 || h >= DIGITIZER_MAX_Y)
	return;
    yScale = (word) (((dword) (SCREEN_MAX_Y - CALIBRATION_Y_INSET * 2) <<
		      11) / (word) h);
    calibration.offsetX = (word) (p[0] -
				  (((dword) CALIBRATION_X_INSET << 11) /
				   xScale));
    calibration.offsetY = (word) (p[1] -
				  (((dword) CALIBRATION_Y_INSET << 11) /
				   yScale));
    calibration.scaleX = xScale;
    calibration.scaleY = yScale;
    condFlags |= AF_CALIBRATION_CHANGED;
}

void MouseStartCalibration(void)
{
    condFlags |= AF_CALIBRATING;
    condFlags &= (byte) ~AF_CALIBRATION_CHANGED;
}

void MouseStopCalibration(void)
{
    condFlags &= (byte) ~AF_CALIBRATING;
    if (condFlags & AF_CALIBRATION_CHANGED)
	WriteCalibrationToIni();
}

/* only while calibrating: the last point (raw, then adjusted) */
Boolean MouseGetRawCoordinate(DriverRegs *r)
{
    if (!(condFlags & AF_CALIBRATING))
	return TRUE;
    r->DR_ax = lastRawPoint[0];
    r->DR_bx = lastRawPoint[1];
    r->DR_cx = lastDpyPoint[0];
    r->DR_dx = lastDpyPoint[1];
    return FALSE;
}

/* ---------------------------------------------------------- power driver */

static void AlpsPowerCallback(PowerNotifyChange change)
{
    AlpsCommand(change == PNC_POWER_SHUTTING_OFF ? APC_STOP_DATA :
		APC_START_DATA);
    {
	word x, y;
	byte sw;

	AlpsReadRawData(&x, &y, &sw);
    }
}

/* AlpsPowerDriverCommon: TRUE if there is no power driver or it refused */
static Boolean AlpsPowerDriverCommon(word function)
{
    GeodeHandle gh = GeodeGetDefaultDriver(GDDT_POWER_MANAGEMENT);
    DriverRegs r;

    if (!gh)
	return TRUE;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = (void *) AlpsPowerCallback;
    return DriverCall(GeodeInfoDriver(gh), function, &r);
}

/* ---------------------------------------------------------- the device */

/* AlpsIOPause: the digitizer's commands need a moment */
static void AlpsIOPause(void)
{
    TimerSleep(45);
}

/* AlpsInitialize: reset, 100 points a second, noise cancellation 2 dots */
static void AlpsInitialize(void)
{
    int n;

    AlpsCommand(APC_INITIALIZE);
    for (n = 0; n < 20; n++) {		/* (the asm waits for ever) */
	AlpsIOPause();
	if (!(ghal_io_in8(DIGITIZER_STATUS) & APS_RESET))
	    break;
    }
    AlpsIOPause();
    AlpsCommand(APC_READ_RATE_100_CPPS);
    AlpsIOPause();
    AlpsCommand(APC_NOISE_CANCELLATION_2_DOTS);
}

/* DR_INIT: the digitizer is taken by DRE_SET_DEVICE */
Boolean MouseDevInit(void)
{
    return FALSE;
}

/* MouseDevInit of the asm */
static Boolean DigitizerOn(void)
{
    word x, y;
    byte sw, m;

    if (irq)
	return FALSE;
    (void) ReadCalibrationFromIni();
    CalculateHardIconSpan();
    AlpsCommand(APC_STOP_DATA);
    if (ghal_irq_attach(GHAL_IRQ_HW(DIGITIZER_IRQ_LEVEL), MouseDevHandler,
			NULL, &irq) != GHAL_OK) {
	irq = NULL;
	return TRUE;
    }
    m = ghal_io_in8(0x21);
    ghal_io_out8(0x21, (byte) (m & ~DIGITIZER_IRQ_MASK));
    AlpsInitialize();
    AlpsCommand(APC_START_DATA);
    AlpsReadRawData(&x, &y, &sw);
    if (!AlpsPowerDriverCommon(DR_POWER_ON_OFF_NOTIFY))
	condFlags |= AF_REGISTERED_WITH_POWER_DRIVER;
    return FALSE;
}

Boolean MouseDevExit(void)
{
    byte m;

    if (condFlags & AF_REGISTERED_WITH_POWER_DRIVER) {
	condFlags &= (byte) ~AF_REGISTERED_WITH_POWER_DRIVER;
	(void) AlpsPowerDriverCommon(DR_POWER_ON_OFF_UNREGISTER);
    }
    if (irq) {
	AlpsCommand(APC_STOP_DATA);
	ghal_irq_detach(irq);
	irq = NULL;
	m = ghal_io_in8(0x21);
	ghal_io_out8(0x21, (byte) (m | DIGITIZER_IRQ_MASK));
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
