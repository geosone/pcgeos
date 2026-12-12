/*
 * keyboardProcess.c -- the keyboard driver's strategy routine and the
 * translation of scan codes into characters (after keyboardProcess.asm:
 * KbdStrategy, KbdInterrupt, KbdSetState, KbdGetState, KbdChangeOutput,
 * KbdXlateScan, ProcessKeyElement, ConvertExtCodes, FindScanCode, ProcessScanCode,
 * HandleExtendedDef, HandleNormalDef, ProcessStateRelease,
 * AccentTranslation).  SBCS; the PC hardware type.
 *
 * As in the asm driver, the "interrupt" (KbdInterrupt, below) only sends
 * scan codes to the output (MSG_IM_KBD_SCAN), and the input manager calls
 * DR_KBD_XLATE_SCAN with each to get the character.  The tables are those
 * of the keyboard map (kbdKeyboardMap, from kmap*.def); the driver keeps
 * the state: modifiers, toggles, the keys that are down, the accent.
 *
 * dos32 has the PC's keyboard as DOS16: KbdInterrupt is the handler of
 * IRQ 1 and reads port 60h; the LEDs and the typematic rate go to the
 * keyboard through a send queue (SetIndicatorState, SetTypematicState,
 * AddToSendQueue), its acknowledges come back in the interrupt; the
 * BIOS's shift and toggle bytes follow ours (KeyboardTrackBios*).  On
 * the other hosts the keys come from ghal_input (KbdInputHandler), and
 * there are no LEDs, no typematic rate (the host repeats keys) and no
 * BIOS.  Not yet: hotkeys (DR_KBD_ADD_HOTKEY, ...; KbdCheckHotkey).
 */
#include "keyboard.h"

#include <string.h>
#include <initfile.h>
#include <ghal.h>
#include <object.h>

KbdVars kbd;

/* SetIndicatorState: the LEDs as kbdModeIndState says */
static void SetIndicatorState(void)
{
    SetKbdState(KBD_CMD_SET_LED,
		(byte) (kbd.KV_modeIndState &
			(TS_CAPSLOCK | TS_NUMLOCK | TS_SCROLLLOCK)));
}

/* SetTypematicState: the delay and repeat rate (kbdTypematicState) */
static void SetTypematicState(void)
{
    SetKbdState(KBD_CMD_SET_TYPEMATIC, kbd.KV_typematicState);
}

static void ClearSticks(void)
{
    kbd.KV_toggleState &= (byte) ~TOGGLE_STICKS;
    kbd.KV_modeIndState &= (byte) ~TOGGLE_STICKS;
}

/* 16-bit scan code to 8 bits; FALSE for an extended shift (ignored) */
static Boolean ConvertExtCodes(word *ax)
{
    byte release = (byte) (*ax & KEY_RELEASE);
    word code = (word) (*ax & ~KEY_RELEASE);
    int i;

    if (code == EXT_LSHIFT_PRESS || code == EXT_RSHIFT_PRESS)
	return FALSE;
    if (code == EXT_LCTRL_PRESS && (kbd.KV_options & KO_SWAP_CTRL))
	code = SCANCODE_CAPS_LOCK;
    for (i = 0; i < KBD_NUM_EXTSCANMAPS; i++)
	if (kbdKeyboardMap.KBM_extScanTab[i].EMD_extScanCode == code) {
	    code = (word) ((code & 0xff00) |
			   kbdKeyboardMap.KBM_extScanTab[i].EMD_mappedScanCode);
	    break;
	}
    *ax = (word) (code | release);
    return TRUE;
}

/* the element of a key that is down, or a free one (*empty), or none */
static KeyDownElement *FindScanCode(byte scan, KeyDownElement **empty)
{
    int i;

    *empty = NULL;
    for (i = 0; i < MAX_KEYS_DOWN; i++) {
	KeyDownElement *e = &kbd.KV_keysDown[i];
	if (e->KDE_scanCode == scan)
	    return e;
	if (!e->KDE_scanCode && !*empty)
	    *empty = e;
    }
    return NULL;
}

