/*
 * irlapNegotiate.c -- the negotiation of the connection parameters of the
 * IRLAP driver (irlapActions.asm: NegotiateConnectionParameters and its
 * parts, the parameter tables, LineCapacityCalculation,
 * RemoteLineCapacityCalculation, ReduceFrameSize,
 * ComputeRequestedLineCapacity, GetConnectionParamsInBuffer,
 * FindParameterInSnrmFrame; Port32/ABI.md 13ig).
 *
 * The asm works on the station and on the SNRM or UA frame in a HugeLMem
 * block; here the station is the IrlapStation of irlapInt.h and the frame
 * is the list of parameters (id, length, value; the part of the frame
 * behind the fixed fields).
 */
#include <geos.h>
#include "irlapInt.h"

static const word BaudRateTable[8] = {
    IRLAP_SB_2400, IRLAP_SB_9600, IRLAP_SB_19200, IRLAP_SB_38400,
    IRLAP_SB_57600, IRLAP_SB_115200, IRLAP_SB_115200, IRLAP_SB_115200
};
static const word MaxTurnAroundTable[8] = { 30, 15, 6, 3, 3, 2, 0, 0 };
static const word DataSizeTable[8] = { 64, 128, 256, 512, 1024, 2048, 64, 64 };
static const word WindowSizeTable[8] = { 1, 2, 3, 4, 5, 6, 7, 7 };
static const word MinTurnAroundTable[8] = { 2, 1, 0, 0, 0, 0, 0, 0 };
static const word LinkDisconnectTable[8] = {
    3 * 60, 8 * 60, 12 * 60, 16 * 60, 20 * 60, 25 * 60, 30 * 60, 40 * 60
};
/* rows: the index of the number of BOFs, columns: the index of the baud rate */
static const byte BaudRate_Bof_Table[64] = {
    1, 4, 8, 16, 24, 48, 0, 0,
    0, 2, 4, 8, 12, 24, 0, 0,
    0, 1, 2, 4, 6, 12, 0, 0,
    0, 0, 1, 2, 3, 6, 0, 0,
    0, 0, 0, 1, 1, 3, 0, 0,
    0, 0, 0, 0, 1, 2, 0, 0,
    0, 0, 0, 0, 0, 1, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0
};

/* the line capacity at the baud rates 9600 to 57600 */
static const word LineBaudrateTable[4] = {
    IRLAP_SB_9600, IRLAP_SB_19200, IRLAP_SB_38400, IRLAP_SB_57600
};
static const word MinTurnaroundInBytes[4] = { 17, 33, 66, 96 };
#define MIN_TAT_IN_BYTES_AT_115200	192
static const word MaxLineCapacityTable[4] = {
    400 * 9 / 10, 800 * 9 / 10, 1600 * 9 / 10, 2360 * 9 / 10
};
#define IRLAP_MIN_FRAME_SIZE	64
static const word ReduceFrameSizeTable[7] = {
    2048, 1024, 512, 256, 128, IRLAP_MIN_FRAME_SIZE, 0
};
/* at 115200 bps: the maximum turnaround time in ticks and the bytes that
 * fit into it */
static const word BytesAt115K[4][2] = {
    { 30, 4800 * 9 / 10 }, { 15, 2400 * 9 / 10 },
    { 6, 960 * 9 / 10 }, { 3, 480 * 9 / 10 }
};
/* SYSTEM_OVERHEAD of the asm is 2 only if HARDWARE_TYPE is PC, which the
 * driver's build does not define */
#define SYSTEM_OVERHEAD		0

/* GetMostSignificantByteIndex: the index of the highest bit, -1 for 0 */
int
IrlapMostSignificantIndex(byte mask)
{
    int i;

    for (i = 7; i >= 0; i--) {
	if (mask & (1 << i)) {
	    return i;
	}
    }
    return -1;
}

/* IrlapParamValueToMask: the mask has the bit of the value's index in the
 * table and all below it, set; FALSE if the value is not in the table */
Boolean
IrlapParamValueToMask(const word *table, word value, byte *mask)
{
    int i;
    byte m = 1;

    for (i = 0; i < 8; i++) {
	if (table[i] == value) {
	    *mask = m;
	    return TRUE;
	}
	m = (byte) ((m << 1) | 1);
    }
    *mask = m;
    return FALSE;
}

/* FindParameterInSnrmFrame: the value of the first parameter with this id;
 * a parameter that does not lie within the buffer is not found (the asm
 * would read behind the frame) */
static Boolean
FindParameter(const byte *params, word len, byte id, byte *val)
{
    word p = 0;

    while (p + 3 <= len) {
	if (params[p] == id) {
	    *val = params[p + 2];
	    return TRUE;
	}
	p += params[p + 1] + 2;
    }
    return FALSE;
}

/* the line capacity: remote == FALSE is LineCapacityCalculation (what
 * limits the remote's window and our frames), TRUE is
 * RemoteLineCapacityCalculation; returns the asm's carry (TRUE = error) */
