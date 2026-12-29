/*
 * irlapTables.c -- the state and event tables of the IRLAP driver, from
 * irlapTables.asm (Port32/ABI.md 13ig): which local events each state
 * accepts (IrlapStateLocalEventTable), the events of all states one after
 * the other (IrlapStateLookupTable: per state the local events, then the
 * external ones, as the 16 bit words of the asm: the event id in the high
 * byte, the vector bit or the control field in the low byte) and the
 * start of a state in it with its number of local events
 * (IrlapHandlerTable).  The position of an event in the lookup table is
 * the number of its action (the asm's IrlapStateActionTable, which holds
 * the actions' addresses; the actions come with the next stages).
 */
#include <geos.h>
#include "irlapInt.h"

#define E(k, v)	((word) (((k) << 8) | (v)))

/* the local events a state accepts: the request, response, local busy and
 * timer vectors, 4 bytes a state */
#define R4(r, s, b, t)	(r), (s), (b), (t)
const byte IrlapStateLocalEventTable[IMS_COUNT * 4] = {
    /* IMS_NDM */
    R4(IRV_DISCOVERY | IRV_CONNECT | IRV_SNIFF | IRV_DISCONNECT |
       IRV_UNIT_DATA | IRV_DATA, 0, ILBV_CLEARED, 0),
    R4(0, 0, 0, ITEV_SLOT),				/* IMS_QUERY */
    R4(0, 0, 0, ITEV_QUERY),				/* IMS_REPLY */
    R4(IRV_DISCONNECT, IRSV_CONNECT, 0, 0),		/* IMS_CONN */
    R4(0, 0, 0, ITEV_F),				/* IMS_SETUP */
    R4(IRV_DATA | IRV_DISCONNECT | IRV_RESET | IRV_UNIT_DATA, 0,
       ILBV_DETECTED | ILBV_SXCHG_REQ, ITEV_P),		/* IMS_XMIT_P */
    R4(0, 0, ILBV_DETECTED, ITEV_F),			/* IMS_RECV_P */
    R4(IRV_RESET | IRV_DISCONNECT, 0, 0, 0),		/* IMS_RESET_WAIT_P */
    R4(IRV_DISCONNECT, IRSV_RESET, 0, 0),		/* IMS_RESET_CHECK_P */
    R4(0, 0, 0, ITEV_F),				/* IMS_RESET_P */
    R4(IRV_DATA | IRV_DISCONNECT, 0, ILBV_CLEARED, ITEV_P), /* IMS_BUSY_P */
    R4(0, 0, ILBV_CLEARED, ITEV_F),			/* IMS_BUSY_WAIT_P */
    R4(0, 0, 0, ITEV_F),				/* IMS_PCLOSE */
    R4(IRV_DISCONNECT, IRSV_SXCHG, 0, ITEV_P),		/* IMS_XCHG_P */
    R4(0, 0, 0, ITEV_F),				/* IMS_XWAIT_P */
    R4(IRV_DATA | IRV_DISCONNECT | IRV_RESET | IRV_UNIT_DATA, 0,
       ILBV_DETECTED | ILBV_SXCHG_REQ, 0),		/* IMS_XMIT_S */
    R4(0, 0, ILBV_DETECTED, ITEV_WD),			/* IMS_RECV_S */
    R4(0, 0, 0, 0),					/* IMS_ERROR_S */
    R4(IRV_DISCONNECT, IRSV_RESET, 0, 0),		/* IMS_RESET_CHECK_S */
    R4(0, 0, 0, ITEV_WD),				/* IMS_RESET_S */
    R4(IRV_DATA, 0, ILBV_CLEARED, 0),			/* IMS_BUSY_S */
    R4(0, 0, ILBV_CLEARED, ITEV_WD),			/* IMS_BUSY_WAIT_S */
    R4(0, 0, 0, ITEV_WD),				/* IMS_SCLOSE */
    R4(0, 0, 0, 0),					/* IMS_RXWAIT_S */
    R4(0, 0, 0, ITEV_F),				/* IMS_XWAIT_S */
    R4(0, 0, 0, ITEV_SENSE),				/* IMS_POUT */
    R4(0, 0, 0, ITEV_SNIFF),				/* IMS_SNIFF */
    R4(0, 0, 0, ITEV_SLEEP),				/* IMS_SLEEP */
    R4(0, 0, 0, 0),					/* IMS_SCONN */
    R4(0, 0, 0, ITEV_P),				/* IMS_SSETUP */
    R4(IRV_DATA, IRSV_STOP_FLUSH, 0, 0),		/* IMS_FLUSH_DATA */
};