/* an accent of the map's accent row; -1 if none */
static int AccentIndex(byte c)
{
    int i;

    for (i = 0; i < KBD_NUM_ACCENTS; i++)
	if (kbdKeyboardMap.KBM_accentTab[0].AD_accentedValue[i] == c)
	    return i;
    return -1;
}

/*
 * HandleExtendedDef: the <ctrl>, <alt> and <ctrl><alt> cases of a key with
 * an extended entry.  TRUE: translated, *ax the character, *ch the
 * modifiers used.  FALSE: *ah and *bh the character sets of the base and
 * shifted case.
 */
static Boolean HandleExtendedDef(const KeyDef *kd, KeyDownElement *elem,
				 word *ax, byte *ah, byte *bh, byte *ch)
{
    const ExtendedDef *ext = &kbdKeyboardMap.KBM_extDefTab[kd->KD_extEntry];
    const byte *bytes = (const byte *) ext;
    word state = (word) (kbd.KV_shiftState | (kbd.KV_toggleState << 8));
    byte bl = 0, cl, c;

    if (state & (SHIFT_KEYS | (TOGGLE_SHIFTSTICK << 8)))
	bl |= EXT_SHIFT_MASK;
    if (state & (CTRL_KEYS | (TOGGLE_CTRLSTICK << 8)))
	bl |= EXT_CTRL_MASK;
    if (state & (ALT_KEYS | (TOGGLE_ALTSTICK << 8)))
	bl |= EXT_ALT_MASK;
    cl = bitTable[bl];
    c = bytes[bl];		/* ctrl .. shiftCtrlAlt from byte 2 on */
    if (bl > EXT_SHIFT_MASK && c) {
	byte set = VC_ISANSI;
	if (ext->EDD_charAccents & cl) {
	    int i = AccentIndex(c);
	    if (i >= 0) {
		kbd.KV_accentPending = c;
		kbd.KV_accentOffset = (byte) i;
		elem->KDE_charFlags |= CF_TEMP_ACCENT;
	    }
	}
	if (ext->EDD_charSysFlags & cl)
	    set = VC_ISCTRL;
	*ch |= kbd.KV_shiftState;
	*ax = (word) ((set << 8) | c);
	return TRUE;
    }
    *ah = (ext->EDD_charSysFlags & EV_KEY) ? 0xff : 0;
    *bh = (ext->EDD_charSysFlags & EV_SHIFT) ? 0xff : 0;
    return FALSE;
}

/* HandleNormalDef: the <alt> value of a key without an extended entry */
static Boolean HandleNormalDef(const KeyDef *kd, byte type, word *ax,
			       byte *ah, byte *bh, byte *ch)
{
    *ah = *bh = (byte) (type >= MIN_VIRTUAL_KEY_TYPE ? 0xff : 0);
    if (kd->KD_keyType & KD_ACCENT)
	*ah = 0xff;
    if (!(kd->KD_keyType & KD_EXTENDED))
	return FALSE;
    if ((kbd.KV_shiftState & CTRL_KEYS) ||
	(kbd.KV_toggleState & TOGGLE_CTRLSTICK))
	return FALSE;
    if (!(kbd.KV_shiftState & ALT_KEYS))
	return FALSE;
    *ch |= ALT_KEYS;
    *ax = (word) ((*ah << 8) | kd->KD_extEntry);
    return TRUE;
}

/* a toggle changed: the LED with it, if the key says so */
static void HandleToggle(const KeyDef *kd, byte bits)
{
    if (kd->KD_keyType & KD_SET_LED) {
	kbd.KV_modeIndState ^= bits;
    KeyboardTrackBiosShift();
	SetIndicatorState();
    }
}

/* a modifier key is down (PSC_CaseShift) */
static void CaseShift(byte bits)
{
    kbd.KV_shiftState |= bits;
    if ((kbd.KV_options & KO_SHIFT_RELEASE) && (bits & SHIFT_KEYS)) {
	/* the European way: <Shift> ends <Caps Lock> */
	kbd.KV_toggleState &= (byte) ~TOGGLE_CAPSLOCK;
	KeyboardTrackBiosToggle();
	kbd.KV_modeIndState &= (byte) ~TOGGLE_CAPSLOCK;
	SetIndicatorState();
    }
}

/*
 * ProcessScanCode: the character of a new press.  Returns it
 * (<CharacterSet><char>); *ch gets the modifiers used to make it.
 */