static Boolean
LineCapacity(IrlapStation *st, Boolean remote)
{
    word cap, minTat;
    word *maxTurn = remote ? &st->IS_remoteMaxTurnAround : &st->IS_maxTurnAround;
    word minTurn = remote ? st->IS_remoteMinTurnAround : st->IS_minTurnAround;
    word *frameSize = remote ? &st->IS_maxIFrameSizeIn : &st->IS_maxIFrameSize;
    byte numBof = remote ? st->IS_remoteNumBofComputed : st->IS_numBofComputed;
    byte *windows = remote ? &st->IS_maxWindows : &st->IS_remoteMaxWindows;
    byte al, mask;
    word i;

    if (st->IS_baudRate == IRLAP_SB_115200) {
	for (;;) {
	    for (i = 0; i < 4; i++) {
		if (BytesAt115K[i][0] == *maxTurn) {
		    break;
		}
	    }
	    if (i < 4) {
		break;
	    }
	    *maxTurn = 3;
	}
	cap = BytesAt115K[i][1];
	minTat = minTurn ? MIN_TAT_IN_BYTES_AT_115200 : 0;
    } else {
	*maxTurn = MaxTurnAroundTable[0];
	for (i = 0; i < 4; i++) {
	    if (LineBaudrateTable[i] == st->IS_baudRate) {
		break;
	    }
	}
	if (i == 4) {
	    return TRUE;
	}
	cap = MaxLineCapacityTable[i];
	minTat = MinTurnaroundInBytes[i];
    }
    al = *windows;
    for (;;) {
	/* ComputeRequestedLineCapacity (16 bit arithmetic) */
	word bx = (word) (6 + numBof + *frameSize);
	word req = (word) ((word) al * bx + minTat + SYSTEM_OVERHEAD);

	if (req < cap) {
	    break;
	}
	/* ReduceFrameSize */
	if (*frameSize != IRLAP_MIN_FRAME_SIZE) {
	    word next = 0;

	    for (i = 0; i < 7; i++) {
		if (ReduceFrameSizeTable[i] == *frameSize) {
		    next = ReduceFrameSizeTable[i + 1];
		    break;
		}
	    }
	    if (next != 0) {
		*frameSize = next;
		continue;
	    }
	}
	/* the frame size is the least: reduce the window size; with al <= 1
	 * the asm is fatal in the error checking build and gives up in the
	 * other, without an error for 1 */
	if (al <= 1) {
	    return al < 1;
	}
	al--;
    }
    *windows = al;
    IrlapParamValueToMask(WindowSizeTable, al, &mask);
    if (remote) {
	st->IS_connectionParams.ICP_windowSizeIn = mask;
    } else {
	st->IS_connectionParams.ICP_windowSize = mask;
    }
    IrlapParamValueToMask(DataSizeTable, *frameSize, &mask);
    if (remote) {
	st->IS_connectionParams.ICP_dataSizeIn = mask;
    } else {
	st->IS_connectionParams.ICP_dataSize = mask;
    }
    return FALSE;
}

Boolean
IrlapLineCapacityCalculation(IrlapStation *st)
{
    return LineCapacity(st, FALSE);
}

Boolean
IrlapRemoteLineCapacityCalculation(IrlapStation *st)
{
    return LineCapacity(st, TRUE);
}

/*
 * NegotiateConnectionParameters: the remote's parameters from the frame
 * (the list of parameters) against IS_connectionParams (what we want);
 * returns TRUE if a parameter is missing in the frame (the asm's carry).
 * The result of the line capacity calculations is ignored as in the asm
 * (a clc follows the calls); the remote's is not done by a primary: if the
 * address's CR bit is set.
 */
