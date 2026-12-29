/*
 * irlapInt.h -- the IRLAP driver in C (Port32/ABI.md 13ig): the constants,
 * frame formats and the station of irlap.def and irlapInt.def.  The 16-bit
 * build keeps the asm; the values are those of the .def files.
 *
 * Stage 1: the wire layer (irlapUtil.c: FCS, escapes, frame writer and
 * reader), the event tables (irlapTables.c) and the event dispatch
 * (irlapEvent.c).  The station keeps the fields of IrlapStation the stage
 * uses; the state machine's actions come with the next stages.
 */
#ifndef _IRLAPINT_H_
#define _IRLAPINT_H_

#include <geos.h>

/* irlap.def */
#define IRLAP_BOF			0xc0
#define IRLAP_EOF			0xc1
#define IRLAP_CONTROL_ESCAPE		0x7d
#define IRLAP_ESCAPE_COMPLEMENT		0x20
#define IRLAP_PPP_INIT_FCS		0xffff
#define IRLAP_PPP_GOOD_FCS		0xf0b8
#define IRLAP_NULL_CONNECTION_ADDR	0x00
/* a broadcast address: 0xf7 shifted left by 1 */
#define IRLAP_BROADCAST_CONNECTION_ADDR	0xfe
#define IRLAP_NULL_DEV_ADDR		0x00000000UL
#define IRLAP_BROADCAST_DEV_ADDR	0xffffffffUL
#define IRLAP_MAX_WINDOWS		8

/* the address field and the connection address: the address in bits 1-7,
 * the command/response bit in bit 0 (IAF_CRBIT, ICA_CR) */
#define IAF_CRBIT			0x01

/* the control field */
#define IUC_SNRM_CMD	0x83
#define IUC_DISC_CMD	0x43
#define IUC_UI_CMD	0x03
#define IUC_XID_CMD	0x2f
#define IUC_TEST_CMD	0xe3
#define IUC_XCHG	0x4f
#define IUC_DXCHG	0xcf
#define IUR_RNRM_RSP	0x83
#define IUR_UA_RSP	0x63
#define IUR_FRMR_RSP	0x87
#define IUR_DM_RSP	0x0f
#define IUR_RD_RSP	0x43
#define IUR_UI_RSP	0x03
#define IUR_XID_RSP	0xaf
#define IUR_TEST_RSP	0xe3
#define IUR_RXCHG	0xcf
#define ISC_RR_CMD	0x01
#define ISC_RNR_CMD	0x05
#define ISC_REJ_CMD	0x09
#define ISC_SREJ_CMD	0x0d
#define ISR_RR_RSP	0x01
#define ISR_RNR_RSP	0x05
#define ISR_REJ_RSP	0x09
#define ISR_SREJ_RSP	0x0d
#define IUCF_PFBIT	0x10	/* also ISCF_PFBIT, IICF_PFBIT */
#define ISCF_PFBIT	0x10
#define IICF_PFBIT	0x10
#define IICF_NS		0x0e	/* bits 1-3 */
#define IICF_NR		0xe0	/* bits 5-7 */
#define ISCF_NR		0xe0

/* the events (IrlapEventID, IrlapLocalEvent, IrlapExternalEvent) */
#define IEE_RECV_RSP	0x00
#define IEE_RECV_CMD	0x01
#define IEI_LOCAL	0x80
#define IEI_SEQINVALID	0x40
#define IEI_BITCR	0x01
#define ILE_REQUEST	(0 | IEI_LOCAL)
#define ILE_RESPONSE	(1 | IEI_LOCAL)
#define ILE_LOCAL_BUSY	(2 | IEI_LOCAL)
#define ILE_TIME_EXPIRE	(3 | IEI_LOCAL)
#define ILE_CONTROL	(4 | IEI_LOCAL)

