/*
 * mousePS2Bios.c -- the PS/2 mouse services of the PC BIOS (int 15h,
 * ah = c2h) on the keyboard controller, for the PS/2 mouse drivers of
 * dos32 (see mousePS2Bios.h).  No asm of its own: DOS16 had the BIOS.
 *
 * As the BIOS (the IBM PS/2 technical reference, SeaBIOS):
 *   - a command goes to the mouse with the controller's command d4h; the
 *     keyboard is off meanwhile (adh/aeh) and IRQ 12 masked, and the
 *     answer is polled: faH acknowledged, feH resend (MS_NEED_TO_RESEND),
 *     nothing (MS_INTERFACE_ERROR);
 *   - MOUSE_INIT sets the packet size and resets the mouse; MOUSE_RESET
 *     waits for the mouse's self test (aah) and its ID;
 *   - MOUSE_ENABLE_DISABLE needs a handler; it turns the mouse's
 *     reporting and the controller's interrupt for it (the command byte's
 *     KCB_AUX_IEN) on or off;
 *   - the IRQ 12 handler puts the packet together and calls the handler.
 * The handler gets the packet's bytes, not the stack frame of the BIOS.
 * A first byte without MDHS_MUST_BE_ONE is dropped, so a packet that was
 * cut (a command in the stream) does not put the rest out of step.
 */
#include "mousePS2Bios.h"

#include <ghal.h>
#include <timer.h>

#define KBC_DATA_PORT		0x60
#define KBC_STATUS_PORT		0x64
#define KBC_COMMAND_PORT	0x64
#define KSB_OUTPUT_BUFFER_FULL	0x01
#define KSB_INPUT_BUFFER_FULL	0x02
#define KSB_AUX_DATA		0x20	/* the byte is the mouse's */
#define KBC_CMD_GET_CCB		0x20
#define KBC_CMD_SET_CCB		0x60
#define KBC_CMD_ENABLE_AUX	0xa8
#define KBC_CMD_DISABLE_KBD	0xad
#define KBC_CMD_ENABLE_KBD	0xae
#define KBC_CMD_WRITE_AUX	0xd4
#define KCB_AUX_DISABLE		0x20
#define KCB_AUX_IEN		0x02

#define ICMASKPORT		0x21	/* the first controller: IRQ 1 */
#define ICMASKPORT2		0xa1	/* the second one: IRQ 12 (bit 4) */
#define IRQ_KEYBOARD_BIT	0x02
#define IRQ_MOUSE_BIT		0x10

/* the BIOS data area: the equipment word */
#define BIOS_EQUIPMENT_OFFSET	0x10
#define EC_POINTER		0x0004

/* the mouse's commands and answers */
#define AUX_SET_SCALE_11	0xe6
#define AUX_SET_SCALE_21	0xe7
#define AUX_SET_RESOLUTION	0xe8
#define AUX_STATUS		0xe9
#define AUX_GET_ID		0xf2
#define AUX_SET_RATE		0xf3
#define AUX_ENABLE		0xf4
#define AUX_DISABLE		0xf5
#define AUX_RESET		0xff
#define AUX_ACK			0xfa
#define AUX_RESEND		0xfe
#define AUX_SELF_TEST_OK	0xaa

#define KBC_WAIT_LOOPS		0x10000L
#define ANSWER_TICKS		15	/* a quarter second */
#define SELF_TEST_TICKS		120	/* the reset's self test: 2 s */

static const byte rateValues[7] = { 10, 20, 40, 60, 80, 100, 200 };

static MouseBiosHandler *handler;
static ghal_irq_source *irq;
static byte packetSize = 3;
static byte packet[8];
static byte packetLen;

/* the controller can take a byte */
static void WaitWrite(void)
{
    long n;

    for (n = 0; n < KBC_WAIT_LOOPS &&
	 (ghal_io_in8(KBC_STATUS_PORT) & KSB_INPUT_BUFFER_FULL); n++)
	;
}

static void WriteCmd(byte c)
{
    WaitWrite();
    ghal_io_out8(KBC_COMMAND_PORT, c);
}

static void WriteData(byte d)
{
    WaitWrite();
    ghal_io_out8(KBC_DATA_PORT, d);
}

/*
 * ReadByte: the next byte of the mouse (aux) or of the controller (not
 * aux) within `ticks', -1 if none.  The time is also counted in polls,
 * in case the timer does not run.
 */