/* the control fields, the events' low bytes */
#define CMD(c)		E(IEE_RECV_CMD, (c))
#define RSP(c)		E(IEE_RECV_RSP, (c))
#define PF		IUCF_PFBIT

const word IrlapStateLookupTable[] = {
    /* IMS_NDM: local 7, external 6 */
    E(ILE_REQUEST, IRV_DISCOVERY), E(ILE_REQUEST, IRV_CONNECT),
    E(ILE_REQUEST, IRV_SNIFF), E(ILE_REQUEST, IRV_DISCONNECT),
    E(ILE_REQUEST, IRV_UNIT_DATA), E(ILE_REQUEST, IRV_DATA),
    E(ILE_LOCAL_BUSY, ILBV_CLEARED),
    CMD(IUC_XID_CMD | PF), RSP(IUR_XID_RSP | PF), CMD(IUC_SNRM_CMD | PF),
    CMD(IUC_UI_CMD | PF), RSP(IUR_UI_RSP | PF), CMD(IUC_TEST_CMD | PF),
    /* IMS_QUERY: 1, 1 */
    E(ILE_TIME_EXPIRE, ITEV_SLOT), RSP(IUR_XID_RSP | PF),
    /* IMS_REPLY: 1, 1 */
    E(ILE_TIME_EXPIRE, ITEV_QUERY), CMD(IUC_XID_CMD | PF),
    /* IMS_CONN: 2, 0 */
    E(ILE_RESPONSE, IRSV_CONNECT), E(ILE_REQUEST, IRV_DISCONNECT),
    /* IMS_SETUP: 1, 6 */
    E(ILE_TIME_EXPIRE, ITEV_F),
    CMD(IUC_SNRM_CMD | PF), RSP(IUR_UA_RSP | PF), RSP(IUR_DM_RSP | PF),
    RSP(IUR_DM_RSP), CMD(IUC_DISC_CMD | PF), CMD(IUC_DISC_CMD),
    /* IMS_XMIT_P: 7, 0 */
    E(ILE_REQUEST, IRV_DATA), E(ILE_REQUEST, IRV_RESET),
    E(ILE_REQUEST, IRV_DISCONNECT), E(ILE_LOCAL_BUSY, ILBV_DETECTED),
    E(ILE_TIME_EXPIRE, ITEV_P), E(ILE_REQUEST, IRV_UNIT_DATA),
    E(ILE_LOCAL_BUSY, ILBV_SXCHG_REQ),
    /* IMS_RECV_P: 2, 14 */
    E(ILE_LOCAL_BUSY, ILBV_DETECTED), E(ILE_TIME_EXPIRE, ITEV_F),
    RSP(0), RSP(IICF_PFBIT), RSP(IUR_UI_RSP), RSP(IUR_UI_RSP | PF),
    RSP(IUR_XID_RSP | PF), RSP(ISR_RR_RSP | ISCF_PFBIT),
    RSP(ISR_REJ_RSP | ISCF_PFBIT), RSP(ISR_SREJ_RSP | ISCF_PFBIT),
    RSP(ISR_RNR_RSP | ISCF_PFBIT), RSP(IUR_FRMR_RSP | PF),
    RSP(IUR_RD_RSP | PF), RSP(IUR_RNRM_RSP | PF),
    E(IEE_RECV_RSP | IEI_SEQINVALID, 0), RSP(IUR_RXCHG | PF),
    /* IMS_RESET_WAIT_P: 2, 0 */
    E(ILE_REQUEST, IRV_RESET), E(ILE_REQUEST, IRV_DISCONNECT),
    /* IMS_RESET_CHECK_P: 2, 0 */
    E(ILE_RESPONSE, IRSV_RESET), E(ILE_REQUEST, IRV_DISCONNECT),
    /* IMS_RESET_P: 1, 2 */
    E(ILE_TIME_EXPIRE, ITEV_F), RSP(IUR_UA_RSP | PF), RSP(IUR_DM_RSP | PF),
    /* IMS_BUSY_P: 4, 0 */
    E(ILE_REQUEST, IRV_DATA), E(ILE_REQUEST, IRV_DISCONNECT),
    E(ILE_LOCAL_BUSY, ILBV_CLEARED), E(ILE_TIME_EXPIRE, ITEV_P),
    /* IMS_BUSY_WAIT_P: 2, 9 */
    E(ILE_TIME_EXPIRE, ITEV_F), E(ILE_LOCAL_BUSY, ILBV_CLEARED),
    RSP(0), RSP(IICF_PFBIT), RSP(IUR_UI_RSP), RSP(IUR_UI_RSP | PF),
    RSP(IUR_XID_RSP | PF), RSP(ISR_RR_RSP | ISCF_PFBIT),
    RSP(ISR_REJ_RSP | ISCF_PFBIT), RSP(ISR_RNR_RSP | ISCF_PFBIT),
    RSP(IUR_RD_RSP | PF),
    /* IMS_PCLOSE: 1, 2 */
    E(ILE_TIME_EXPIRE, ITEV_F), RSP(IUR_UA_RSP | PF), RSP(IUR_DM_RSP | PF),
    /* IMS_XCHG_P: 3, 0 */
    E(ILE_REQUEST, IRV_DISCONNECT), E(ILE_RESPONSE, IRSV_SXCHG),
    E(ILE_TIME_EXPIRE, ITEV_P),
    /* IMS_XWAIT_P: 1, 4 */
    E(ILE_TIME_EXPIRE, ITEV_F),
    CMD(ISC_RR_CMD | ISCF_PFBIT), RSP(IUR_FRMR_RSP | PF),
    RSP(IUR_RD_RSP | PF), CMD(IUC_DISC_CMD | ISCF_PFBIT),
    /* IMS_XMIT_S: 6, 1 */
    E(ILE_REQUEST, IRV_DATA), E(ILE_REQUEST, IRV_RESET),
    E(ILE_REQUEST, IRV_DISCONNECT), E(ILE_LOCAL_BUSY, ILBV_DETECTED),
    E(ILE_REQUEST, IRV_UNIT_DATA), E(ILE_LOCAL_BUSY, ILBV_SXCHG_REQ),
    CMD(ISC_RR_CMD | ISCF_PFBIT),
    /* IMS_RECV_S: 2, 13 */
    E(ILE_LOCAL_BUSY, ILBV_DETECTED), E(ILE_TIME_EXPIRE, ITEV_WD),
    CMD(0), CMD(IICF_PFBIT), CMD(IUC_UI_CMD), CMD(IUC_UI_CMD | PF),
    CMD(IUC_XID_CMD | PF), CMD(ISC_RR_CMD | ISCF_PFBIT),
    CMD(ISC_REJ_CMD | ISCF_PFBIT), CMD(ISC_SREJ_CMD | ISCF_PFBIT),
    CMD(ISC_RNR_CMD | ISCF_PFBIT), CMD(IUC_DISC_CMD | ISCF_PFBIT),
    CMD(IUC_SNRM_CMD | PF), E(IEE_RECV_CMD | IEI_SEQINVALID, 0),
    CMD(IUC_TEST_CMD | PF),
    /* IMS_ERROR_S: 0, 2 */
    CMD(IUC_DISC_CMD | PF), CMD(IUR_DM_RSP | PF),
    /* IMS_RESET_CHECK_S: 2, 0 */
    E(ILE_RESPONSE, IRSV_RESET), E(ILE_REQUEST, IRV_DISCONNECT),
    /* IMS_RESET_S: 1, 3 */
    E(ILE_TIME_EXPIRE, ITEV_WD),
    CMD(IUC_SNRM_CMD | PF), RSP(IUR_DM_RSP | PF), CMD(IUR_DM_RSP | PF),
    /* IMS_BUSY_S: 2, 0 */
    E(ILE_REQUEST, IRV_DATA), E(ILE_LOCAL_BUSY, ILBV_CLEARED),
    /* IMS_BUSY_WAIT_S: 2, 9 */
    E(ILE_TIME_EXPIRE, ITEV_WD), E(ILE_LOCAL_BUSY, ILBV_CLEARED),
    CMD(0), CMD(IICF_PFBIT), CMD(IUC_UI_CMD), CMD(IUC_UI_CMD | PF),
    CMD(IUC_XID_CMD | PF), CMD(ISC_RR_CMD | ISCF_PFBIT),
    CMD(ISC_REJ_CMD | ISCF_PFBIT), CMD(ISC_RNR_CMD | ISCF_PFBIT),
    CMD(IUC_DISC_CMD | PF),
    /* IMS_SCLOSE: 1, 2 */
    E(ILE_TIME_EXPIRE, ITEV_WD), CMD(IUC_DISC_CMD | PF), RSP(IUR_DM_RSP | PF),
    /* IMS_RXWAIT_S: 0, 3 */
    CMD(IUC_XCHG | PF), CMD(IUC_DXCHG | PF), CMD(IUC_DISC_CMD | PF),
    /* IMS_XWAIT_S: 1, 3 */
    E(ILE_TIME_EXPIRE, ITEV_F),
    CMD(IUC_XCHG | PF), CMD(IUC_DISC_CMD | PF), RSP(IUR_RD_RSP | PF),
    /* IMS_POUT: 1, 1 */
    E(ILE_TIME_EXPIRE, ITEV_P), CMD(IUC_XID_CMD | PF),
    /* IMS_SNIFF: 1, 2 */
    E(ILE_TIME_EXPIRE, ITEV_P), CMD(IUC_XID_CMD | PF), CMD(IUC_SNRM_CMD | PF),
    /* IMS_SLEEP: 1, 0 */
    E(ILE_TIME_EXPIRE, ITEV_P),
    /* IMS_SCONN: 0, 1 */
    RSP(IUR_XID_RSP | PF),
    /* IMS_SSETUP: 1, 2 */
    E(ILE_TIME_EXPIRE, ITEV_P), RSP(IUR_UA_RSP | PF), RSP(IUR_DM_RSP | PF),
    /* IMS_FLUSH_DATA: 2, 0 */
    E(ILE_REQUEST, IRV_DATA), E(ILE_RESPONSE, IRSV_STOP_FLUSH),
};

