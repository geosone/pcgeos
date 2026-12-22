/*
 * bsmixer.c -- the mixer chip of the board (the C port of bsmixer.asm):
 * the settings ("values": a slider, a group of items or of switches)
 * the chip has, by the DSP's version, and reading and writing them.
 *
 * The values are in tables (valTab*) of MixVal per DSP version: 4.xx
 * (the SB16's mixer: 17 values, subTab1745), 3.01 - 4.00 (the Pro's:
 * 9), 2.00 (4), older (4, all on the master register) and each token
 * (BSMX_TOKEN_* of mixlib.goh) has its own place in the table and its
 * mixer registers (two for a stereo value: left, right) with the bits
 * of the value in them.  The registers of the functions, as in the asm:
 *
 *   BSMixerGetCap	out DR_cx the number of values, DR_dx the DSP's
 *			version
 *   BSMixerGetValue	DR_dx token; out DR_ax the value (low byte: the
 *			left one, high byte: the right one); carry if
 *			there is no such token
 *   BSMixerSetValue	DR_dx token (0: reset the chip), DR_ax low byte
 *			the left value, high byte the right one
 *   BSMixerSetDefault	nothing
 *   BSMixerTokenToText	DR_farPtr (the asm: ax:bx) the buffer, DR_cx the
 *			token; its text into it
 *   BSMixerSpecValue	DR_dx the value's number (0 ...); out DR_ax its
 *			range, DR_bx its token, DR_cx type (low byte) and
 *			slider number (high byte), DR_dx target (low byte)
 *			and visible/stereo flags (high byte); carry if
 *			there is none
 *   BSMixerGetSubToken	DR_dx identifier (the n'th bit: the n'th sub
 *			token), DR_cx token; out DR_ax the sub token or 0
 *
 * Kept as the asm had them: the values are looked up among the first
 * bsMixerValMax (the count of BSMixerGetCap, 1 before it) only; a
 * reset (token 0) writes the chip's register 0 with the low bit of
 * DR_ax; the texts are those of the asm (two tokens).
 *
 * Not kept: the asm counted the values up to a zero token; only the
 * Pro's table (valTabEnd) had one, the tables of the SB16 and the
 * others (no end mark) went on into their table of sub tokens, so that
 * an SB16 had 18 values and the last of them was nonsense.  All tables
 * end with a zero token here.
 */
#include "bsd8st.h"
#include <timer.h>

#define BSMX_TOKEN_MASTER	1
#define BSMX_TOKEN_MIDI		2
#define BSMX_TOKEN_CD		3
#define BSMX_TOKEN_VOICE	4
#define BSMX_TOKEN_LINE		5
#define BSMX_TOKEN_MIC		6
#define BSMX_TOKEN_SPEAKER	7
#define BSMX_TOKEN_TREBLE	8
#define BSMX_TOKEN_BASS		9
#define BSMX_TOKEN_IN_FLT	10
#define BSMX_TOKEN_LOWPASS	11
#define BSMX_TOKEN_INP_SRC	12
#define BSMX_TOKEN_OUT_MX_SW	15
#define BSMX_TOKEN_IN_MX_SW_L	16
#define BSMX_TOKEN_IN_MX_SW_R	17
#define BSMX_TOKEN_IN_GAIN_L	18
#define BSMX_TOKEN_IN_GAIN_R	19
#define BSMX_TOKEN_OUT_GAIN_L	20
#define BSMX_TOKEN_OUT_GAIN_R	21
#define BSMX_TOKEN_AGC		22
#define BSMX_TOKEN_LINE_L	25
#define BSMX_TOKEN_LINE_R	26
#define BSMX_TOKEN_CD_L		27
#define BSMX_TOKEN_CD_R		28
#define BSMX_TOKEN_MIDI_L	23
#define BSMX_TOKEN_MIDI_R	24
#define BSMX_TOKEN_GAIN_0	29
#define BSMX_TOKEN_GAIN_1	30
#define BSMX_TOKEN_GAIN_2	31
#define BSMX_TOKEN_GAIN_3	32
#define BSMX_TOKEN_OFF		33
#define BSMX_TOKEN_ON		34