static int ReadByte(Boolean aux, word ticks)
{
    dword start = TimerGetCount();
    long n;
    byte st;

    for (n = 0; n < 0x400000L; n++) {
	st = ghal_io_in8(KBC_STATUS_PORT);
	if ((st & KSB_OUTPUT_BUFFER_FULL) &&
	    !(st & KSB_AUX_DATA) == !aux)
	    return ghal_io_in8(KBC_DATA_PORT);
	if (!(n & 0x3ff) && TimerGetCount() - start > ticks)
	    break;
    }
    return -1;
}

/* SetMask: the bits of an interrupt controller's mask set (masked) or
 * cleared; returns them as they were */
static byte SetMask(word port, byte bits, Boolean masked)
{
    byte m, old;

    ghal_crit_enter();
    m = ghal_io_in8(port);
    old = (byte) (m & bits);
    ghal_io_out8(port, (byte) (masked ? (m | bits) : (m & ~bits)));
    ghal_crit_leave();
    return old;
}

static void RestoreMask(word port, byte bits, byte old)
{
    byte m;

    ghal_crit_enter();
    m = ghal_io_in8(port);
    ghal_io_out8(port, (byte) ((m & ~bits) | old));
    ghal_crit_leave();
}

/* ChangeCCB: the controller's command byte with bits set and cleared;
 * IRQ 1 masked meanwhile, so the keyboard driver does not take it */
static void ChangeCCB(byte set, byte clear)
{
    byte old = SetMask(ICMASKPORT, IRQ_KEYBOARD_BIT, TRUE);
    int ccb;

    WriteCmd(KBC_CMD_GET_CCB);
    ccb = ReadByte(FALSE, ANSWER_TICKS);
    if (ccb >= 0) {
	WriteCmd(KBC_CMD_SET_CCB);
	WriteData((byte) ((ccb | set) & ~clear));
    }
    RestoreMask(ICMASKPORT, IRQ_KEYBOARD_BIT, old);
}

/*
 * AuxCommand: a byte to the mouse, its acknowledge waited for (bytes of
 * a packet on the way are dropped); MouseStatus.
 */
static byte AuxCommand(byte b)
{
    int tries, a;

    for (tries = 0; tries < 3; tries++) {
	WriteCmd(KBC_CMD_WRITE_AUX);
	WriteData(b);
	do
	    a = ReadByte(TRUE, ANSWER_TICKS);
	while (a >= 0 && a != AUX_ACK && a != AUX_RESEND);
	if (a == AUX_ACK)
	    return MS_SUCCESSFUL;
	if (a < 0)
	    return MS_INTERFACE_ERROR;
    }
    return MS_NEED_TO_RESEND;
}

/* AuxCommandArg: a command and its argument */
static byte AuxCommandArg(byte b, byte arg)
{
    byte s = AuxCommand(b);

    return s ? s : AuxCommand(arg);
}

/* Reset: the mouse's self test (aah) and its ID */
static byte Reset(byte *bh, byte *bl)
{
    byte s = AuxCommand(AUX_RESET);
    int a, id;

    if (s)
	return s == MS_INTERFACE_ERROR ? MS_NEED_TO_RESEND : s;
    a = ReadByte(TRUE, SELF_TEST_TICKS);
    id = ReadByte(TRUE, ANSWER_TICKS);
    if (a != AUX_SELF_TEST_OK || id < 0)
	return MS_INTERFACE_ERROR;
    if (bh)
	*bh = (byte) id;
    if (bl)
	*bl = (byte) a;
    return MS_SUCCESSFUL;
}

