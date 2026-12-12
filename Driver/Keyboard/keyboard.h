/*
 * keyboard.h -- the C keyboard driver: constants of keyboardGeode.def and
 * keyboardConstant.def, the variables of keyboardVariable.def.
 *
 * The C driver (keyboardProcess.c, keyboardInit.c) keeps the asm driver's
 * design: the "interrupt" turns key events into PC scan codes (set 1, as
 * the 8042 gave them) and sends them to the output as MSG_IM_KBD_SCAN;
 * DR_KBD_XLATE_SCAN turns a scan code into a character with the keyboard
 * map (kmap*.def, made C by Tools/kmapgen).  On dos32 the scan codes come
 * from the keyboard controller (IRQ 1, port 60h) as in DOS16; on the
 * other hosts the key events come from ghal_input (HID usages) and are
 * turned into scan codes.  SBCS.
 */
#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <geos.h>
#include <char.h>
#include <input.h>
#include <localize.h>
#include <Internal/kbdMap.h>
#include <Internal/kbdDr.h>
#include <Internal/im.h>
#include <geosdriver.h>

/* keyboardGeode.def */
#define TOGGLE_CAPSLOCK		TS_CAPSLOCK
#define TOGGLE_NUMLOCK		TS_NUMLOCK
#define TOGGLE_SCROLLLOCK	TS_SCROLLLOCK
#define TOGGLE_SHIFTSTICK	TS_SHIFTSTICK
#define TOGGLE_CTRLSTICK	TS_CTRLSTICK
#define TOGGLE_ALTSTICK		TS_ALTSTICK
#define TOGGLE_FNCTSTICK	TS_FNCTSTICK
#define TOGGLE_STICKS		(TOGGLE_SHIFTSTICK | TOGGLE_CTRLSTICK | \
				 TOGGLE_ALTSTICK | TOGGLE_FNCTSTICK)

#define LALT		SS_LALT
#define RALT		SS_RALT
#define LCTRL		SS_LCTRL
#define RCTRL		SS_RCTRL
#define LSHIFT		SS_LSHIFT
#define RSHIFT		SS_RSHIFT
#define FIREBUTTON1	SS_FIRE_BUTTON_1
#define FIREBUTTON2	SS_FIRE_BUTTON_2
#define LFUNCT		SS_FIRE_BUTTON_1
#define RFUNCT		SS_FIRE_BUTTON_2

#define ALT_KEYS	(LALT | RALT)
#define CTRL_KEYS	(LCTRL | RCTRL)
#define SHIFT_KEYS	(LSHIFT | RSHIFT)

/* keyboardConstant.def */
#define SCANCODE_LEFT_CTRL	0x1d
#define SCANCODE_CAPS_LOCK	0x3a
#define SCANCODE_RIGHT_ALT	0x76

/* KeyboardOptions */
#define KO_FORCE_XT		0x40
#define KO_FORCE_AT		0x20
#define KO_DOES_LEDS		0x10
#define KO_ALT_GR		0x04
#define KO_SHIFT_RELEASE	0x02
#define KO_SWAP_CTRL		0x01

/* KbdStratFlags */
#define KSF_ALL_HOTKEY		0x20
#define KSF_HOTKEY_PENDING	0x10
#define KSF_HAVE_HOTKEY		0x08
#define KSF_HAVE_INT_VEC	0x04
#define KSF_USE_PC_ACK		0x02	/* acknowledge by hand (PC, XT) */
#define KSF_SENDING		0x01	/* sending kbdSendQueue to the keyboard */

/* the PC's keyboard controller (HARDWARE_TYPE PC, dos32) */
#define ICMASKPORT		0x21
#define SDI_KEYBOARD		1
#define KBD_DATA_PORT		0x60
#define KBD_PC_CTRL_PORT	0x61
#define KBD_STATUS_PORT		0x64
#define KBD_COMMAND_PORT	0x64
#define KBD_ACKNOWLEDGE		0x80	/* XP61_KBD_STROBE */
#define KSB_OUTPUT_BUFFER_FULL	0x01
#define KSB_INPUT_BUFFER_FULL	0x02
/* KbdCommandBits */
#define KCB_XLATE_SCAN_CODES	0x40
#define KCB_XT_KEYBOARD		0x20
#define KCB_DISABLE_KEYBOARD	0x10
#define KCB_SYSTEM_FLAG		0x04
#define KCB_AUX_IEN		0x02
#define KCB_INTERRUPT_ENABLE	0x01
#define KBD_CMD_GET_CCB		0x20
#define KBD_CMD_SET_CCB		0x60
#define KBD_CMD_DISABLE_INTERFACE 0xad
#define KBD_CMD_ENABLE_INTERFACE 0xae
#define KBD_CMD_SET_LED		0xed
#define KBD_CMD_SET_TYPEMATIC	0xf3
#define KBD_RESP_ACK		0xfa
#define KBD_RESP_RESEND		0xfe
#define KBD_RESP_OVERRUN	0x00
#define SEND_QUEUE_SIZE		8
/* the BIOS data area: BiosKbdState, BiosAltKbdState, the buffer */
#define BIOS_DATA_AREA		0x400	/* linear; the offsets below are in it */
#define BIOS_KBD_STATE		0x17
#define BIOS_ALT_KBD_STATE	0x97
#define BIOS_KEYBOARD_BUFFER_HEAD_POINTER 0x1a
#define BIOS_KEYBOARD_BUFFER_TAIL_POINTER 0x1c
#define BIOS_KBD_SCROLL_LOCK_OFFSET 4
#define BKS_RIGHT_SHIFT		0x0001
#define BKS_LEFT_SHIFT		0x0002
#define BKS_CTRL_ACTIVE		0x0004
#define BKS_ALT_ACTIVE		0x0008
#define BKS_SCROLL_LOCK_ACTIVE	0x0010
#define BKS_NUM_LOCK_ACTIVE	0x0020
#define BKS_CAPS_LOCK_ACTIVE	0x0040
#define BKS_LEFT_CTRL		0x0100
#define BKS_LEFT_ALT		0x0200
#define BAKS_RIGHT_CTRL		0x04
#define BAKS_RIGHT_ALT		0x08