#define VAL_TYPE_SLIDER		1
#define VAL_TYPE_ITEM		2
#define VAL_TYPE_BOOL		3

/* a value: token, range, type / slider number / target, visible and
 * stereo (C0h, 80h: one for the left, one for the right), the registers
 * and bit masks of the left and (if the register is not 0) the right
 * channel (12 bytes) */
typedef struct {
    word token, range;
    byte type, sliderNum, target;
    byte visible;
    byte off1, mask1, off2, mask2;
} MixVal;

/* a value's sub tokens: its token and 8 tokens (18 bytes) */
typedef struct {
    word token;
    word sub[8];
} MixSub;

#define VAL_END		{ 0 }
#define SUB_END		{ 0 }

static const MixVal valTab1745[] = {
    { BSMX_TOKEN_MASTER, 255, 1, 0, 1, 0xc0, 0x30, 0xf8, 0x31, 0xf8 },
    { BSMX_TOKEN_MIDI, 255, 1, 1, 1, 0xc0, 0x34, 0xf8, 0x35, 0xf8 },
    { BSMX_TOKEN_VOICE, 255, 1, 2, 1, 0xc0, 0x32, 0xf8, 0x33, 0xf8 },
    { BSMX_TOKEN_CD, 255, 1, 3, 1, 0xc0, 0x36, 0xf8, 0x37, 0xf8 },
    { BSMX_TOKEN_LINE, 255, 1, 4, 1, 0xc0, 0x38, 0xf8, 0x39, 0xf8 },
    { BSMX_TOKEN_MIC, 255, 1, 5, 1, 0x80, 0x3a, 0xf8, 0, 0 },
    { BSMX_TOKEN_SPEAKER, 255, 1, 6, 1, 0x00, 0x3b, 0xc0, 0, 0 },
    { BSMX_TOKEN_BASS, 255, 1, 7, 1, 0xc0, 0x46, 0xf0, 0x47, 0xf0 },
    { BSMX_TOKEN_TREBLE, 255, 1, 8, 1, 0xc0, 0x44, 0xf0, 0x45, 0xf0 },
    /* output mixer switches (sources of the output) */
    { BSMX_TOKEN_OUT_MX_SW, 5, 3, 9, 3, 0x80, 0x3c, 0x1f, 0, 0 },
    /* input mixer switches left and right (sources of the recording) */
    { BSMX_TOKEN_IN_MX_SW_L, 7, 3, 10, 2, 0x80, 0x3d, 0x7f, 0, 0 },
    { BSMX_TOKEN_IN_MX_SW_R, 7, 3, 11, 2, 0x80, 0x3e, 0x7f, 0, 0 },
    { BSMX_TOKEN_IN_GAIN_L, 4, 2, 12, 2, 0x80, 0x3f, 0xc0, 0, 0 },
    { BSMX_TOKEN_IN_GAIN_R, 4, 2, 13, 2, 0x80, 0x40, 0xc0, 0, 0 },
    { BSMX_TOKEN_OUT_GAIN_L, 4, 2, 14, 3, 0x80, 0x41, 0xc0, 0, 0 },
    { BSMX_TOKEN_OUT_GAIN_R, 4, 2, 15, 3, 0x80, 0x42, 0xc0, 0, 0 },
    { BSMX_TOKEN_AGC, 2, 2, 16, 2, 0x80, 0x43, 0x01, 0, 0 },
    VAL_END
};