static byte Call(word ax, byte *bh, byte *bl, byte *cl, byte *dl)
{
    byte arg = bh ? *bh : 0, s;
    int a, b, c;

    switch (ax) {
    case MOUSE_ENABLE_DISABLE:
	if (arg == MOUSE_ENABLE) {
	    if (!handler)
		return MS_NO_HANDLER_INSTALLED;
	    s = AuxCommand(AUX_ENABLE);
	    if (!s)
		ChangeCCB(KCB_AUX_IEN, KCB_AUX_DISABLE);
	    return s;
	}
	if (arg != MOUSE_DISABLE)
	    return MS_INVALID_INPUT;
	ChangeCCB(0, KCB_AUX_IEN);
	return AuxCommand(AUX_DISABLE);
    case MOUSE_RESET:
	return Reset(bh, bl);
    case MOUSE_SET_RATE:
	if (arg >= sizeof(rateValues))
	    return MS_INVALID_INPUT;
	return AuxCommandArg(AUX_SET_RATE, rateValues[arg]);
    case MOUSE_SET_RESOLUTION:
	if (arg > MOUSE_RES_8_PER_MM)
	    return MS_INVALID_INPUT;
	return AuxCommandArg(AUX_SET_RESOLUTION, arg);
    case MOUSE_GET_TYPE:
	s = AuxCommand(AUX_GET_ID);
	if (s)
	    return s;
	a = ReadByte(TRUE, ANSWER_TICKS);
	if (a < 0)
	    return MS_INTERFACE_ERROR;
	if (bh)
	    *bh = (byte) a;
	return MS_SUCCESSFUL;
    case MOUSE_INIT:
	if (!arg || arg > sizeof(packet))
	    return MS_INVALID_INPUT;
	packetSize = arg;
	return Reset(NULL, NULL);
    case MOUSE_EXTENDED_CMD:
	if (arg == MOUSE_EXTC_SINGLE_SCALE)
	    return AuxCommand(AUX_SET_SCALE_11);
	if (arg == MOUSE_EXTC_DOUBLE_SCALE)
	    return AuxCommand(AUX_SET_SCALE_21);
	if (arg != MOUSE_EXTC_STATUS)
	    return MS_INVALID_INPUT;
	s = AuxCommand(AUX_STATUS);
	if (s)
	    return s;
	a = ReadByte(TRUE, ANSWER_TICKS);
	b = ReadByte(TRUE, ANSWER_TICKS);
	c = ReadByte(TRUE, ANSWER_TICKS);
	if (a < 0 || b < 0 || c < 0)
	    return MS_INTERFACE_ERROR;
	if (bl)
	    *bl = (byte) a;
	if (cl)
	    *cl = (byte) b;
	if (dl)
	    *dl = (byte) c;
	return MS_SUCCESSFUL;
    default:
	return MS_INVALID_FUNC;
    }
}

byte MouseBios(word ax, byte *bh, byte *bl, byte *cl, byte *dl)
{
    byte s, oldMask;

    /* the keyboard quiet, the answers not taken by the interrupt */
    oldMask = SetMask(ICMASKPORT2, IRQ_MOUSE_BIT, TRUE);
    WriteCmd(KBC_CMD_DISABLE_KBD);
    WriteCmd(KBC_CMD_ENABLE_AUX);
    s = Call(ax, bh, bl, cl, dl);
    WriteCmd(KBC_CMD_ENABLE_KBD);
    ghal_crit_enter();
    packetLen = 0;			/* a new packet next */
    ghal_crit_leave();
    RestoreMask(ICMASKPORT2, IRQ_MOUSE_BIT, oldMask);
    return s;
}

/* the mouse's interrupt: a byte of a packet */
static void MouseBiosInterrupt(void *ctx)
{
    byte st = ghal_io_in8(KBC_STATUS_PORT), b;

    (void) ctx;
    if ((st & (KSB_OUTPUT_BUFFER_FULL | KSB_AUX_DATA)) !=
	(KSB_OUTPUT_BUFFER_FULL | KSB_AUX_DATA))
	return;				/* (taken while masked) */
    b = ghal_io_in8(KBC_DATA_PORT);
    if (!packetLen && !(b & MDHS_MUST_BE_ONE))
	return;				/* out of step */
    packet[packetLen++] = b;
    if (packetLen < packetSize)
	return;
    packetLen = 0;
    if (handler)
	handler(packet[0], (sbyte) packet[1], (sbyte) packet[2],
		(sbyte) (packetSize >= 4 ? packet[3] : 0));
}

void MouseBiosSetHandler(MouseBiosHandler *h)
{
    if (h && !irq) {
	if (ghal_irq_attach(GHAL_IRQ_HW(12), MouseBiosInterrupt, NULL,
			    &irq) != GHAL_OK)
	    irq = NULL;
    } else if (!h && irq) {
	ghal_irq_detach(irq);
	irq = NULL;
    }
    ghal_crit_enter();
    handler = h;
    packetLen = 0;
    ghal_crit_leave();
}

Boolean MouseBiosHasPointer(void)
{
    return (ghal_bios_word(BIOS_EQUIPMENT_OFFSET) & EC_POINTER) != 0;
}