static word ProcessScanCode(Boolean extended, KeyDownElement *elem,
			    const KeyDef *kd, byte *ch)
{
    byte keyType = kd->KD_keyType;
    byte type = (byte) (keyType & KD_TYPE);
    byte ah = 0, bh = 0, cl = SHIFT_KEYS;
    word ax, bx, t;

    if (extended)
	elem->KDE_charFlags |= CF_EXTENDED;
    *ch = 0;
    if (keyType & KD_STATE_KEY)
	elem->KDE_charFlags |= CF_STATE_KEY;
    if (keyType & KD_EXTENDED) {
	if (HandleExtendedDef(kd, elem, &ax, &ah, &bh, ch)) {
	    ClearSticks();
	    return ax;
	}
    } else if (HandleNormalDef(kd, type, &ax, &ah, &bh, ch))
	return ax;

    ax = (word) ((ah << 8) | kd->KD_char);
    bx = (word) ((bh << 8) | kd->KD_shiftChar);
    switch (type) {
    case KEY_ALPHA:
	if (kbd.KV_toggleState & TOGGLE_CAPSLOCK) {
	    t = ax; ax = bx; bx = t;
	}
	goto shift;
    case KEY_PAD:
	if (!(elem->KDE_charFlags & CF_EXTENDED) &&
	    (kbd.KV_toggleState & TOGGLE_NUMLOCK)) {
	    t = ax; ax = bx; bx = t;
	}
	goto shift;
    case KEY_NONALPHA:
    case KEY_MISC:
    shift:
	if ((kbd.KV_toggleState & TOGGLE_SHIFTSTICK) ||
	    (kbd.KV_shiftState & cl)) {
	    t = ax; ax = bx; bx = t;
	}
	ClearSticks();
	/* the same with and without <Shift>: <Shift> stays a modifier
	 * (<Shift>-space as a shortcut) */
	if (ax != bx)
	    *ch |= cl;
	return ax;
    case KEY_SOLO:
	ClearSticks();
	return (word) ((kd->KD_shiftChar << 8) | kd->KD_char);
    case KEY_SHIFT_STICK:
	if (kd->KD_char == VC_LSHIFT) {
	    kbd.KV_toggleState ^= TOGGLE_SHIFTSTICK;
	    kbd.KV_modeIndState ^= TOGGLE_SHIFTSTICK;
	} else if (kd->KD_char == VC_LCTRL) {
	    kbd.KV_toggleState ^= TOGGLE_CTRLSTICK;
	    kbd.KV_modeIndState ^= TOGGLE_CTRLSTICK;
	} else {
	    kbd.KV_toggleState ^= TOGGLE_ALTSTICK;
	    kbd.KV_modeIndState ^= TOGGLE_ALTSTICK;
	}
	/* FALLTHROUGH */
    case KEY_SHIFT:
	CaseShift(kd->KD_shiftChar);
	return ax;
    case KEY_TOGGLE:
	kbd.KV_toggleState ^= kd->KD_shiftChar;
	KeyboardTrackBiosToggle();
	HandleToggle(kd, kd->KD_shiftChar);
	return ax;
    case KEY_XSHIFT:
	kbd.KV_xState1 |= kd->KD_shiftChar;
	return ax;
    case KEY_XTOGGLE:
	kbd.KV_xState1 ^= kd->KD_shiftChar;
	HandleToggle(kd, kd->KD_shiftChar);
	return ax;
    default:
	return (word) ((0xff << 8) | VC_INVALID_KEY);
    }
}

/* ProcessStateRelease: a modifier or toggle key goes up */
static void ProcessStateRelease(const KeyDef *kd)
{
    byte type = (byte) (kd->KD_keyType & KD_TYPE);
    byte bits = kd->KD_shiftChar;

    if (kbdKeyboardMap.KBM_flags & KCF_KBD_HANDLES_TOGGLES) {
	if (type == KEY_TOGGLE) {
	    kbd.KV_toggleState ^= bits;
	    KeyboardTrackBiosToggle();
	    HandleToggle(kd, bits);
	    return;
	}
	if (type == KEY_XTOGGLE) {
	    kbd.KV_xState1 ^= bits;
	    HandleToggle(kd, bits);
	    return;
	}
    }
    if (type == KEY_SHIFT || type == KEY_SHIFT_STICK) {
	kbd.KV_shiftState &= (byte) ~bits;
	KeyboardTrackBiosShift();
    } else if (type == KEY_XSHIFT)
	kbd.KV_xState1 &= (byte) ~bits;
}

