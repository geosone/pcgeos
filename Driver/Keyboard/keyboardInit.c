/*
 * keyboardInit.c -- starting and ending the C keyboard driver (after
 * keyboardInit.asm: KbdInitFar, CheckKeyboardOption, KbdSetOptions,
 * KbdExitFar, KbdResetCommandByte, KbdGetCCB, KbdSuspendFar,
 * KbdUnsuspendFar, KbdWriteCmd, KbdWriteData, WaitABit, KbdReadData,
 * CheckControllerType).  The PC hardware type.
 *
 * dos32 ("DOS stays DOS") has the PC's keyboard controller, as DOS16:
 * DR_INIT finds out whether it is an XT or an AT controller, sets the
 * AT's command byte (translated scan codes, interrupt on), catches IRQ 1
 * (GHAL_IRQ_HW(1); KbdInterrupt reads port 60h), takes the toggles from
 * the BIOS and sends them to the LEDs, and the typematic rate when the
 * init file has one.  DR_EXIT and DR_SUSPEND put the command byte back.
 * The ports through ghal_io.
 *
 * Other hosts have no keyboard controller: DR_INIT takes the keys of the
 * host (ghal_input, through the interrupt source GHAL_IRQ_INPUT), and the
 * toggles start off.
 *
 * The options of [keyboard] in the init file:
 *   keyboardTypematic     delay and rate
 *   keyboardDoesLEDs      the keyboard has LEDs (an XT that can do them)
 *   keyboardAltGr         the right <Alt> is <Alt Gr> (<Ctrl><Alt>)
 *   keyboardShiftRelease  <Shift> ends <Caps Lock>
 *   keyboardSwapCtrl      swap <Ctrl> and <Caps Lock>
 *   forceXT, forceAT      the controller's kind, not tested
 *
 * The driver is a monitor of the input manager at ML_DRIVER
 * (KbdMonRoutine): it gets the scan codes back there and translates
 * them.  ImAddMonitor gives the input manager's thread, the output.
 */
#include "keyboard.h"

#include <initfile.h>
#include <ghal.h>
#include <string.h>

const char category[] = "keyboard";
static ghal_irq_source *irq;

/* CheckKeyboardOption: TRUE (and the option set) if the key is TRUE */
Boolean CheckKeyboardOption(const char *key, byte option)
{
    Boolean b = FALSE;

    if (InitFileReadBoolean(category, key, &b) || !b)
	return FALSE;
    kbd.KV_options |= option;
    return TRUE;
}

void KbdSetOptions(void)
{
    KeyDef *ralt = &kbd.KV_keyDefs[SCANCODE_RIGHT_ALT - 1];
    KeyDef *lctrl = &kbd.KV_keyDefs[SCANCODE_LEFT_CTRL - 1];
    KeyDef *caps = &kbd.KV_keyDefs[SCANCODE_CAPS_LOCK - 1];
    KeyDef t;

    if (CheckKeyboardOption("keyboardAltGr", KO_ALT_GR)) {
	/* the right <Alt> acts as <Ctrl><Alt> and gives <Alt Gr> */
	ralt->KD_char = VC_ALT_GR;
	ralt->KD_shiftChar = RCTRL | RALT;
    }
    CheckKeyboardOption("keyboardShiftRelease", KO_SHIFT_RELEASE);
    if (!(kbd.KV_options & KO_SWAP_CTRL) &&
	CheckKeyboardOption("keyboardSwapCtrl", KO_SWAP_CTRL)) {
	t = *lctrl;
	*lctrl = *caps;
	*caps = t;
    }
}

#ifdef GEOS_HOST_DOS32
/* ---------------------------------------------------------------------
 * The keyboard controller
 * ------------------------------------------------------------------- */

/*
 * WaitABit: give the hardware some time.  The asm looped 0xeca times and
 * left cx 0 for the wait loops after it, 65536 port reads at most.
 */
#define KBD_WAIT_LOOPS	65536L

static void WaitABit(void)
{
    volatile int n;

    for (n = 0; n < 0xeca; n++)
	;
}

/* KbdWriteCmd, KbdWriteData: a byte to the controller or the keyboard,
 * once the input buffer is empty */
static void KbdWriteCmd(byte c)
{
    long n;

    WaitABit();
    for (n = 0; n < KBD_WAIT_LOOPS &&
	 (ghal_io_in8(KBD_STATUS_PORT) & KSB_INPUT_BUFFER_FULL); n++)
	;
    ghal_io_out8(KBD_COMMAND_PORT, c);
}

