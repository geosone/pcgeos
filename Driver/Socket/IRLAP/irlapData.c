/*
 * irlapData.c -- the data helpers of the transfer layer of the IRLAP driver
 * (irlapUtil.asm: IrlapSendIFrame, IrlapSendSFrame is in irlapMachine.c;
 * irlapActions.asm: SendUnitdata, SendDataWithPFbitClear,
 * SendDataWithPFbitSet, UpdateNrReceived, ResendRejFrames, ResendSrejFrame,
 * ReleaseBufferedData, StopAllTimers, DataIndication, UnitdataIndication,
 * ResetIndication, ResetConfirm, StatusConfirm, CheckRecoverFromBlocked;
 * Port32/ABI.md 13ig).
 *
 * The window of the asm keeps the HugeLMem buffer of a data request with the
 * offset of the fragment; here every request carries the bytes of its own
 * fragment (a block of the event, kept by the window until acknowledged).
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include "irlapInt.h"

#define IncVs(st)	((st)->IS_vs = (byte) (((st)->IS_vs + 0x02) & 0x0e))
#define IncVr(st)	((st)->IS_vr = (byte) (((st)->IS_vr + 0x20) & 0xe0))

/* IrlapSendIFrame: Ns and Nr are in the control field, P/F as given */
void
IrlapSendIFrame(IrlapStation *st, byte pf, const byte *data, word len,
		word seqInfo)
{
    IrlapSendPacket(st, st->IS_connAddr,
		    (byte) (pf | st->IS_vs | st->IS_vr), seqInfo, data, len);
}

/* the unit data of a request: ev->data the bytes (ev->cx & 0x7fff of
 * them, the P/F bit in bit 15), dxbp the sequence info of a socket client
 * or the IrlapDataRequestType of a native one (bit 0 = expedited), al the
 * address */
void
IrlapSendUnitdata(IrlapStation *st, byte al, const IrlapEvent *ev, word cx)
{
    word size = (word) (cx & 0x7fff);
    byte ctrl = IUC_UI_CMD;

    if (!(st->IS_status & ISS_SOCKET_CLIENT)) {
	al |= IRLAP_BROADCAST_CONNECTION_ADDR;
	if (ev->dxbp & 0x0001) {
	    al = st->IS_connAddr;
	}
    }
    if (cx & 0x8000) {
	ctrl |= 0x10;
    }
    IrlapSendPacket(st, al, ctrl, (word) ev->dxbp, ev->data, size);
}

/* the data of the request into Store[Vs] */
static IrlapWindow *
StoreData(IrlapStation *st, IrlapEvent *ev, byte **kept)
{
    IrlapWindow *w = &st->IS_store[(st->IS_vs >> 1) & 7];
    word size = ev->cx, seq = (word) ev->dxbp;

    if (w->IW_buf) {
	free(w->IW_buf);
    }
    w->IW_buf = ev->data;
    *kept = ev->data;
    ev->data = NULL;			/* the window has it now */
    w->IW_size = size;
    w->IW_seqInfo = seq;
    /* the last fragment of a packet: the size is the sequence info */
    w->IW_flags |= IWF_LAST_FRAGMENT;
    if (size != seq) {
	w->IW_flags &= ~IWF_LAST_FRAGMENT;
    }
    w->IW_flags &= ~IWF_ACK;
    w->IW_flags |= IWF_VALID;
    return w;
}

/* SendDataWithPFbitClear: Store[Vs] := data; send I:Vr:Vs:~P; Vs++; window-- */
void
IrlapSendDataWithPFbitClear(IrlapStation *st, IrlapEvent *ev)
{
    byte *kept;
    IrlapWindow *w = StoreData(st, ev, &kept);

    IrlapSendIFrame(st, 0, w->IW_buf, w->IW_size, w->IW_seqInfo);
    IncVs(st);
    st->IS_window--;
}

/* SendDataWithPFbitSet: the same with P; the P timer of the primary stops,
 * the window is full again and the F timer (primary) or WD timer starts */
void
IrlapSendDataWithPFbitSet(IrlapStation *st, IrlapEvent *ev)
{
    byte *kept;
    IrlapWindow *w;

    if (st->IS_state == IMS_XMIT_P) {
	IrlapStopTimer(st, &st->IS_pTimer);
    }
    w = StoreData(st, ev, &kept);
    IrlapSendIFrame(st, 0x10, w->IW_buf, w->IW_size, w->IW_seqInfo);
    IncVs(st);
    st->IS_window = st->IS_remoteMaxWindows;
    if (st->IS_state == IMS_XMIT_P) {
	IrlapStartFTimer(st);
    } else {
	IrlapStartWDTimer(st);
    }
}

/* UpdateNrReceived: the frames before Nr are acknowledged */
void
IrlapUpdateNrReceived(IrlapStation *st, byte ctrl)
{
    int i = (((ctrl >> 5) & 7) - 1) & 7;

    while (st->IS_store[i].IW_flags & IWF_VALID) {
	IrlapWindow *w = &st->IS_store[i];

	w->IW_flags |= IWF_ACK;
	w->IW_flags &= ~IWF_VALID;
	if (w->IW_buf) {
	    free(w->IW_buf);
	    w->IW_buf = NULL;
	}
	i = (i - 1) & 7;
    }
}