/* AccentTranslation: an accent pending makes the next key accented; an
 * accent key makes one pending */
static void AccentTranslation(KeyDownElement *elem, const KeyDef *kd)
{
    byte pending = kbd.KV_accentPending;
    byte c = (byte) elem->KDE_charValue;
    int i;

    if (pending && (kd->KD_keyType & (KD_ACCENTABLE | KD_ACCENT))) {
	if (c == pending) {		/* the accent twice: the accent */
	    elem->KDE_charValue = (word) ((elem->KDE_charValue & 0xff00) |
					  pending);
	    kbd.KV_accentPending = 0;
	    return;
	}
	for (i = 0; i < KBD_NUM_ACCENTABLES; i++)
	    if (kbdKeyboardMap.KBM_accentables[i] == c)
		break;
	if (i < KBD_NUM_ACCENTABLES) {
	    byte v = kbdKeyboardMap.KBM_accentTab[i].
			AD_accentedValue[kbd.KV_accentOffset];
	    if (v) {
		elem->KDE_charValue = (word) ((elem->KDE_charValue & 0xff00) |
					      v);
		kbd.KV_accentPending = 0;
		return;
	    }
	}
    }
    if (elem->KDE_charFlags & CF_STATE_KEY)
	return;
    /* <Shift> may be down for an accent, nothing else */
    if ((elem->KDE_shiftState & (byte) ~SHIFT_KEYS) ||
	!(kd->KD_keyType & KD_ACCENT)) {
	kbd.KV_accentPending = 0;
	return;
    }
    i = AccentIndex(c);
    if (i >= 0) {
	kbd.KV_accentPending = c;
	kbd.KV_accentOffset = (byte) i;
	elem->KDE_charFlags |= CF_TEMP_ACCENT;
    }
}

/*
 * ProcessKeyElement: put a scan code into the list of keys that are down,
 * making the character on a new press.  NULL for a scan code that is not
 * a key event (an extended shift, a release of a key not down, the list
 * full).
 */
static KeyDownElement *ProcessKeyElement(word ax, const KeyDef **kdp)
{
    KeyDownElement *elem, *empty;
    const KeyDef *kd;
    Boolean extended;
    byte scan, ch;

    if ((ax >> 8) && !ConvertExtCodes(&ax))
	goto error;
    extended = (ax >> 8) != 0;
    scan = (byte) (ax & ~KEY_RELEASE & 0xff);
    if (!scan || scan > kbdKeyboardMap.KBM_maxScan)
	goto error;
    kd = &kbd.KV_keyDefs[scan - 1];
    *kdp = kd;
    elem = FindScanCode(scan, &empty);
    if (elem) {
	if (ax & KEY_RELEASE) {
	    elem->KDE_charFlags = (byte) ((elem->KDE_charFlags &
					   ~(CF_FIRST_PRESS | CF_REPEAT_PRESS))
					  | CF_RELEASE);
	    ProcessStateRelease(kd);
	} else
	    elem->KDE_charFlags = (byte) ((elem->KDE_charFlags &
					   ~CF_FIRST_PRESS) | CF_REPEAT_PRESS);
    } else {
	if ((ax & KEY_RELEASE) || !empty)
	    goto error;
	elem = empty;
	elem->KDE_scanCode = scan;
	elem->KDE_charFlags = CF_FIRST_PRESS;
	elem->KDE_charValue = ProcessScanCode(extended, elem, kd, &ch);
	elem->KDE_shiftState = (byte) (kbd.KV_shiftState & ~ch);
	elem->KDE_toggleState = kbd.KV_toggleState;
	elem->KDE_xState1 = kbd.KV_xState1;
	elem->KDE_xState2 = kbd.KV_xState2;
    }
    kbd.KV_curDownElement = elem;
    return elem;
error:
    kbd.KV_curDownElement = NULL;
    return NULL;
}