/* IrlapRequestVector */
#define IRV_DATA	0x80
#define IRV_RESET	0x40
#define IRV_CONNECT	0x20
#define IRV_DISCONNECT	0x10
#define IRV_DISCOVERY	0x08
#define IRV_SNIFF	0x04
#define IRV_UNIT_DATA	0x02
#define IRV_STATUS	0x01
/* IrlapResponseVector */
#define IRSV_RESET	0x80
#define IRSV_CONNECT	0x40
#define IRSV_DISCOVERY	0x20
#define IRSV_STOP_FLUSH	0x10
#define IRSV_SXCHG	0x08
/* IrlapLocalBusyVector */
#define ILBV_DETECTED	0x80
#define ILBV_CLEARED	0x40
#define ILBV_SXCHG_REQ	0x20
/* IrlapTimerExpiredVector */
#define ITEV_P		0x80
#define ITEV_F		0x40
#define ITEV_WD		0x20
#define ITEV_SLOT	0x10
#define ITEV_QUERY	0x08
#define ITEV_SENSE	0x04
#define ITEV_SNIFF	0x02
#define ITEV_SLEEP	0x01

/* IrlapMachineState */
typedef enum {
    IMS_NDM, IMS_QUERY, IMS_REPLY, IMS_CONN, IMS_SETUP, IMS_XMIT_P,
    IMS_RECV_P, IMS_RESET_WAIT_P, IMS_RESET_CHECK_P, IMS_RESET_P,
    IMS_BUSY_P, IMS_BUSY_WAIT_P, IMS_PCLOSE, IMS_XCHG_P, IMS_XWAIT_P,
    IMS_XMIT_S, IMS_RECV_S, IMS_ERROR_S, IMS_RESET_CHECK_S, IMS_RESET_S,
    IMS_BUSY_S, IMS_BUSY_WAIT_S, IMS_SCLOSE, IMS_RXWAIT_S, IMS_XWAIT_S,
    IMS_POUT, IMS_SNIFF, IMS_SLEEP, IMS_SCONN, IMS_SSETUP, IMS_FLUSH_DATA,
    IMS_COUNT
} IrlapMachineState;

/* IrlapStationStatus (irlapInt.def): the flags are not in the asm's bit
 * positions, they are plain bits of a word here */
#define ISS_REMOTE_BUSY		0x0001
#define ISS_FRAME_SENT		0x0002
#define ISS_DISC_FLAG		0x0004
#define ISS_GOING_AWAY		0x0008
#define ISS_PENDING_DISCONNECT	0x0010
#define ISS_YIELD_DATA_XMIT	0x0020
#define ISS_CONNECTION_CONFIRMED 0x0040
#define ISS_MEDIA_BUSY		0x0080
#define ISS_SOCKET_CLIENT	0x0100
#define ISS_IRLAP_CONNECT_PROGRESS 0x0200
#define ISS_CONNECT_REQ_TIMED_OUT 0x0400
#define ISS_SOCKET_LINK_OPEN	0x0800
#define ISS_DISCOVERY_ERROR	0x1000
#define ISS_XMIT_FLAG		0x2000
#define ISS_WARNED_USER		0x4000

/* IrlapExtendedStatus */
#define IES_MIN_TURNAROUND	0x0001
#define IES_HANDLED_1ST_PKT	0x0002
#define IES_DETACHED		0x0004
#define IES_MEMORY_SHORT	0x0008

/* IrlapWindowFlags */
#define IWF_ACK			0x0001
#define IWF_VALID		0x0002
#define IWF_NS_RANGE		0x0004
#define IWF_LAST_FRAGMENT	0x0008
#define IWF_URGENT_EVENT	0x0010

/* a data frame the other side did not acknowledge (IrlapUnackedData) */
typedef struct IrlapUnackedFrame {
    const byte	*data;
    word	size;
    word	seqInfo;
} IrlapUnackedFrame;

/* IrlapCondition (Include/Internal/irlapDr.def) */
typedef enum {
    IC_PRIMARY_CONFLICT, IC_MEDIA_BUSY, IC_CONNECTION_FAILURE,
    IC_SNIFF_CONNECTION_FAILURE, IC_CONNECTION_TIMEOUT_P,
    IC_CONNECTION_TIMEOUT_S, IC_REMOTE_DISCONNECTION,
    IC_INSUFFICIENT_MEMORY, IC_REMOTE_RESET, IC_LOG, IC_DISCOVERY_ABORTED,
    IC_REMOTE_QUERY, IC_MISDELIVERED_FRAME, IC_CRC_CORRUPT_FRAME,
    IC_FRAME_ABORTED, IC_BAD_FRAMING, IC_FRAME_TOO_LARGE,
    IC_FRAME_TOO_SMALL, IC_PORT_CLOSED
} IrlapCondition;