static const MixSub subTab1745[] = {
    { BSMX_TOKEN_OUT_MX_SW, { BSMX_TOKEN_MIC, BSMX_TOKEN_CD_R,
			      BSMX_TOKEN_CD_L, BSMX_TOKEN_LINE_R,
			      BSMX_TOKEN_LINE_L, 0, 0, 0 } },
    { BSMX_TOKEN_IN_MX_SW_L, { BSMX_TOKEN_MIC, BSMX_TOKEN_CD_R,
			       BSMX_TOKEN_CD_L, BSMX_TOKEN_LINE_R,
			       BSMX_TOKEN_LINE_L, BSMX_TOKEN_MIDI_R,
			       BSMX_TOKEN_MIDI_L, 0 } },
    { BSMX_TOKEN_IN_MX_SW_R, { BSMX_TOKEN_MIC, BSMX_TOKEN_CD_R,
			       BSMX_TOKEN_CD_L, BSMX_TOKEN_LINE_R,
			       BSMX_TOKEN_LINE_L, BSMX_TOKEN_MIDI_R,
			       BSMX_TOKEN_MIDI_L, 0 } },
    { BSMX_TOKEN_IN_GAIN_L, { BSMX_TOKEN_GAIN_0, BSMX_TOKEN_GAIN_1,
			      BSMX_TOKEN_GAIN_2, BSMX_TOKEN_GAIN_3,
			      0, 0, 0, 0 } },
    { BSMX_TOKEN_IN_GAIN_R, { BSMX_TOKEN_GAIN_0, BSMX_TOKEN_GAIN_1,
			      BSMX_TOKEN_GAIN_2, BSMX_TOKEN_GAIN_3,
			      0, 0, 0, 0 } },
    { BSMX_TOKEN_OUT_GAIN_L, { BSMX_TOKEN_GAIN_0, BSMX_TOKEN_GAIN_1,
			       BSMX_TOKEN_GAIN_2, BSMX_TOKEN_GAIN_3,
			       0, 0, 0, 0 } },
    { BSMX_TOKEN_OUT_GAIN_R, { BSMX_TOKEN_GAIN_0, BSMX_TOKEN_GAIN_1,
			       BSMX_TOKEN_GAIN_2, BSMX_TOKEN_GAIN_3,
			       0, 0, 0, 0 } },
    { BSMX_TOKEN_AGC, { BSMX_TOKEN_ON, BSMX_TOKEN_OFF, 0, 0, 0, 0, 0, 0 } },
    { BSMX_TOKEN_LOWPASS, { BSMX_TOKEN_ON, BSMX_TOKEN_OFF, 0, 0, 0, 0, 0,
			    0 } },
    SUB_END
};

static const MixVal valTab1345[] = {
    { BSMX_TOKEN_MASTER, 255, 1, 0, 1, 0xc0, 0x22, 0xe0, 0x22, 0x0e },
    { BSMX_TOKEN_MIDI, 255, 1, 1, 1, 0xc0, 0x26, 0xe0, 0x26, 0x0e },
    { BSMX_TOKEN_VOICE, 255, 1, 2, 1, 0xc0, 0x04, 0xe0, 0x04, 0x0e },
    { BSMX_TOKEN_CD, 255, 1, 3, 1, 0xc0, 0x28, 0xe0, 0x28, 0x0e },
    { BSMX_TOKEN_LINE, 255, 1, 4, 1, 0xc0, 0x2e, 0xe0, 0x2e, 0x0e },
    { BSMX_TOKEN_MIC, 255, 1, 5, 1, 0x80, 0x0a, 0x06, 0, 0 },
    { BSMX_TOKEN_IN_FLT, 2, 2, 6, 2, 0x80, 0x0c, 0x20, 0, 0 },
    { BSMX_TOKEN_LOWPASS, 2, 2, 7, 3, 0x80, 0x0c, 0x08, 0, 0 },
    { BSMX_TOKEN_INP_SRC, 4, 2, 8, 2, 0x80, 0x0c, 0x06, 0, 0 },
    VAL_END
};

static const MixSub subTab1345[] = {
    { BSMX_TOKEN_IN_FLT, { BSMX_TOKEN_ON, BSMX_TOKEN_OFF, 0, 0, 0, 0, 0,
			   0 } },
    { BSMX_TOKEN_LOWPASS, { BSMX_TOKEN_ON, BSMX_TOKEN_OFF, 0, 0, 0, 0, 0,
			    0 } },
    { BSMX_TOKEN_INP_SRC, { 0, 3, 6, 5, 0, 0, 0, 0 } },
    SUB_END
};