/*
 * KbdXlateScan (DR_KBD_XLATE_SCAN): returns di = MSG_META_KBD_CHAR with
 * cx = character, dl = CharFlags, dh = ShiftState, bp low = ToggleState,
 * bp high = scan code; al = 1 if there is a character.  A state key held
 * down (repeat) gives none.
 */
Boolean KbdXlateScan(word scan, DriverRegs *r)
{
    const KeyDef *kd = NULL;
    KeyDownElement *elem = ProcessKeyElement(scan, &kd);
    byte flags;

    r->DR_ax &= ~0xffu;			/* al = 0: no data */
    if (!elem)
	return FALSE;
    if ((elem->KDE_charFlags & CF_FIRST_PRESS) &&
	!(elem->KDE_charFlags & CF_TEMP_ACCENT))
	AccentTranslation(elem, kd);
    flags = elem->KDE_charFlags;
    r->DR_cx = elem->KDE_charValue;
    r->DR_dx = (word) ((elem->KDE_shiftState << 8) | flags);
    r->DR_bp = (word) ((elem->KDE_scanCode << 8) | elem->KDE_toggleState);
    r->DR_si = 0;
    if (flags & CF_RELEASE)
	elem->KDE_scanCode = 0;		/* the element is free */
    if ((flags & CF_STATE_KEY) && (flags & CF_REPEAT_PRESS))
	return FALSE;
    r->DR_di = IM_META_KBD_CHAR;
    r->DR_ax |= 1;			/* MF_DATA */
    return FALSE;
}

/* KbdMonRoutine: the scan codes in the input manager's chain */
byte KbdMonRoutine(Monitor *mon, ImEvent *ev)
{
    DriverRegs r;

    (void) mon;
    if (ev->IE_message != MSG_IM_KBD_SCAN)
	return MF_DATA;
    memset(&r, 0, sizeof(r));
    KbdXlateScan(ev->IE_cx, &r);
    if (!(r.DR_ax & MF_DATA))
	return 0;			/* used up */
    ev->IE_message = (Message) r.DR_di;
    ev->IE_cx = (word) r.DR_cx;
    ev->IE_dx = (word) r.DR_dx;
    ev->IE_bp = (word) r.DR_bp;
    ev->IE_si = (Handle) r.DR_si;
    return (byte) (r.DR_ax & (MF_DATA | MF_MORE_TO_DO));
}

/* KbdSetState (DR_KBD_SET_KBD_STATE) */
static void KbdSetState(DriverRegs *r)
{
    byte ah = (byte) (r->DR_ax >> 8);
    byte cl = (byte) r->DR_cx, ch = (byte) (r->DR_cx >> 8);

    if (ah & KSF_NEW_PROCESS)
	kbd.KV_outputHandle = (Handle) r->DR_bx;
    if (ah & KSF_NEW_INDICATOR) {
	byte diff = (byte) (cl ^ kbd.KV_modeIndState);
	kbd.KV_modeIndState = cl;
	kbd.KV_toggleState ^= diff;
	SetIndicatorState();
    }
    if (ah & KSF_NEW_TYPEMATIC) {
	kbd.KV_typematicState = ch;
	SetTypematicState();
    }
}

/* KbdGetState (DR_KBD_GET_KBD_STATE) */
static void KbdGetState(DriverRegs *r)
{
    r->DR_ax = (word) ((kbd.KV_toggleState << 8) | kbd.KV_shiftState);
    r->DR_bx = kbd.KV_outputHandle;
    r->DR_cx = (word) ((kbd.KV_xState2 << 8) | kbd.KV_xState1);
    r->DR_dx = (word) ((kbd.KV_typematicState << 8) | kbd.KV_modeIndState);
    r->DR_esSi = kbd.KV_curDownElement;
}