/* the frame buffer sizes (irlapInt.def): a U frame is a discovery XID
 * frame (35 bytes: format, two device addresses, flags, slot, version and
 * the 23 bytes of DiscoveryInfo), the check sum and 64 bytes more; an S
 * frame is the check sum; an I frame the negotiated size, the check sum
 * and the sequence word of the socket interface */
#define IRLAP_DISCOVERY_XID_FRAME_SIZE	35
#define EXTRA_U_FRAME_SIZE		64
#define IRLAP_U_FRAME_MAX_SIZE		(IRLAP_DISCOVERY_XID_FRAME_SIZE + 2 + \
					 EXTRA_U_FRAME_SIZE)
#define IRLAP_S_FRAME_MAX_SIZE		2
#define IRLAP_DEFAULT_IFRAME_SIZE	128

/* one window of the sliding window (IrlapWindow): the data buffer is the
 * glue's, an index here */
typedef struct {
    word	IW_flags;
    word	IW_size;
    word	IW_seqInfo;
    byte	*IW_buf;	/* the data of the frame (owned) */
} IrlapWindow;

/* the parameter ids (irlap.def): the high bit is the negotiation type 1 */
#define IRLAP_BAUD_RATE		0x01
#define IRLAP_MAX_TURN_AROUND	0x82
#define IRLAP_DATA_SIZE		0x83
#define IRLAP_WINDOW_SIZE	0x84
#define IRLAP_NUM_BOF		0x85
#define IRLAP_MIN_TURN_AROUND	0x86
#define IRLAP_LINK_DISCONNECT	0x08
#define IRLAP_NUM_NEGOTIATION_PARAMS 7

/* IrlapConnectionParams: the masks of the supported values (IPBR_, IPMTA_,
 * IPDS_, IPWS_, IPNB_, IPMT_, IPLTT_ of irlapDr.h) */
typedef struct {
    byte	ICP_baudRate;
    byte	ICP_maxTurnAround;
    byte	ICP_dataSize;
    byte	ICP_windowSize;
    byte	ICP_numBof;
    byte	ICP_minTurnAround;
    byte	ICP_linkDisconnect;
    byte	ICP_dataSizeIn;
    byte	ICP_windowSizeIn;
} IrlapConnectionParams;

/* the baud rates of the negotiation as SerialBaud (serialDr.h) */
#define IRLAP_SB_115200	1
#define IRLAP_SB_57600	2
#define IRLAP_SB_38400	3
#define IRLAP_SB_19200	6
#define IRLAP_SB_9600	12
#define IRLAP_SB_2400	48

/* the discovery XID frame (IrlapDiscoveryXidFrame, 35 bytes on the wire) */
#define IRLAP_DISCOVERY_INFO_SIZE	23
#define IRLAP_LAST_DISCOVERY_XID_SLOT	0xff
#define IXFI_DISCOVERY_XID		0x01
#define IXDF_GEN_NEW_DEV_ADDR		0x04
#define IXDF_NUM_SLOTS			0x03
typedef struct __attribute__((packed)) {
    byte	IDXF_formatID;
    dword	IDXF_srcDevAddr;
    dword	IDXF_destDevAddr;
    byte	IDXF_xidFlags;
    byte	IDXF_slotNumber;
    byte	IDXF_version;
    byte	IDXF_discoveryInfo[IRLAP_DISCOVERY_INFO_SIZE];
} IrlapDiscoveryXidFrame;

/* DiscoveryLogFlags (irlapDr.def) as bits of a word */
#define DLF_VALID	0x8000
#define DLF_SOLICITED	0x4000
#define DLF_SNIFF	0x2000
#define DLF_MEDIA_BUSY	0x1000
#define DLF_ABORTED	0x0800
#define DLF_REMOTE	0x0400
#define DLF_INFO_SIZE_SHIFT	4
#define IDT_DISCOVERY		0
#define IDT_ADDRESS_RESOLUTION	1
typedef struct {
    word	DL_flags;
    dword	DL_devAddr;
    byte	DL_info[IRLAP_DISCOVERY_INFO_SIZE];
} IrlapDiscoveryLog;
#define DBF_LOG_RCVD	0x01
/* IrlapStatusIndicationType, IrlapConnectionFlags, QualityOfServiceFlags */
#define IRIT_LOCAL	1
#define IRIT_REMOTE	2
#define ISIT_CONNECTED	1
#define ISIT_BLOCKED	2
#define ISIT_OK		3
#define ISIT_DISCONNECTED	4
#define ICF_SNIFF	0x8000
#define ICF_SOCKET_INIT	0x4000
#define QOSF_DEFAULT_PARAMS	0x8000
#define IRLAP_DEFAULT_F_TIMER_VALUE	30
#define IRLAP_NORMAL_FTIMER_TIMEOUT	30
#define IRLAP_ADDRESS_LEN	16
/* the connection request's QualityOfService (the layout of the port: the
 * parameters as IrlapConnectionParams, the device, the flags) */