/* ResendRejFrames: from Nr up to Vs, the last with P (Nr != Vs) */
void
IrlapResendRejFrames(IrlapStation *st, byte ctrl)
{
    int vsIdx = (st->IS_vs >> 1) & 7;
    int i = (ctrl >> 5) & 7;

    st->IS_vs = (byte) (i << 1);
    while (i != vsIdx) {
	int next = (i + 1) & 7;
	IrlapWindow *w = &st->IS_store[i];

	if (!w->IW_buf) {
	    break;
	}
	IrlapSendIFrame(st, (byte) (next == vsIdx ? 0x10 : 0), w->IW_buf,
			w->IW_size, w->IW_seqInfo);
	IncVs(st);
	i = next;
    }
}

/* ResendSrejFrame: the one frame Nr asks for, with P and our current Nr */
void
IrlapResendSrejFrame(IrlapStation *st, byte ctrl)
{
    int i = (ctrl >> 5) & 7;
    IrlapWindow *w = &st->IS_store[i];

    if (!w->IW_buf) {
	return;
    }
    IrlapSendPacket(st, st->IS_connAddr,
		    (byte) ((i << 1) | st->IS_vr | 0x10), w->IW_seqInfo,
		    w->IW_buf, w->IW_size);
}

/* ReleaseBufferedData: nothing is waiting for an acknowledgement any more */
void
IrlapReleaseBufferedData(IrlapStation *st)
{
    int i;

    for (i = 0; i < IRLAP_MAX_WINDOWS; i++) {
	IrlapWindow *w = &st->IS_store[i];

	if (w->IW_flags & IWF_VALID) {
	    w->IW_flags &= ~IWF_VALID;
	    w->IW_flags |= IWF_ACK;
	    if (w->IW_buf) {
		free(w->IW_buf);
		w->IW_buf = NULL;
	    }
	}
    }
}

void
IrlapStopAllTimers(IrlapStation *st)
{
    st->IS_retryCount = 0;
    IrlapStopTimer(st, &st->IS_pTimer);
    IrlapStopTimer(st, &st->IS_fTimer);
}

/* the P timer's ticks by the number of consecutive RRs */
static const byte PTimerTable[8] = { 2, 2, 3, 3, 7, 9, 15, 27 };

void
IrlapStartPTimer(IrlapStation *st)
{
    word ticks = st->IS_maxTurnAround;

    if (st->IS_rr < 8) {
	ticks = PTimerTable[st->IS_rr];
    }
    if (ticks > st->IS_maxTurnAround) {
	ticks = st->IS_maxTurnAround;
    }
    IrlapStartTimer(st, &st->IS_pTimer, ITEV_P, ticks);
}

void
IrlapStopPTimer(IrlapStation *st)
{
    st->IS_retryCount = 0;
    st->IS_status &= ~ISS_WARNED_USER;
    IrlapStopTimer(st, &st->IS_pTimer);
}

/* ---- indications ---- */

/* DataIndication: the frame goes to the client (it stays the event's) */
void
IrlapDataIndication(IrlapStation *st, const IrlapEvent *ev)
{
    IrlapIndication ind;

    if (!ev->data) {
	return;
    }
    memset(&ind, 0, sizeof(ind));
    ind.type = NII_DATA_INDICATION;
    ind.data = ev->data;
    ind.dataSize = ev->dataSize;
    if ((st->IS_status & ISS_SOCKET_CLIENT) && ev->dataSize >= 2) {
	ind.seqInfo = (word) (ev->data[0] | (ev->data[1] << 8));
    }
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

/* UnitdataIndication: a UI frame; a native client gets an expedited one
 * of a connection as data */
void
IrlapUnitdataIndication(IrlapStation *st, const IrlapEvent *ev)
{
    IrlapIndication ind;

    if (!ev->data) {
	return;
    }
    memset(&ind, 0, sizeof(ind));
    ind.type = NII_UNITDATA_INDICATION;
    ind.data = ev->data;
    ind.dataSize = ev->dataSize;
    if (st->IS_status & ISS_SOCKET_CLIENT) {
	if (ev->dataSize >= 2) {
	    ind.seqInfo = (word) (ev->data[0] | (ev->data[1] << 8));
	}
    } else if (ev->expedited) {
	ind.type = NII_DATA_INDICATION;
	ind.flags = 1;			/* IDRT_EXPEDITED */
    }
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

void
IrlapResetIndication(IrlapStation *st, word type)
{
    IrlapIndication ind;

    memset(&ind, 0, sizeof(ind));
    ind.type = NII_RESET_INDICATION;
    ind.resetType = type;
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

void
IrlapResetConfirm(IrlapStation *st)
{
    IrlapIndication ind;

    memset(&ind, 0, sizeof(ind));
    ind.type = NII_RESET_CONFIRMATION;
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

/* CheckRecoverFromBlocked: tell the client that the link is all right again */
void
IrlapCheckRecoverFromBlocked(IrlapStation *st)
{
    if (st->IS_status & ISS_WARNED_USER) {
	st->IS_status &= ~ISS_WARNED_USER;
	IrlapStatusIndication(st, ISIT_OK);
    }
}

/* PrepareFrmrFrame: the rejected control field, our Ns and Nr (swapped into
 * the places of the FRMR counts) and the inverted C/R bit of the rejected
 * frame, as the asm computes them from the control byte */
void
IrlapPrepareFrmrFrame(IrlapStation *st, byte ctrl, byte explanation)
{
    byte al = (byte) (st->IS_vs | st->IS_vr);
    byte cr = (byte) ((ctrl & 0x10) ^ 0x10);

    al = (byte) ((al >> 4) | (al << 4));
    st->IS_frmrFrame[0] = ctrl;
    st->IS_frmrFrame[1] = (byte) (al | cr);
    st->IS_frmrFrame[2] = explanation;
}

void
IrlapSendFrmrFrame(IrlapStation *st)
{
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUR_FRMR_RSP | 0x10),
		    st->IS_frmrFrame, 3);
}