static Boolean KbdStrategy(word function, DriverRegs *r)
{
    Handle old;

    switch (function) {
    case DR_INIT:
	return KbdInit();
    case DR_EXIT:
	KbdExit();
	return FALSE;
    case DR_SUSPEND:
	return KbdSuspend();
    case DR_UNSUSPEND:
	KbdUnsuspend();
	return FALSE;
    case DR_KBD_GET_KBD_STATE:
	KbdGetState(r);
	return FALSE;
    case DR_KBD_SET_KBD_STATE:
	KbdSetState(r);
	return FALSE;
    case DR_KBD_XLATE_SCAN:
	return KbdXlateScan((word) r->DR_cx, r);
    case DR_KBD_CHANGE_OUTPUT:
	old = kbd.KV_outputHandle;
	kbd.KV_outputHandle = (Handle) r->DR_bx;
	r->DR_bx = old;
	return FALSE;
    case DR_KBD_CHECK_SHORTCUT:
	return KbdCheckShortcut(r);
    case DR_KBD_MAP_KEY:
	KbdMapKey(r->DR_dsSi, (byte) r->DR_ax);
	return FALSE;
    case DR_KBD_PASS_HOTKEY:
    case DR_KBD_CANCEL_HOTKEY:
	return FALSE;
    default:
	/* hotkeys: not yet */
	return TRUE;
    }
}

/*
 * An extended driver, as the asm (keyboardGeode.def): the device table
 * (KbdExtendedInfoSeg, the name of the keyboard map) is DriverDevices,
 * in the geode's own file made by CMake (geos_keyboard); the kernel makes
 * the resource of it (CInclude/geosdriver.h).  As the asm, the driver
 * has no DRE_TEST_DEVICE or DRE_SET_DEVICE.
 */
DriverExtendedInfoStruct DriverTable = {
    { DRIVER_STRATEGY(KbdStrategy), DA_HAS_EXTENDED_INFO, DRIVER_TYPE_INPUT },
    0
};

/* ---------------------------------------------------------------------
 * The keyboard "interrupt" (KbdInterrupt, HARDWARE_TYPE PC).
 *
 * DOS16 read scan codes from port 60h.  Here the host's key events come
 * from ghal_input as HID usages (page 7); they become the scan codes of
 * set 1 the 8042 gave, with the 0xe0 extension for the keys of the
 * extended keyboard, so the keyboard maps work unchanged.  Each goes to
 * the output as MSG_IM_KBD_SCAN (cx = extension << 8 | code, 0x80 on a
 * release), queued, as from the interrupt.
 *
 * Not yet: hotkeys (KbdCheckHotkey).
 * ------------------------------------------------------------------- */

/* HID keyboard usage -> set 1 scan code; 0x100 = with 0xe0 */
#define E0(c)	(0x100 | (c))
static const word hidToScan[0xe8] = {
    /* 0x00 */ 0, 0, 0, 0, 0x1e, 0x30, 0x2e, 0x20,
    /* 0x08 */ 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26,
    /* 0x10 */ 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14,
    /* 0x18 */ 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c, 0x02, 0x03,
    /* 0x20 */ 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b,
    /* 0x28 */ 0x1c, 0x01, 0x0e, 0x0f, 0x39, 0x0c, 0x0d, 0x1a,
    /* 0x30 */ 0x1b, 0x2b, 0x2b, 0x27, 0x28, 0x29, 0x33, 0x34,
    /* 0x38 */ 0x35, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40,
    /* 0x40 */ 0x41, 0x42, 0x43, 0x44, 0x57, 0x58, E0(0x37), 0x46,
    /* 0x48 */ 0, E0(0x52), E0(0x47), E0(0x49), E0(0x53), E0(0x4f),
	       E0(0x51), E0(0x4d),
    /* 0x50 */ E0(0x4b), E0(0x50), E0(0x48), 0x45, E0(0x35), 0x37, 0x4a,
	       0x4e,
    /* 0x58 */ E0(0x1c), 0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47,
    /* 0x60 */ 0x48, 0x49, 0x52, 0x53, 0x56, E0(0x5d), 0, 0,
    /* 0x68 */ [0xe0] = 0x1d, 0x2a, 0x38, E0(0x5b), E0(0x1d), 0x36,
	       E0(0x38), E0(0x5c)
};
#define HID_PAUSE	0x48