#define EXT_LSHIFT_PRESS	0xe02a
#define EXT_RSHIFT_PRESS	0xe036
#define EXT_LCTRL_PRESS		0xe11d

#define MAX_KEYS_DOWN		12
#define KEY_RELEASE		0x80

typedef struct {
    word	KDE_charValue;		/* <CharacterSet><char> */
    byte	KDE_charFlags;		/* CharFlags */
    byte	KDE_shiftState;		/* ShiftState */
    byte	KDE_toggleState;	/* ToggleState */
    byte	KDE_scanCode;		/* 0: the element is free */
    byte	KDE_xState1;
    byte	KDE_xState2;
} KeyDownElement;

/* keyboardVariable.def */
typedef struct {
    Handle		KV_outputHandle;	/* gets MSG_IM_KBD_SCAN: the IM */
    byte		KV_shiftState;		/* ShiftState */
    byte		KV_toggleState;		/* ToggleState */
    byte		KV_xState1, KV_xState2;
    byte		KV_modeIndState;	/* LEDs */
    byte		KV_typematicState;	/* KbdTypematics */
    byte		KV_options;		/* KeyboardOptions */
    byte		KV_accentPending;	/* accent char, 0 if none */
    byte		KV_accentOffset;	/* its index in the table */
    KeyDownElement	*KV_curDownElement;
    KeyDownElement	KV_keysDown[MAX_KEYS_DOWN];
    /* the map's KeyDefs, writable (the options change them) */
    KeyDef		KV_keyDefs[KBD_NUM_KEYDEFS];
    /* the PC hardware (HARDWARE_TYPE PC): dos32 only */
    byte		KV_stratFlags;		/* KbdStratFlags */
    byte		KV_cmdByte;		/* the 8042's command byte we found */
    byte		KV_scanExtension;	/* 0xe0 ... before the code, or 0 */
    byte		KV_sqSize;		/* bytes in KV_sendQueue */
    byte		KV_sendQueue[SEND_QUEUE_SIZE];
} KbdVars;

extern KbdVars kbd;
/* the keyboard map, generated from kmap*.def */
extern const KeyboardMap kbdKeyboardMap;

/* keyboardProcess.c */
Boolean KbdXlateScan(word scan, DriverRegs *r);
byte KbdMonRoutine(Monitor *mon, ImEvent *ev);
void KbdScanEvent(word scan);
/* keyboardInit.c */
Boolean KbdInit(void);
void KbdExit(void);
/* the HID key events of ghal_input as scan codes (KbdInterrupt,
 * keyboardProcess.c) */
void KbdInputHandler(void *ctx);
/* dos32: the handler of IRQ 1, as KbdInterrupt read port 60h */
void KbdInterrupt(void *ctx);
/* the LEDs and the typematic rate to the keyboard (SetKbdState: a no-op
 * where the host has the keyboard) */
void SetKbdState(byte cmd, byte data);
void KeyboardTrackBiosShift(void);
void KeyboardTrackBiosToggle(void);

/* keyboardVariable.c (keyboardVariable.def) */
extern Monitor kbdMonitor;
extern const byte bitTable[8];

/* keyboardUtils.c */
Boolean KbdCheckShortcut(DriverRegs *r);
/* DR_KBD_MAP_KEY: the characters of the key of the scan code */
void KbdMapKey(KeyMapStruct *m, byte scan);

/* keyboardProcess.c and keyboardInit.c */
extern const char category[];
Boolean CheckKeyboardOption(const char *key, byte option);
void KbdSetOptions(void);
Boolean KbdSuspend(void);
void KbdUnsuspend(void);

#endif /* KEYBOARD_H */