typedef struct __attribute__((packed)) {
    IrlapConnectionParams QOS_param;
    dword	QOS_devAddr;
    word	QOS_flags;
} IrlapQos;
typedef struct {
    byte		DLB_flags;
    byte		DLB_lastIndex;
    byte		DLB_maxLogs;
    IrlapDiscoveryLog	DLB_log[1];	/* DLB_maxLogs entries */
} IrlapDiscoveryLogBlock;

/* the indications to the client (NativeIrlapIndication) */
typedef enum {
    NII_DISCOVERY_INDICATION, NII_DISCOVERY_CONFIRMATION,
    NII_UNITDATA_INDICATION, NII_CONNECT_INDICATION,
    NII_CONNECT_CONFIRMATION, NII_DATA_INDICATION, NII_STATUS_INDICATION,
    NII_STATUS_CONFIRMATION, NII_QOS_INDICATION, NII_RESET_INDICATION,
    NII_RESET_CONFIRMATION, NII_DISCONNECT_INDICATION,
    NII_PRIMARY_INDICATION, NII_PRIMARY_CONFIRM
} IrlapIndicationType;

typedef struct {
    IrlapIndicationType	type;
    word		flags;		/* DiscoveryLogFlags of a discovery indication */
    const IrlapDiscoveryLog *log;	/* the remote's log of an indication */
    IrlapDiscoveryLogBlock *block;	/* the log of a confirmation */
    word		status;		/* ISIT_* of a status indication */
    word		condition;	/* IrlapCondition of a disconnect indication */
    dword		devAddr;	/* the remote (connect indication) or ours (confirm) */
    word		connFlags;	/* IrlapConnectionFlags of a socket client's indication */
    const byte		*userAddr;	/* its 16 bytes of address */
    const IrlapConnectionParams *params;	/* the negotiated parameters */
    const byte		*data;		/* the data of a (unit)data indication: valid during the call */
    word		dataSize;
    word		seqInfo;
    word		resetType;	/* IRIT_LOCAL, IRIT_REMOTE */
    word		nUnacked;	/* the frames not acknowledged (disconnect indication) */
    const struct IrlapUnackedFrame *unacked;
} IrlapIndication;

/* what the station needs of its host (the asm's serial driver, timers,
 * client callback and thread); the test or the glue provides it */
/* the line of a station: the serial driver (irlapSerial.c) or a file of a test */
typedef struct {
    void	*ctx;
    int		(*write)(void *ctx, const byte *buf, word len);	/* 0 = ok */
    int		(*read)(void *ctx, byte *buf, word max);	/* bytes, 0 = none */
    void	(*setBaud)(void *ctx, word baud);
} IrlapLine;
typedef struct IrlapPort IrlapPort;

typedef struct {
    void	*ctx;
    /* write the bytes of a frame to the line; TRUE = failed */
    Boolean	(*write)(void *ctx, const byte *buf, word len);
    /* start a timer (ITEV_* kind) of ticks (1/60 s); returns a token
     * (not 0); when it runs out the host posts ILE_TIME_EXPIRE << 8 | kind */
    dword	(*timerStart)(void *ctx, byte kind, word ticks);
    void	(*timerStop)(void *ctx, dword token);
    dword	(*getCount)(void *ctx);		/* the tick counter */
    Boolean	(*mediaBusy)(void *ctx);	/* IrlapCheckMediaBusy */
    void	(*indicate)(void *ctx, const IrlapIndication *ind);
    void	(*sleep)(void *ctx, word ticks);
    void	(*setBaud)(void *ctx, word baud);	/* DR_SERIAL_SET_FORMAT (SerialBaud) */
    /* InitializeNegotiationParams: the parameters of the .ini file (NULL: the defaults) */
    void	(*getParams)(void *ctx, IrlapConnectionParams *p);
} IrlapEnv;