/* send a scan code to the output (KINT_ScanCode) */
void KbdScanEvent(word scan)
{
    IMKbdScanParams p;

    if (kbd.KV_outputHandle == 0xffff || !kbd.KV_outputHandle)
	return;				/* no recipient */
    p.IMKS_scanCode = scan;
    p.IMKS_dx = 0;
    p.IMKS_bp = 0;
    p.IMKS_driver = 0;
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(kbd.KV_outputHandle, 0),
		 MSG_IM_KBD_SCAN, &p, sizeof(p), NULL, 0);
}

/* the GHAL_IRQ_INPUT handler: the keyboard's events, as an interrupt */
void KbdInputHandler(void *ctx)
{
    ghal_input_event e;
    word s, release;

    (void) ctx;
    while (ghal_input_read(GHAL_INPUT_KEYBOARD, &e)) {
	if (e.page != GHAL_HID_PAGE_KEYBOARD)
	    continue;
	release = e.value ? 0 : KEY_RELEASE;
	if (e.usage == HID_PAUSE) {
	    /* <Pause> gives e1 1d 45 e1 9d c5 on the press, nothing on
	     * the release: <ext-ctrl><Num Lock> */
	    if (!release) {
		KbdScanEvent(0xe11d);
		KbdScanEvent(0x0045);
		KbdScanEvent(0xe19d);
		KbdScanEvent(0x00c5);
	    }
	    continue;
	}
	if (e.usage >= sizeof(hidToScan) / sizeof(hidToScan[0]))
	    continue;
	s = hidToScan[e.usage];
	if (!s)
	    continue;
	KbdScanEvent((word) (((s & 0x100) ? 0xe000 : 0) | (s & 0xff) |
			     release));
    }
}

#ifdef GEOS_HOST_DOS32
/* ---------------------------------------------------------------------
 * The PC's keyboard (HARDWARE_TYPE PC, dos32)
 * ------------------------------------------------------------------- */

/*
 * KbdInterrupt: the handler of IRQ 1 (GHAL_IRQ_HW(1); the GHAL sends the
 * end of interrupt).  A byte of port 60h is a scan code, sent to the
 * output as MSG_IM_KBD_SCAN with the extension byte before it (0xe0
 * ..., KbdExtendedScanCodes of the map) in the high byte; or, while the
 * send queue is busy, the keyboard's acknowledge (the next byte of the
 * queue goes out) or its request to send the last one again.
 *
 * An AT's interrupt without a byte (an IBM PS/2 model 40SX's BIOS makes
 * one) only empties the data port.  A scan code the map does not know
 * went to the previous handler in DOS16; the GHAL does not chain, so it
 * is dropped.  The XT's acknowledge is a strobe of port 61h's high bit.
 */
void KbdInterrupt(void *ctx)
{
    byte al, ext;
    int i;

    (void) ctx;
    if (!(kbd.KV_stratFlags & KSF_USE_PC_ACK) &&
	!(ghal_io_in8(KBD_STATUS_PORT) & KSB_OUTPUT_BUFFER_FULL)) {
	(void) ghal_io_in8(KBD_DATA_PORT);
	return;
    }
    al = ghal_io_in8(KBD_DATA_PORT);
    if (al == KBD_RESP_OVERRUN)
	goto done;
    if (al >= KBD_RESP_ACK && (kbd.KV_stratFlags & KSF_SENDING)) {
	if (al != KBD_RESP_RESEND) {
	    /* acknowledged: the queue moves up */
	    if (--kbd.KV_sqSize == 0) {
		kbd.KV_stratFlags &= (byte) ~KSF_SENDING;
		goto done;
	    }
	    memmove(kbd.KV_sendQueue, kbd.KV_sendQueue + 1,
		    SEND_QUEUE_SIZE - 1);
	}
	ghal_io_out8(KBD_DATA_PORT, kbd.KV_sendQueue[0]);
	goto done;
    }
    for (i = 0; i < KBD_NUM_EXTSCANCODES; i++)
	if (al == kbdKeyboardMap.KBM_extScanCodes[i]) {
	    kbd.KV_scanExtension = al;
	    goto done;
	}
    ext = kbd.KV_scanExtension;
    if (!ext && (al & ~KEY_RELEASE) >= kbdKeyboardMap.KBM_maxScan)
	goto done;			/* DOS16: to the previous handler */
    kbd.KV_scanExtension = 0;
    KbdScanEvent((word) ((ext << 8) | al));
done:
    if (kbd.KV_stratFlags & KSF_USE_PC_ACK) {
	byte b = ghal_io_in8(KBD_PC_CTRL_PORT);
	ghal_io_out8(KBD_PC_CTRL_PORT, (byte) (b | KBD_ACKNOWLEDGE));
	ghal_io_out8(KBD_PC_CTRL_PORT, b);
    }
}