static void KbdWriteData(byte d)
{
    long n;

    WaitABit();
    for (n = 0; n < KBD_WAIT_LOOPS &&
	 (ghal_io_in8(KBD_STATUS_PORT) & KSB_INPUT_BUFFER_FULL); n++)
	;
    ghal_io_out8(KBD_DATA_PORT, d);
}

/* KbdReadData: a byte from the controller, once it has one */
static byte KbdReadData(void)
{
    long n;

    WaitABit();
    for (n = 0; n < KBD_WAIT_LOOPS &&
	 !(ghal_io_in8(KBD_STATUS_PORT) & KSB_OUTPUT_BUFFER_FULL); n++)
	;
    return ghal_io_in8(KBD_DATA_PORT);
}

/*
 * KbdGetCCB: the controller's command byte.  IRQ 1 masked meanwhile, so
 * the byte is not taken as a key (the one we use is <Num Lock>'s scan
 * code); an acknowledge or resend of the keyboard is dropped.
 */
static byte KbdGetCCB(void)
{
    byte mask = ghal_io_in8(ICMASKPORT), b;

    ghal_io_out8(ICMASKPORT, (byte) (mask | (1 << SDI_KEYBOARD)));
    do {
	KbdWriteCmd(KBD_CMD_GET_CCB);
	b = KbdReadData();
    } while (b == KBD_RESP_ACK || b == KBD_RESP_RESEND);
    ghal_io_out8(ICMASKPORT, mask);
    return b;
}

/*
 * CheckControllerType: an XT controller needs its acknowledge by hand
 * (KSF_USE_PC_ACK); an AT one can do the LEDs and is told to give XT
 * scan codes with an interrupt for each.  The AT cannot change the high
 * bit of port 61h, the XT can.
 */
static void CheckControllerType(void)
{
    byte old, now, ccb;

    if (!CheckKeyboardOption("forceAT", KO_FORCE_AT)) {
	Boolean xt = CheckKeyboardOption("forceXT", KO_FORCE_XT);

	ghal_crit_enter();
	if (!xt) {
	    old = ghal_io_in8(KBD_PC_CTRL_PORT);
	    ghal_io_out8(KBD_PC_CTRL_PORT, (byte) (old | KBD_ACKNOWLEDGE));
	    now = ghal_io_in8(KBD_PC_CTRL_PORT);
	    ghal_io_out8(KBD_PC_CTRL_PORT, old);
	    xt = (now & KBD_ACKNOWLEDGE) != 0;
	}
	if (xt) {
	    kbd.KV_stratFlags |= KSF_USE_PC_ACK;
	    ghal_crit_leave();
	    return;
	}
	ghal_crit_leave();
    }
    ghal_crit_enter();
    kbd.KV_options |= KO_DOES_LEDS;
    kbd.KV_stratFlags &= (byte) ~KSF_USE_PC_ACK;
    /* (some controllers say the keyboard is disabled when it is not) */
    ccb = (byte) (KbdGetCCB() & ~KCB_DISABLE_KEYBOARD);
    kbd.KV_cmdByte = ccb;
    KbdWriteCmd(KBD_CMD_SET_CCB);
    KbdWriteData((byte) (KCB_XLATE_SCAN_CODES | KCB_INTERRUPT_ENABLE |
			 (ccb & (KCB_XT_KEYBOARD | KCB_AUX_IEN |
				 KCB_SYSTEM_FLAG))));
    ghal_crit_leave();
}

/*
 * KbdResetCommandByte: the command byte as we found it, if it changed
 * (some controllers are too slow to be set when nothing changed).
 */
static void KbdResetCommandByte(void)
{
    byte b = kbd.KV_cmdByte;

    if (!(kbd.KV_stratFlags & KSF_HOTKEY_PENDING) &&
	KbdGetCCB() == kbd.KV_cmdByte)
	return;
    KbdWriteCmd(KBD_CMD_SET_CCB);
    if (kbd.KV_stratFlags & KSF_HOTKEY_PENDING)
	b |= KCB_DISABLE_KEYBOARD;	/* keep it disabled */
    KbdWriteData(b);
}

/* DR_SUSPEND (KbdSuspend, KbdSuspendFar): the 8042 as we found it */
Boolean KbdSuspend(void)
{
    if (!(kbd.KV_stratFlags & KSF_USE_PC_ACK))
	KbdResetCommandByte();
    return FALSE;
}

/* DR_UNSUSPEND (KbdUnsuspend, KbdUnsuspendFar): the 8042 as we want it */
void KbdUnsuspend(void)
{
    if (kbd.KV_stratFlags & KSF_USE_PC_ACK)
	return;
    KbdWriteCmd(KBD_CMD_SET_CCB);
    KbdWriteData((byte) ((kbd.KV_cmdByte & (KCB_XT_KEYBOARD | KCB_AUX_IEN |
					    KCB_SYSTEM_FLAG)) |
			 KCB_XLATE_SCAN_CODES | KCB_INTERRUPT_ENABLE));
}
#else
Boolean KbdSuspend(void)
{
    return FALSE;
}