/* an event of the station's queue */
typedef struct {
    word	code;		/* ILE_* / IEE_* << 8 | the vector or control byte */
    word	cx;		/* parameter (for external events: A << 8 | C) */
    dword	dxbp;		/* parameter: a device address */
    byte	*data;		/* the packet of an external event (owned), or NULL */
    word	dataSize;
    byte	expedited;
} IrlapEvent;
#define IRLAP_QUEUE_SIZE	64
typedef struct {
    IrlapEvent	ev[IRLAP_QUEUE_SIZE];
    word	head, count;
    IrlapEvent	pending[IRLAP_QUEUE_SIZE];
    word	nPending;
} IrlapEventQueue;

/* the station: what the stages use of IrlapStation */
typedef struct {
    IrlapMachineState	IS_state;
    word		IS_status;
    word		IS_extStatus;
    byte		IS_connAddr;	/* ICA_ADDR in bits 1-7, ICA_CR bit 0 */
    byte		IS_vs;		/* Vs in bits 1-3 */
    byte		IS_vr;		/* Vr in bits 5-7 */
    byte		IS_rr;		/* consecutive RRs */
    byte		IS_numBof;	/* extra BOFs before a frame */
    word		IS_maxIFrameSizeIn;
    word		IS_cField;	/* the control byte of the last sent frame */
    word		IS_lastCField;	/* address (high) and control (low) of the last frame received */
    word		IS_recvCount;
    IrlapWindow		IS_store[IRLAP_MAX_WINDOWS];
    /* the negotiated connection parameters (irlapNegotiate.c) */
    IrlapConnectionParams IS_connectionParams;
    word		IS_baudRate;		/* SerialBaud */
    word		IS_linkDisconnect;	/* in ticks */
    word		IS_maxTurnAround, IS_remoteMaxTurnAround;	/* ticks */
    word		IS_minTurnAround, IS_remoteMinTurnAround;
    byte		IS_numBofComputed, IS_remoteNumBofComputed;
    word		IS_maxIFrameSize;	/* the remote's: what we send */
    byte		IS_maxWindows, IS_remoteMaxWindows;
    /* the state machine (irlapMachine.c) */
    IrlapMachineState	IS_savedState;
    dword		IS_devAddr;	/* local device address */
    dword		IS_destDevAddr;
    byte		IS_retryCount;
    byte		IS_connFailureCount;
    byte		IS_retryN1, IS_retryN2, IS_retryN3, IS_retryN4;
    dword		IS_pTimer;	/* an env token, 0 = none; the P, WD,
					   slot, query, sense, sniff and sleep timers
					   share it (as in the asm), the F timer is
					   IS_fTimer */
    dword		IS_fTimer;
    dword		IS_lastReceiptTime;
    IrlapDiscoveryXidFrame IS_discoveryXIDFrame;
    IrlapDiscoveryLogBlock *IS_discoveryLogBlock;
    IrlapEnv		IS_env;
    IrlapEventQueue	IS_queue;
    byte		IS_window;	/* available windows for outgoing frames */
    word		IS_sleepTime;
    byte		IS_frmrFrame[3];	/* rejected control, counts, explanation */
    word		IS_pendingData, IS_pendingConnectedData;
    byte		*IS_remoteSnrmFrame;	/* the SNRM frame received (owned) */
    word		IS_remoteSnrmSize;
    word		IS_connFlags;	/* IrlapConnectionFlags of our request */
} IrlapStation;

/* irlapUtil.c */
extern word IrlapCalcFcs(word fcs, const byte *data, word len);
extern word IrlapEncodeFrame(byte *out, word outSize, byte numBof,
			     Boolean socketClient, byte addr, byte ctrl,
			     word seqInfo, const byte *data, word len);
typedef struct {
    int		(*getByte)(void *ctx);	/* byte 0-255, or -1: the stream is closed */
    void	*ctx;
} IrlapByteSource;
typedef struct {
    byte	addr;		/* the address field as received */
    byte	ctrl;		/* the control field as received */
    Boolean	expedited;	/* UI of a connection (PH_reserved IDRT_EXPEDITED) */
    word	dataSize;	/* the bytes after the control field, without the check sum */
    word	bufferSize;	/* the buffer allocated for the frame */
} IrlapRxFrame;
extern Boolean IrlapReadFrame(IrlapStation *st, IrlapByteSource *src,
				     byte *data, word dataMax,
				     IrlapRxFrame *frame, IrlapCondition *err);