Boolean
IrlapNegotiateConnectionParameters(IrlapStation *st, const byte *params,
				   word len)
{
    IrlapConnectionParams *cp = &st->IS_connectionParams;
    byte v, m;
    int idx, k;

    /* baud rate */
    if (!FindParameter(params, len, IRLAP_BAUD_RATE, &v)) {
	return TRUE;
    }
    cp->ICP_baudRate = (byte) ((cp->ICP_baudRate & v) | 0x02);
    idx = IrlapMostSignificantIndex(cp->ICP_baudRate);
    if (idx < 0) {
	return TRUE;
    }
    st->IS_baudRate = BaudRateTable[idx];

    /* link disconnect time */
    if (!FindParameter(params, len, IRLAP_LINK_DISCONNECT, &v)) {
	return TRUE;
    }
    cp->ICP_linkDisconnect = (byte) ((cp->ICP_linkDisconnect & v) | 0x01);
    idx = IrlapMostSignificantIndex(cp->ICP_linkDisconnect);
    if (idx < 0) {
	return TRUE;
    }
    st->IS_linkDisconnect = LinkDisconnectTable[idx];

    /* maximum turnaround time */
    if (!FindParameter(params, len, IRLAP_MAX_TURN_AROUND, &v)) {
	return TRUE;
    }
    st->IS_maxTurnAround = MaxTurnAroundTable[IrlapMostSignificantIndex(v | 1)];
    m = (byte) (cp->ICP_maxTurnAround | 1);
    st->IS_remoteMaxTurnAround =
	MaxTurnAroundTable[IrlapMostSignificantIndex(m)];

    /* minimum turnaround time */
    if (!FindParameter(params, len, IRLAP_MIN_TURN_AROUND, &v)) {
	return TRUE;
    }
    st->IS_minTurnAround = MinTurnAroundTable[IrlapMostSignificantIndex(v | 1)];
    m = (byte) (cp->ICP_minTurnAround | 1);
    st->IS_remoteMinTurnAround =
	MinTurnAroundTable[IrlapMostSignificantIndex(m)];

    /* number of BOFs: by the row of the number and the column of the baud
     * rate (the first column with this baud rate) */
    if (!FindParameter(params, len, IRLAP_NUM_BOF, &v)) {
	return TRUE;
    }
    for (k = 0; k < 8 && BaudRateTable[k] != st->IS_baudRate; k++) {
    }
    if (k == 8) {
	return TRUE;
    }
    st->IS_numBofComputed = BaudRate_Bof_Table[
	IrlapMostSignificantIndex(v | 1) * 8 + k];
    st->IS_remoteNumBofComputed = BaudRate_Bof_Table[
	IrlapMostSignificantIndex((byte) (cp->ICP_numBof | 1)) * 8 + k];

    /* data size */
    if (!FindParameter(params, len, IRLAP_DATA_SIZE, &v)) {
	return TRUE;
    }
    st->IS_maxIFrameSize = DataSizeTable[IrlapMostSignificantIndex(v | 1)];
    IrlapParamValueToMask(DataSizeTable, st->IS_maxIFrameSize,
			  &cp->ICP_dataSize);
    st->IS_maxIFrameSizeIn = DataSizeTable[
	IrlapMostSignificantIndex((byte) (cp->ICP_dataSizeIn | 1))];

    /* window size */
    if (!FindParameter(params, len, IRLAP_WINDOW_SIZE, &v)) {
	return TRUE;
    }
    st->IS_remoteMaxWindows = (byte) WindowSizeTable[
	IrlapMostSignificantIndex(v | 1)];
    st->IS_maxWindows = (byte) WindowSizeTable[
	IrlapMostSignificantIndex((byte) (cp->ICP_windowSizeIn | 1))];

    IrlapLineCapacityCalculation(st);
    if (!(st->IS_connAddr & IAF_CRBIT)) {
	IrlapRemoteLineCapacityCalculation(st);
    }
    return FALSE;
}

/* GetConnectionParamsInBuffer: the 7 parameters of the local side (21
 * bytes), what a SNRM or UA frame carries; returns the length */
word
IrlapGetConnectionParams(const IrlapStation *st, byte *out)
{
    const IrlapConnectionParams *cp = &st->IS_connectionParams;
    static const byte ids[7] = {
	IRLAP_BAUD_RATE, IRLAP_MAX_TURN_AROUND, IRLAP_DATA_SIZE,
	IRLAP_WINDOW_SIZE, IRLAP_NUM_BOF, IRLAP_MIN_TURN_AROUND,
	IRLAP_LINK_DISCONNECT
    };
    byte vals[7];
    int i;

    vals[0] = cp->ICP_baudRate;
    vals[1] = cp->ICP_maxTurnAround;
    vals[2] = cp->ICP_dataSizeIn;
    vals[3] = cp->ICP_windowSizeIn;
    vals[4] = cp->ICP_numBof;
    vals[5] = cp->ICP_minTurnAround;
    vals[6] = cp->ICP_linkDisconnect;
    for (i = 0; i < 7; i++) {
	out[i * 3] = ids[i];
	out[i * 3 + 1] = 1;
	out[i * 3 + 2] = vals[i];
    }
    return 21;
}

/* InitializeNegotiationParams without the .ini file: the defaults of its
 * keys (9600 bps, 500 ms, 64 bytes, 1 frame, 5 BOFs, 10 ms, 3 s) */
void
IrlapDefaultConnectionParams(IrlapConnectionParams *p)
{
    p->ICP_baudRate = 0x02;
    p->ICP_maxTurnAround = 0x01;
    p->ICP_dataSize = 0;	/* not set by the asm: ICP_dataSizeIn is */
    p->ICP_dataSizeIn = 0x01;
    p->ICP_windowSize = 0;
    p->ICP_windowSizeIn = 0x01;
    p->ICP_numBof = 0x08;
    p->ICP_minTurnAround = 0x01;
    p->ICP_linkDisconnect = 0x01;
}

/* FindParameterInSnrmFrame's start of the parameters: after the addresses
 * and the connection address of an SNRM (also in CONN, SNIFF, NDM), after the
 * addresses of a UA frame (in SETUP and SSETUP) */
Boolean
IrlapNegotiateFromFrame(IrlapStation *st, const byte *frame, word len)
{
    word off = (st->IS_state == IMS_SETUP || st->IS_state == IMS_SSETUP) ? 8 : 9;

    if (len < off) {
	return TRUE;
    }
    return IrlapNegotiateConnectionParameters(st, frame + off, (word) (len - off));
}