void KbdUnsuspend(void)
{
}
#endif

/* ---------------------------------------------------------------------
 * DR_INIT, DR_EXIT
 * ------------------------------------------------------------------- */

Boolean KbdInit(void)
{
    word w;
    word n = kbdKeyboardMap.KBM_maxScan;
#ifdef GEOS_HOST_DOS32
    long i;
    byte t;
    volatile byte *bios;
#endif

    if (irq)
	return TRUE;			/* KBD_NESTED_INIT */
    memset(&kbd, 0, sizeof(kbd));
    kbd.KV_outputHandle = 0xffff;	/* no process yet */
    if (n > KBD_NUM_KEYDEFS)
	n = KBD_NUM_KEYDEFS;
    memcpy(kbd.KV_keyDefs, kbdKeyboardMap.KBM_keyDefTab, n * sizeof(KeyDef));
#ifdef GEOS_HOST_DOS32
    CheckControllerType();
    /* the keyboard interrupt (the line is unmasked with it) */
    if (ghal_irq_attach(GHAL_IRQ_HW(SDI_KEYBOARD), KbdInterrupt, NULL,
			&irq) != GHAL_OK) {
	irq = NULL;
	return TRUE;
    }
    kbd.KV_stratFlags |= KSF_HAVE_INT_VEC;
    /* the BIOS's keyboard buffer empty: head = tail */
    bios = (volatile byte *) ghal_dos_ptr(BIOS_DATA_AREA);
    if (bios)
	*(volatile word *) (bios + BIOS_KEYBOARD_BUFFER_HEAD_POINTER) =
	    *(volatile word *) (bios + BIOS_KEYBOARD_BUFFER_TAIL_POINTER);
    CheckKeyboardOption("keyboardDoesLEDs", KO_DOES_LEDS);
    for (i = 0; i < KBD_WAIT_LOOPS &&
	 (ghal_io_in8(KBD_STATUS_PORT) & KSB_INPUT_BUFFER_FULL); i++)
	;
    /* the toggles as the BIOS had them, to the LEDs */
    t = (byte) ((ghal_bios_word(BIOS_KBD_STATE) >>
		 BIOS_KBD_SCROLL_LOCK_OFFSET) & 7);
    kbd.KV_modeIndState = t;
    kbd.KV_toggleState = t;
    SetKbdState(KBD_CMD_SET_LED, t);
    /* the typematic rate only if the init file has one, so users that
     * set it otherwise do not get upset */
    if (!InitFileReadInteger(category, "keyboardTypematic", &w)) {
	kbd.KV_typematicState = (byte) (w & 0x7f);
	SetKbdState(KBD_CMD_SET_TYPEMATIC, kbd.KV_typematicState);
    }
    KbdSetOptions();
    kbd.KV_outputHandle = ImAddMonitor(&kbdMonitor, ML_DRIVER,
				       KbdMonRoutine);
    return FALSE;
#else
    CheckKeyboardOption("keyboardDoesLEDs", KO_DOES_LEDS);
    if (!InitFileReadInteger(category, "keyboardTypematic", &w))
	kbd.KV_typematicState = (byte) (w & 0x7f);
    KbdSetOptions();
    kbd.KV_outputHandle = ImAddMonitor(&kbdMonitor, ML_DRIVER,
				       KbdMonRoutine);
    if (ghal_irq_attach(GHAL_IRQ_INPUT, KbdInputHandler, NULL, &irq) !=
	GHAL_OK) {
	irq = NULL;
	ImRemoveMonitor(&kbdMonitor, MF_REMOVE_IMMEDIATE);
	return TRUE;
    }
    return FALSE;
#endif
}

void KbdExit(void)
{
    kbd.KV_shiftState = 0;		/* no modifiers down */
    KeyboardTrackBiosShift();
#ifdef GEOS_HOST_DOS32
    /* an AT's controller back the way we found it; then the vector (an
     * AMI BIOS gives a spurious interrupt when the command byte is read:
     * ours ignores it, the BIOS's would take it as <Num Lock>) */
    if (!(kbd.KV_stratFlags & KSF_USE_PC_ACK))
	KbdResetCommandByte();
    kbd.KV_stratFlags &= (byte) ~KSF_HAVE_INT_VEC;
#endif
    if (irq)
	ghal_irq_detach(irq);
    irq = NULL;
    ImRemoveMonitor(&kbdMonitor, MF_REMOVE_IMMEDIATE);
}
