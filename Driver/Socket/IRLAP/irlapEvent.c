/*
 * irlapEvent.c -- the event dispatch of the IRLAP driver, from
 * irlapEvent.asm (Port32/ABI.md 13ig): which action of the tables an event
 * of the station's state selects (IrlapCheckStateEvent), the check of the
 * sequence numbers of a received frame (DetectInvalidControlField) and the
 * check for a frame of an unknown kind (CheckForInvalidFrame).  The event
 * loop, the thread and the actions come with the next stages.
 */
#include <geos.h>
#include "irlapInt.h"

/*
 * IrlapDetectInvalidControlField: the control field of a received I or S
 * frame: its Ns must be Vr or within the window, its Nr Vs or an unacked
 * window; otherwise the event becomes the same event with IEI_SEQINVALID
 * and the control field cleared, and ISS_XMIT_FLAG follows the P/F bit.
 * Returns TRUE (the carry) for an invalid field and changes *ev.
 */
Boolean
IrlapDetectInvalidControlField(IrlapStation *st, word *ev)
{
    byte al = (byte) *ev, ah = (byte) (*ev >> 8);
    word ns, nr;

    if (ah & IEI_SEQINVALID) {
	return FALSE;
    }
    if (al & 0x01) {			/* not an I frame */
	if ((al & 0x02) == 0) {		/* an S frame: count the RRs */
	    if (st->IS_rr != 0xff) {
		st->IS_rr++;
	    }
	    goto sFrame;
	}
	st->IS_rr = 0;			/* a U frame */
	return FALSE;
    }
    st->IS_rr = 0;
    ns = (al & IICF_NS) >> 1;
    if (ns != (word) (st->IS_vr >> 5)) {
	if (!(st->IS_store[ns].IW_flags & IWF_NS_RANGE)) {
	    goto invalid;
	}
    }
sFrame:
    nr = (al & ISCF_NR) >> 5;
    if (nr == (word) (st->IS_vs >> 1)) {
	return FALSE;
    }
    if (st->IS_store[nr].IW_flags & IWF_VALID) {
	return FALSE;
    }
invalid:
    st->IS_status &= ~ISS_XMIT_FLAG;
    if (al & ISCF_PFBIT) {
	st->IS_status |= ISS_XMIT_FLAG;
    }
    *ev = (word) ((ah | IEI_SEQINVALID) << 8);
    return TRUE;
}

/*
 * IrlapCheckForInvalidFrame: TRUE if the control field (the P/F bit
 * ignored) is of no known frame.
 */
Boolean
IrlapCheckForInvalidFrame(byte ctrl)
{
    static const byte knownFrameTable[] = {
	IUC_SNRM_CMD, IUC_DISC_CMD, IUC_UI_CMD, IUC_XID_CMD, IUC_TEST_CMD,
	IUC_XCHG, IUC_DXCHG, IUR_RNRM_RSP, IUR_UA_RSP, IUR_FRMR_RSP,
	IUR_DM_RSP, IUR_RD_RSP, IUR_UI_RSP, IUR_XID_RSP, IUR_TEST_RSP,
	IUR_RXCHG, ISC_RR_CMD, ISC_RNR_CMD, ISC_REJ_CMD, ISC_SREJ_CMD,
	ISR_RR_RSP, ISR_RNR_RSP, ISR_REJ_RSP, ISR_SREJ_RSP,
	0			/* for an I frame */
    };
    word i;

    ctrl &= ~ISCF_PFBIT;
    for (i = 0; i < sizeof(knownFrameTable); i++) {
	if (knownFrameTable[i] == ctrl) {
	    return FALSE;
	}
    }
    return TRUE;
}

/*
 * IrlapEventHandlerIndex: IrlapCheckStateEvent's search.  ev is the event
 * word of the asm: the event id in the high byte, for a local event the
 * vector bit in the low byte and for an external one the control field of
 * the frame.  Returns the number of the action (the position in the
 * lookup table), IRLAP_NOT_APPLICABLE if the state takes no such local
 * event (the carry of the asm), or IRLAP_DEFAULT_HANDLING for a frame
 * whose control field the state does not know (the asm calls the state's
 * default handler or sends a FRMR frame for an unknown frame of a
 * secondary).  An invalid sequence number turns *ev into the SEQINVALID
 * event, which is looked up in the same state.
 */
int
IrlapEventHandlerIndex(IrlapStation *st, word *evp)
{
    word ev = *evp;
    byte hi = (byte) (ev >> 8), lo = (byte) ev;
    word start, nlocal, next, i, search;
    const word *table = IrlapStateLookupTable;

    for (;;) {
	if (hi & IEI_LOCAL) {
	    word kind;

	    if (hi == ILE_CONTROL) {
		return IRLAP_NOT_APPLICABLE;	/* the driver control table */
	    }
	    kind = hi & ~IEI_LOCAL;
	    if (kind > 3 ||
		!(IrlapStateLocalEventTable[st->IS_state * 4 + kind] & lo)) {
		return IRLAP_NOT_APPLICABLE;
	    }
	    if (ev == (word) ((ILE_REQUEST << 8) | IRV_DATA)) {
		Boolean ok = (st->IS_state == IMS_NDM &&
			      (st->IS_status & ISS_GOING_AWAY)) ||
			     !(st->IS_status & ISS_REMOTE_BUSY);

		if (!ok) {
		    return IRLAP_NOT_APPLICABLE;
		}
	    }
	    start = IrlapHandlerTable[st->IS_state * 2];
	    nlocal = IrlapHandlerTable[st->IS_state * 2 + 1];
	    for (i = 0; i < nlocal; i++) {
		if (table[start + i] == ev) {
		    return (int) (start + i);
		}
	    }
	    return IRLAP_NOT_APPLICABLE;	/* (a fatal error in the EC asm) */
	}
	/* an external event */
	st->IS_extStatus &= ~IES_MIN_TURNAROUND;
	start = IrlapHandlerTable[st->IS_state * 2];
	nlocal = IrlapHandlerTable[st->IS_state * 2 + 1];
	next = IrlapHandlerTable[st->IS_state * 2 + 2];
	start += nlocal;
	if (start >= next) {
	    return IRLAP_DEFAULT_HANDLING;
	}
	search = lo;
	if ((lo & 0x01) == 0) {
	    search &= ~IICF_NS;		/* an I frame */
	}
	if ((lo & 0x01) == 0 || (lo & 0x02) == 0) {
	    search &= ~IICF_NR;		/* I and S frames */
	}
	search |= (word) hi << 8;
	for (i = start; i < next; i++) {
	    if (table[i] == search) {
		break;
	    }
	}
	if (i == next) {
	    return IRLAP_DEFAULT_HANDLING;
	}
	if (IrlapDetectInvalidControlField(st, &ev)) {
	    hi = (byte) (ev >> 8);
	    lo = (byte) ev;
	    *evp = ev;
	    continue;
	}
	return (int) i;
    }
}