/*
 * AddToSendQueue: a byte for the keyboard; the first goes out at once,
 * the others as the acknowledges come in.  FALSE if the queue is full.
 * With the interrupts off.
 */
static Boolean AddToSendQueue(byte b)
{
    if (kbd.KV_sqSize == SEND_QUEUE_SIZE)
	return FALSE;
    kbd.KV_sendQueue[kbd.KV_sqSize] = b;
    if (!kbd.KV_sqSize++) {
	kbd.KV_stratFlags |= KSF_SENDING;
	ghal_io_out8(KBD_DATA_PORT, b);
    }
    return TRUE;
}

/* SetKbdState: a command and its byte to the keyboard, if it can take
 * them (an XT only with keyboardDoesLEDs) */
void SetKbdState(byte cmd, byte data)
{
    if (!(kbd.KV_options & KO_DOES_LEDS))
	return;
    ghal_crit_enter();
    AddToSendQueue(cmd);
    AddToSendQueue(data);
    ghal_crit_leave();
}

static volatile byte *BiosData(void)
{
    return (volatile byte *) ghal_dos_ptr(BIOS_DATA_AREA);
}

/*
 * KeyboardTrackBiosShift: the BIOS's shift bits (BiosKbdState,
 * BiosAltKbdState) as our kbdShiftState, so a DOS program run from GEOS
 * and the BIOS after GEOS see the modifiers that are down.
 */
void KeyboardTrackBiosShift(void)
{
    volatile byte *bios = BiosData();
    word ax;
    byte bh, bl = kbd.KV_shiftState;

    if (!bios)
	return;
    ax = (word) (*(volatile word *) (bios + BIOS_KBD_STATE) &
		 ~(BKS_LEFT_ALT | BKS_LEFT_CTRL | BKS_ALT_ACTIVE |
		   BKS_CTRL_ACTIVE | BKS_LEFT_SHIFT | BKS_RIGHT_SHIFT));
    bh = (byte) (bios[BIOS_ALT_KBD_STATE] &
		 ~(BAKS_RIGHT_ALT | BAKS_RIGHT_CTRL));
    if (bl & ALT_KEYS) {
	ax |= BKS_ALT_ACTIVE;
	if (bl & LALT)
	    ax |= BKS_LEFT_ALT;
	if (bl & RALT)
	    bh |= BAKS_RIGHT_ALT;
    }
    if (bl & CTRL_KEYS) {
	ax |= BKS_CTRL_ACTIVE;
	if (bl & LCTRL)
	    ax |= BKS_LEFT_CTRL;
	if (bl & RCTRL)
	    bh |= BAKS_RIGHT_CTRL;
    }
    ax |= (bl >> 2) & 3;		/* the shifts: the same two bits */
    *(volatile word *) (bios + BIOS_KBD_STATE) = ax;
    bios[BIOS_ALT_KBD_STATE] = bh;
}

/* KeyboardTrackBiosToggle: the BIOS's toggle bits as our kbdToggleState */
void KeyboardTrackBiosToggle(void)
{
    volatile byte *bios = BiosData();

    if (!bios)
	return;
    bios[BIOS_KBD_STATE] = (byte) ((bios[BIOS_KBD_STATE] &
				    ~(BKS_CAPS_LOCK_ACTIVE |
				      BKS_NUM_LOCK_ACTIVE |
				      BKS_SCROLL_LOCK_ACTIVE)) |
				   (kbd.KV_toggleState <<
				    BIOS_KBD_SCROLL_LOCK_OFFSET));
}
#else
/* no keyboard of our own: no LEDs, no typematic rate, no BIOS */
void SetKbdState(byte cmd, byte data)
{
    (void) cmd;
    (void) data;
}

void KeyboardTrackBiosShift(void)
{
}

void KeyboardTrackBiosToggle(void)
{
}
#endif