static const MixVal valTab1335[] = {
    { BSMX_TOKEN_MASTER, 255, 1, 0, 1, 0x80, 0x02, 0xe0, 0, 0 },
    { BSMX_TOKEN_MIDI, 255, 1, 1, 1, 0x80, 0x06, 0xe0, 0, 0 },
    { BSMX_TOKEN_VOICE, 255, 1, 2, 1, 0x80, 0x0a, 0x60, 0, 0 },
    { BSMX_TOKEN_CD, 255, 1, 3, 1, 0x80, 0x08, 0x0e, 0, 0 },
    VAL_END
};

static const MixSub subTab1335[] = { SUB_END };

/* an unknown DSP version: the first mixer register only */
static const MixVal valTabDum[] = {
    { BSMX_TOKEN_MASTER, 255, 1, 0, 1, 0x80, 0x02, 0, 0, 0 },
    { BSMX_TOKEN_MIDI, 255, 1, 1, 1, 0x80, 0x02, 0, 0, 0 },
    { BSMX_TOKEN_VOICE, 255, 1, 2, 1, 0x80, 0x02, 0, 0, 0 },
    { BSMX_TOKEN_CD, 255, 1, 3, 1, 0x80, 0x02, 0, 0, 0 },
    VAL_END
};

static const MixSub subTabDum[] = { SUB_END };

static word bsMixerValMax = 1;
static const MixVal *valTab;
static const MixSub *subTab;

/*
 * GetOffToValTab: the tables of the DSP's version, once; after the DAC
 * and recording are done (the version is asked of the DSP).
 */
static void GetOffToValTab(void)
{
    if (valTab)
	return;
    while (dacStatus)
	TimerSleep(10);
    while (bsStatus)
	TimerSleep(10);
    BSGetDSPVersion();
    if (DSPVersion >= 0x400) {
	valTab = valTab1745;
	subTab = subTab1745;
    } else if (DSPVersion >= 0x201) {
	valTab = valTab1345;
	subTab = subTab1345;
    } else if (DSPVersion >= 0x200) {
	valTab = valTab1335;
	subTab = subTab1335;
    } else {
	valTab = valTabDum;
	subTab = subTabDum;
    }
}

/* the number of values of the tables */
static word CountValues(void)
{
    word n = 0;

    while (valTab[n].token)
	n++;
    return n;
}

/* TokenToIndex: the value of a token among the first bsMixerValMax */
static const MixVal *TokenToIndex(word token)
{
    word i;

    GetOffToValTab();
    for (i = 0; i < bsMixerValMax && valTab[i].token; i++)
	if (valTab[i].token == token)
	    return &valTab[i];
    return NULL;
}

/* BSMixerGetRegister: the register (its address written, the data read)
 * with the bits of the mask, the value made a slider's (up to the top
 * bit) or an item's (right-justified) */
static byte GetRegister(byte reg, byte type, byte mask)
{
    byte al, carry;

    ghal_io_out8((word) (basePortAddress + SB_MIXER_ADDRESS), reg);
    al = ghal_io_in8((word) (basePortAddress + SB_MIXER_DATA));
    al &= mask;
    if (!mask)
	return al;
    if (type == VAL_TYPE_SLIDER) {
	for (;;) {
	    carry = (byte) (mask >> 7);
	    mask = (byte) (mask << 1);
	    if (carry)
		break;
	    al = (byte) (al << 1);
	}
    } else if (type == VAL_TYPE_ITEM) {
	for (;;) {
	    carry = (byte) (mask & 1);
	    mask = (byte) ((mask & 0x80) | (mask >> 1));	/* sar */
	    if (carry)
		break;
	    al = (byte) (al >> 1);
	}
    }
    return al;
}

/* BSMixerSetRegister: the bits of the mask of the register written with
 * the value (a slider's value shifted down, an item's up to its bits) */