extern dword IrlapGenerateRandom32(void);
extern void IrlapSeedRandom(word seed);
extern byte IrlapGenerateRandom8(byte max);
extern byte IrlapGenConnAddr(void);
extern void IrlapSeedRandom(word seed);

/* irlapNegotiate.c */
extern Boolean IrlapNegotiateConnectionParameters(IrlapStation *st,
						  const byte *params, word len);
extern word IrlapGetConnectionParams(const IrlapStation *st, byte *out);
extern void IrlapDefaultConnectionParams(IrlapConnectionParams *p);
extern Boolean IrlapParamValueToMask(const word *table, word value, byte *mask);
extern int IrlapMostSignificantIndex(byte mask);
extern Boolean IrlapLineCapacityCalculation(IrlapStation *st);
extern Boolean IrlapRemoteLineCapacityCalculation(IrlapStation *st);

/* irlapMachine.c */
#define IRLAP_NDM_TEST_FRAME_SIZE	388
#define IRLAP_DISCOVERY_SLOT_TIMEOUT	3
#define IRLAP_CHECK_BUSY_TICKS		(1 + (500 * 60 / 1000))
#define IRLAP_SLEEP_TIMEOUT_TICKS	120
typedef void (*IrlapAction)(IrlapStation *st, IrlapEvent *ev);
typedef Boolean (*IrlapDefaultHandler)(IrlapStation *st, IrlapEvent *ev);
extern void IrlapInitStation(IrlapStation *st, const IrlapEnv *env,
			     dword devAddr);
extern void IrlapApplyDefaultConnectionParams(IrlapStation *st);
extern void IrlapApplyConnectionParameters(IrlapStation *st);
extern void IrlapInitConnectionState(IrlapStation *st);
extern void IrlapChangeState(IrlapStation *st, IrlapMachineState s);
extern Boolean IrlapCheckMediaBusy(IrlapStation *st);
extern Boolean IrlapSendPacket(IrlapStation *st, byte addr, byte ctrl,
			       word seqInfo, const byte *data, word len);
extern Boolean IrlapSendUFrame(IrlapStation *st, byte addr, byte ctrl,
			       const byte *data, word len);
extern Boolean IrlapSendSFrame(IrlapStation *st, byte cmd);
extern void IrlapPostEvent(IrlapStation *st, const IrlapEvent *ev);
extern void IrlapPostLocal(IrlapStation *st, word code, word cx, dword dxbp);
extern void IrlapPostLocalData(IrlapStation *st, word code, word cx, dword dxbp,
			       const void *data, word len);
extern void IrlapInitializeNegotiationParams(IrlapStation *st);
extern Boolean IrlapNegotiateFromFrame(IrlapStation *st, const byte *frame,
				       word len);
extern void IrlapRegisterConnect(void);
extern void IrlapSendUnitdata(IrlapStation *st, byte al, const IrlapEvent *ev, word cx);
extern void IrlapSendDataWithPFbitClear(IrlapStation *st, IrlapEvent *ev);
extern void IrlapSendDataWithPFbitSet(IrlapStation *st, IrlapEvent *ev);
extern void IrlapResendRejFrames(IrlapStation *st, byte ctrl);
extern void IrlapResendSrejFrame(IrlapStation *st, byte ctrl);
extern void IrlapDataIndication(IrlapStation *st, const IrlapEvent *ev);
extern void IrlapUnitdataIndication(IrlapStation *st, const IrlapEvent *ev);
extern void IrlapResetIndication(IrlapStation *st, word type);
extern void IrlapResetConfirm(IrlapStation *st);
extern void IrlapCheckRecoverFromBlocked(IrlapStation *st);
extern void IrlapSendSnrmPacket(IrlapStation *st, word flags);
extern void IrlapRegisterPXfer(void);
extern void IrlapRegisterSXfer(void);
extern void IrlapRegisterSXfer2(void);
extern void IrlapRegisterXchg(void);
extern void IrlapRegisterSniff(void);
extern void IrlapConnectConfirm(IrlapStation *st);
extern void RecvDiscoveryXidCmdNDM(IrlapStation *st, IrlapEvent *ev);
extern void RecvDiscCmdRECV_S(IrlapStation *st, IrlapEvent *ev);
extern void RecvRdRspRECV_P(IrlapStation *st, IrlapEvent *ev);
extern void PTimerExpiredXMIT_P(IrlapStation *st, IrlapEvent *ev);
extern void DisconnectRequestXMIT_P(IrlapStation *st, IrlapEvent *ev);
extern void IrlapPostEventFront(IrlapStation *st, const IrlapEvent *ev);
extern void IrlapPostLocalDataEx(IrlapStation *st, word code, word cx, dword dxbp,
				 const void *data, word len, Boolean front);
