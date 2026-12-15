/*
 * pqpen.c -- the device part of the PoqetPad pen digitizer driver
 * (pqpen.asm), with Driver/Mouse/mouseCommon.c.  dos32 only (the
 * PoqetPad's own UART: COM3's ports, IRQ 2).
 *
 * The digitizer sends 5-byte packets: a status byte with the top bit set
 * (0x82 pen up, anything else but 0x98 pen down), then X low, X high,
 * Y low, Y high, each with the top bit clear.  The position is 12 bits,
 * scaled to the 640 x 208 screen.  The device is absolute: no
 * acceleration, positions to the input manager.
 */
#include "../mouseCommon.h"

#include <ghal.h>

/* MOUSE_NUM_BUTTONS 1, the digitizer's resolution in dots per inch
 * (DIGITIZER_X_RES, DIGITIZER_Y_RES) */
MouseDriverInfo DriverTable = {
    { { DRIVER_STRATEGY(MouseStrategy), DA_HAS_EXTENDED_INFO,
	DRIVER_TYPE_INPUT }, 0 },
    1, 96, 72, 0 };

static const char *const mouseNames[] = { "PoqetPad Pen" };
static const word mouseInfo[] = { 0 };	/* non-serial, no interrupt, not generic */
const DriverDeviceTable DriverDevices = { 1, mouseNames, mouseInfo, 0 };

#define PQ_DATA_PORT		0x3e8	/* the UART's receive register */
#define PQ_STATUS_PORT		0x3ea	/* bit 0: another byte waits */
#define PQ_IRQ			2

#define DIGITIZER_MAX_X		4096
#define DIGITIZER_MAX_Y		4096
#define X_MULTIPLIER		30800	/* (31018) */
#define Y_MULTIPLIER		25000	/* (28560) */
#define MAX_POSITION_X		639
#define MAX_POSITION_Y		207

#define PEN_UP			0x82
#define PEN_IGNORE		0x98	/* a status byte to drop */

typedef enum {
    IS_START, IS_X_LOW, IS_X_HIGH, IS_Y_LOW, IS_Y_HIGH
} InState;

static ghal_irq_source *irq;
static InState inState = IS_START;
static word newX, newY;
static byte buttons;

/* the status of the screen's position of a whole packet: the position
 * 0..4095 times the multiplier, the high word, clipped to the screen */
static void SendPacket(void)
{
    dword x, y;
    byte bh;

    x = newX > DIGITIZER_MAX_X ? 0 : newX;
    y = newY > DIGITIZER_MAX_Y ? 0 : newY;
    x = (x * X_MULTIPLIER) >> 16;
    y = (y * Y_MULTIPLIER) >> 16;
    if (x > MAX_POSITION_X)
	x = MAX_POSITION_X;
    if (y > MAX_POSITION_Y)
	y = MAX_POSITION_Y;
    /* the asm: status 0x82 is the pen up (all buttons up), anything
     * else is B0 down */
    bh = buttons == PEN_UP ? MOUSE_BUTTONS_UP :
	(byte) (MOUSE_B1 | MOUSE_B2 | MOUSE_B3);
    MouseSendEvents(bh, (sword) x, (sword) y, TRUE);
}

/* FSMByte: the next byte of a packet; an error starts the packet again */
static void FSMByte(byte al)
{
    switch (inState) {
    case IS_START:
	if (!(al & 0x80) || al == PEN_IGNORE)
	    return;			/* error: stay at the start */
	buttons = al;
	inState = IS_X_LOW;
	return;
    case IS_X_LOW:
	if (al & 0x80)
	    break;
	newX = (word) ((al << 1) & 0xff);
	inState = IS_X_HIGH;
	return;
    case IS_X_HIGH:
	if (al & 0x80)
	    break;
	newX = (word) (((al << 8) | (newX & 0xff)) >> 1);
	inState = IS_Y_LOW;
	return;
    case IS_Y_LOW:
	if (al & 0x80)
	    break;
	newY = (word) ((al << 1) & 0xff);
	inState = IS_Y_HIGH;
	return;
    case IS_Y_HIGH:
	if (al & 0x80)
	    break;
	newY = (word) (((al << 8) | (newY & 0xff)) >> 1);
	SendPacket();
	inState = IS_START;
	return;
    }
    inState = IS_START;			/* error */
}

/* MouseDevHandler: every byte the UART has */
static void MouseDevHandler(void *ctx)
{
    (void) ctx;
    do
	FSMByte(ghal_io_in8(PQ_DATA_PORT));
    while (!(ghal_io_in8(PQ_STATUS_PORT) & 1));
    /* (the asm loops until bit 0 is set, then ends the interrupt) */
}

/* DR_INIT: the UART is taken by DRE_SET_DEVICE */
Boolean MouseDevInit(void)
{
    return FALSE;
}

/* SysCatchDeviceInterrupt: the handler on the UART's interrupt */
static Boolean Attach(void)
{
    inState = IS_START;
    if (!irq && ghal_irq_attach(GHAL_IRQ_HW(PQ_IRQ), MouseDevHandler, NULL,
				&irq) != GHAL_OK) {
	irq = NULL;
	return TRUE;
    }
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

/* there is one device and it is the PoqetPad's: it is there */
word MouseTestDevice(DriverRegs *r)
{
    (void) r;
    return DP_PRESENT;
}

Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    return Attach();
}