/* the events of a state: how many local ones and in all */
static const byte stateCounts[IMS_COUNT][2] = {
    {7, 13}, {1, 2}, {1, 2}, {2, 2}, {1, 7}, {7, 7}, {2, 16}, {2, 2},
    {2, 2}, {1, 3}, {4, 4}, {2, 11}, {1, 3}, {3, 3}, {1, 5}, {6, 7},
    {2, 15}, {0, 2}, {2, 2}, {1, 4}, {2, 2}, {2, 11}, {1, 3}, {0, 3},
    {1, 4}, {1, 2}, {1, 3}, {1, 1}, {0, 1}, {1, 3}, {2, 2}
};

/* IrlapHandlerTable: per state the start in the lookup table and the number
 * of local events; the last entry is the size of the lookup table */
const byte IrlapHandlerTable[IMS_COUNT * 2 + 1] = {
#define H(s, n)	(s), (n)
    H(0, 7), H(13, 1), H(15, 1), H(17, 2), H(19, 1), H(26, 7), H(33, 2),
    H(49, 2), H(51, 2), H(53, 1), H(56, 4), H(60, 2), H(71, 1), H(74, 3),
    H(77, 1), H(82, 6), H(89, 2), H(104, 0), H(106, 2), H(108, 1),
    H(112, 2), H(114, 2), H(125, 1), H(128, 0), H(131, 1), H(135, 1),
    H(137, 1), H(140, 1), H(141, 0), H(142, 1), H(145, 2),
    147
};

word
IrlapEventTableSize(void)
{
    return IrlapHandlerTable[IMS_COUNT * 2];
}

/* the numbers of events of a state, for the test: {local, all} */
const byte *
IrlapStateEventCounts(IrlapMachineState s)
{
    return stateCounts[s];
}