#define PXF_DENIED	0x8000
#define PXF_TIMEOUT	0x4000
#define MIN_RANDOM_BACKOFF	5
#define MAX_RANDOM_BACKOFF	20
extern void IrlapPrepareFrmrFrame(IrlapStation *st, byte ctrl, byte explanation);
extern void IrlapSendFrmrFrame(IrlapStation *st);
extern void IrlapSendIFrame(IrlapStation *st, byte pf, const byte *data, word len, word seqInfo);
extern void IrlapStartPTimer(IrlapStation *st);
extern void IrlapStopPTimer(IrlapStation *st);
extern void IrlapStopAllTimers(IrlapStation *st);
extern void IrlapUpdateNrReceived(IrlapStation *st, byte ctrl);
extern void IrlapReleaseBufferedData(IrlapStation *st);
extern void IrlapStartWDTimer(IrlapStation *st);
extern void IrlapStopCWDTimer(IrlapStation *st);
extern void IrlapStartFTimer(IrlapStation *st);
extern void IrlapStopFTimer(IrlapStation *st);
extern void IrlapStatusIndication(IrlapStation *st, word type);
extern void IrlapDisconnectIndication(IrlapStation *st, word condition);
extern void IrlapPostFrame(IrlapStation *st, byte addr, byte ctrl,
			   const byte *data, word len);
extern void IrlapPostTimer(IrlapStation *st, byte kind);
extern word IrlapRunEvents(IrlapStation *st);
extern int IrlapProcessEvent(IrlapStation *st, IrlapEvent *ev);
extern IrlapAction IrlapActionTable[];
extern IrlapDefaultHandler IrlapDefaultHandlerTable[IMS_COUNT];
extern const char *const IrlapActionNames[];
extern void IrlapRegisterActions(void);
extern void IrlapRegisterAction(const char *name, IrlapAction fn);
extern void IrlapFreeEvent(IrlapEvent *ev);
extern void IrlapStartTimer(IrlapStation *st, dword *slot, byte kind, word ticks);
extern void IrlapStopTimer(IrlapStation *st, dword *slot);

/* irlapDiscovery.c */
extern void IrlapDiscoveryIndication(IrlapStation *st, word flags,
				     const IrlapDiscoveryXidFrame *frame);
extern void IrlapDiscoveryConfirm(IrlapStation *st);
extern void IrlapRegisterDiscovery(void);

/* irlapTables.c, irlapEvent.c */
#define IRLAP_NOT_APPLICABLE	(-1)
#define IRLAP_DEFAULT_HANDLING	(-2)
extern int IrlapEventHandlerIndex(IrlapStation *st, word *ev);
extern const byte *IrlapStateEventCounts(IrlapMachineState s);
extern Boolean IrlapDetectInvalidControlField(IrlapStation *st, word *ev);
extern Boolean IrlapCheckForInvalidFrame(byte ctrl);
extern word IrlapEventTableSize(void);
extern const byte IrlapStateLocalEventTable[IMS_COUNT * 4];
extern const word IrlapStateLookupTable[];
extern const byte IrlapHandlerTable[];


extern Boolean IrlapSerialOpen(IrlapLine *line, word port, word baud);
extern void IrlapSerialClose(IrlapLine *line);
extern IrlapPort *IrlapPortCreate(const IrlapLine *line, dword devAddr,
				  void (*indicate)(void *ctx, const IrlapIndication *ind),
				  void *ictx);
extern IrlapStation *IrlapPortStation(IrlapPort *p);
extern void IrlapPortTick(IrlapPort *p);
extern void IrlapPortDestroy(IrlapPort *p);
extern void IrlapFreeStation(IrlapStation *st);

#endif