static void SetRegister(byte value, byte mask, byte type, byte reg)
{
    byte al = value, cl = mask, ch = mask, carry, cur;

    if (cl && type != VAL_TYPE_BOOL) {
	if (type == VAL_TYPE_SLIDER) {
	    for (;;) {
		carry = (byte) (cl >> 7);
		cl = (byte) (cl << 1);
		if (carry)
		    break;
		al = (byte) (al >> 1);
	    }
	} else {
	    for (;;) {
		carry = (byte) (cl & 1);
		cl = (byte) ((cl & 0x80) | (cl >> 1));
		if (carry)
		    break;
		al = (byte) (al << 1);
	    }
	}
    }
    cur = GetRegister(reg, type, 0xff);
    cur = (byte) (cur & (byte) ~ch);
    cur = (byte) (cur | (al & ch));
    ghal_io_out8((word) (basePortAddress + SB_MIXER_DATA), cur);
}

/* BSMixerGetCap: the values the chip has (the DSP's version found
 * again) */
Boolean BSMixerGetCap(DriverRegs *r)
{
    valTab = NULL;
    subTab = NULL;
    GetOffToValTab();
    bsMixerValMax = CountValues();
    r->DR_cx = bsMixerValMax;
    r->DR_dx = DSPVersion;
    return FALSE;
}

Boolean BSMixerGetValue(DriverRegs *r)
{
    const MixVal *v = TokenToIndex((word) r->DR_dx);
    byte left, right;

    if (!v)
	return TRUE;
    left = GetRegister(v->off1, v->type, v->mask1);
    r->DR_ax = left;
    if (v->off2) {
	right = GetRegister(v->off2, v->type, v->mask2);
	r->DR_ax = (word) (right << 8 | left);
    }
    return FALSE;
}

Boolean BSMixerSetValue(DriverRegs *r)
{
    word token = (word) r->DR_dx;
    byte left = (byte) r->DR_ax, right = (byte) (r->DR_ax >> 8);
    const MixVal *v;

    if (!token) {
	/* reset: the chip's register 0 */
	SetRegister(left, 1, VAL_TYPE_ITEM, MIXER_RESET);
	return FALSE;
    }
    v = TokenToIndex(token);
    if (!v)
	return TRUE;
    SetRegister(left, v->mask1, v->type, v->off1);
    if (v->off2)
	SetRegister(right, v->mask2, v->type, v->off2);
    return FALSE;
}

Boolean BSMixerSetDefault(DriverRegs *r)
{
    (void) r;
    return FALSE;
}

/* the texts the asm had */
Boolean BSMixerTokenToText(DriverRegs *r)
{
    static const struct {
	word token;
	const char *text;
    } texts[] = {
	{ 50, "Eingangsquelle" },
	{ 51, "token51" },
	{ 52, "unknown" }
    };
    const char *src = "unknown";
    char *dst = (char *) r->DR_farPtr;
    word i, n;

    for (i = 0; i < sizeof(texts) / sizeof(texts[0]); i++)
	if (texts[i].token == (word) r->DR_cx)
	    src = texts[i].text;
    if (!dst)
	return TRUE;
    for (n = 31; n; n--) {
	*dst = *src;
	if (!*src)
	    break;
	dst++;
	src++;
    }
    return FALSE;
}

Boolean BSMixerSpecValue(DriverRegs *r)
{
    word n = (word) r->DR_dx;
    const MixVal *v;

    GetOffToValTab();
    if (n >= CountValues())
	return TRUE;
    v = &valTab[n];
    r->DR_bx = v->token;
    r->DR_ax = v->range;
    r->DR_cx = (word) (v->sliderNum << 8 | v->type);
    r->DR_dx = (word) (v->visible << 8 | v->target);
    return FALSE;
}

void BSMixerGetSubToken(DriverRegs *r)
{
    word token = (word) r->DR_cx;
    byte id = (byte) r->DR_dx;
    const MixSub *s;
    word i;

    r->DR_ax = 0;
    GetOffToValTab();
    for (s = subTab; s->token; s++) {
	if (s->token != token)
	    continue;
	if (!id)
	    return;
	for (i = 0; i < 8; i++, id >>= 1)
	    if (id & 1) {
		r->DR_ax = s->sub[i];
		return;
	    }
	return;
    }
}
