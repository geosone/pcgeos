/*
 * portemulatorOpen.c -- opening the port (portemulatorOpen.asm): find a
 * device with an IrCOMM service by discovery, ask its IAS for the LSAP
 * of the service, connect, make the streams, send the line settings;
 * and the server side, the IAS entry of the service.  Port32/ABI.md
 * 13ii.
 */
#include "../ircommInt.h"

/* the IAS names: a length byte and the name */
static const byte ircommClass[] = "\x0b" "IrDA:IrCOMM";
static const byte ircommAttr[] = "\x13" "IrDA:TinyTP:LsapSel";
static const char ircommParameters[] = "Parameters";
static const byte paramOctetSeq[] = {
    ICIP_SERVICE_TYPE, 1, (ICST_3_WIRE | ICST_9_WIRE),
    ICIP_PORT_TYPE, 1, (ICPT_SERIAL | ICPT_PARALLEL),
    ICIP_FIXED_PORT_NAME, 11, 'G', 'E', 'O', 'S', ' ', 'I', 'r', 'C', 'O',
    'M', 'M'
};

/* ------------------------------------------------------- discovery */

/* a device with IrCOMM service: the first service hint says there is
 * another byte, and that one says IrCOMM */
static Boolean CheckDevice(const DiscoveryLog *l, dword *addr)
{
    word size = (word) ((l->DL_flags & DLF_INFO_SIZE) >> DLF_INFO_SIZE_OFFSET);

    if (size < 2)
	return FALSE;
    if (!(l->DL_info[0] & IDSA_EXTENDED))
	return FALSE;
    if (!(l->DL_info[1] & IDSB_IRCOMM))
	return FALSE;
    *addr = l->DL_devAddr;		/* we'll connect to this */
    return TRUE;
}

/* IrCommDiscoveryCallback: openAddr is the first device found; the
 * discovery waits on discoverySem */
static void _pascal DiscoveryCallback(ClientHandle client,
				      IrlmpIndicationOrConfirmation type,
				      word extra, IrlmpCallbackData data,
				      word status)
{
    (void) client;
    (void) extra;
    (void) status;
    if (type != IIC_DISCOVER_DEVICES_CONFIRMATION)
	return;
    {
	optr arr = *(optr *) data;
	MemHandle mh = OptrToHandle(arr);
	word i, n;

	MemLock(mh);
	n = ChunkArrayGetCount(arr);
	for (i = 0; i < n; i++) {
	    dword a;

	    if (CheckDevice((DiscoveryLog *)
			    ChunkArrayElementToPtr(arr, i, NULL), &a)) {
		openAddr = a;
		break;
	    }
	}
	MemUnlock(mh);
    }
    ThreadVSem(discoverySem);
}

/* a random wait of 0 to 63 ticks between two tries */
static void RandomSleep(void)
{
    TimerSleep((word) (TimerGetCount() & 0x3f));
}

/* PortEmulatorDoDiscovery: openAddr; TRUE if there is no device */
static Boolean DoDiscovery(void)
{
    IrlmpLsapSel sel = IRLMP_XID_DISCOVERY_SAP;
    ClientHandle client;
    word attempt = 0;

    if (IrlmpRegister(&sel, 0, (void *) DiscoveryCallback, &client))
	return TRUE;
    for (;;) {
	(void) IrlmpDiscoverDevicesRequest(client, IUTS_6_SLOT);
	(void) ThreadPSem(discoverySem);
	if (openAddr != NO_ADDR) {
	    (void) IrlmpUnregister(client);
	    return FALSE;
	}
	if (++attempt > NUM_DISCOVERY_RETRIES) {
	    (void) IrlmpUnregister(client);
	    return TRUE;
	}
	RandomSleep();
    }
}

/* ------------------------------------------------------------- IAS */

/*
 * PortEmulatorIASCallback: the answer to the IAS query: ircommLSAP (the
 * integer value, its low byte), NO_LSAP if there is none;
 * discoverySem is V'd.  Only the first answer counts (a disconnect
 * after it is no answer).
 */
static void _pascal IasCallback(ClientHandle client,
				IrlmpIndicationOrConfirmation type,
				word extra, IrlmpCallbackData data,
				word status)
{
    byte lsap = NO_LSAP;

    (void) client;
    (void) extra;
    if (type != IIC_GET_VALUE_BY_CLASS_CONFIRMATION)
	return;
    if (iasIgnore)
	return;
    iasIgnore = 1;
    if ((byte) status == IGVBCRC_SUCCESS && data) {
	optr arr = *(optr *) data;
	MemHandle mh = OptrToHandle(arr);
	word size = 0;
	byte *e;

	MemLock(mh);
	if (ChunkArrayGetCount(arr)) {
	    e = (byte *) ChunkArrayElementToPtr(arr, 0, &size);
	    /* the object id (a word), the type, the value */
	    if (size >= 4 && e[2] == IIVT_INTEGER)
		lsap = e[3];
	}
	MemUnlock(mh);
    }
    ircommLSAP = lsap;
    ThreadVSem(discoverySem);
}

/*
 * PortEmulatorGetLSAP: the LSAP of the IrCOMM service of the device
 * (ircommLSAP): up to NUM_IAS_QUERY_RETRIES + 1 queries.  TRUE on an
 * error, else *ias is the IAS client to let go once connected.
 */
static Boolean GetLSAP(ClientHandle *ias)
{
    IrlmpLsapSel sel = IRLMP_ANY_LSAP_SEL;
    IrlmpGetValueByClassRequestArgs a;
    word attempt = 0;

    if (IrlmpRegister(&sel, 0, (void *) IasCallback, ias))
	return TRUE;
    for (;;) {
	a.IGVBCRA_irlapAddr = openAddr;
	a.IGVBCRA_className = (char *) ircommClass;
	a.IGVBCRA_attributeName = (char *) ircommAttr;
	iasIgnore = 0;
	ircommLSAP = NO_LSAP;
	if (IrlmpGetValueByClassRequest(*ias, &a)) {
	    (void) IrlmpUnregister(*ias);
	    return TRUE;
	}
	(void) ThreadPSem(discoverySem);	/* block till callback done */
	if (ircommLSAP != NO_LSAP)
	    return FALSE;
	if (++attempt > NUM_IAS_QUERY_RETRIES) {
	    /* No LSAP found */
	    (void) IrlmpDisconnectIas(*ias);
	    (void) IrlmpUnregister(*ias);
	    return TRUE;
	}
	RandomSleep();
    }
}

/* ---------------------------------------------------------- streams */

/* SetStreamNotifiers: the notifiers the application set before the
 * streams were there go to the input stream */
static void SetStreamNotifiers(IrSerialPortData *p)
{
    StreamNotifier *n[2];
    word event[2] = { SNE_DATA, SNE_ERROR };
    word i;

    n[0] = &p->ISPD_dataEvent;
    n[1] = &p->ISPD_errorEvent;
    for (i = 0; i < 2; i++) {
	DriverRegs r;

	if (n[i]->SN_type == SNM_NONE)
	    continue;
	memset(&r, 0, sizeof(r));
	r.DR_bx = p->ISPD_inStream;
	r.DR_ax = n[i]->SN_type | (event[i] << SNT_EVENT_OFFSET) |
		  SNT_READER;
	r.DR_bp = n[i]->SN_data;
	if (n[i]->SN_type == SNM_MESSAGE) {
	    r.DR_cx = OptrToHandle(n[i]->SN_dest.SND_message);
	    r.DR_dx = OptrToChunk(n[i]->SN_dest.SND_message);
	} else {
	    r.DR_farPtr = n[i]->SN_dest.SND_routine;
	}
	(void) StreamStrategy(DR_STREAM_SET_NOTIFY, &r);
    }
}

/* the input stream (a fixed size), the credit it gives the peer */
static Boolean SetupInputStream(IrSerialPortData *p, GeodeHandle owner,
				word *credits)
{
    DriverRegs r;
    word size = INPUT_STREAM_SIZE;

    p->ISPD_lowWater = size / 4;		/* 1/4 of buffer low thresh */
    p->ISPD_highWater = size - size / 4;	/* 3/4 of buffer high thresh */
    memset(&r, 0, sizeof(r));
    r.DR_ax = size;
    r.DR_bx = owner;
    r.DR_cx = HF_FIXED;
    if (StreamStrategy(DR_STREAM_CREATE, &r))
	return TRUE;
    p->ISPD_inStream = (StreamToken) r.DR_bx;
    *credits = p->ISPD_packetDataSizeIn ? size / p->ISPD_packetDataSizeIn : 1;
    p->ISPD_bytesDealtWith = 0;
    memset(&r, 0, sizeof(r));
    r.DR_bx = p->ISPD_inStream;
    r.DR_ax = STREAM_WRITE;
    r.DR_cx = p->ISPD_highWater;
    (void) StreamStrategy(DR_STREAM_SET_THRESHOLD, &r);
    /* no notification of the writer (PortEmulatorRestart does nothing) */
    memset(&r, 0, sizeof(r));
    r.DR_bx = p->ISPD_inStream;
    r.DR_ax = (SNE_DATA << SNT_EVENT_OFFSET) | SNM_NONE;
    r.DR_bp = 0;
    (void) StreamStrategy(DR_STREAM_SET_NOTIFY, &r);
    SetStreamNotifiers(p);
    return FALSE;
}

/* the output stream and the thread that flushes it */
static Boolean SetupOutputStream(IrSerialPortData *p, GeodeHandle owner)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = p->ISPD_outStreamSize;
    r.DR_bx = owner;
    r.DR_cx = HF_FIXED;
    if (StreamStrategy(DR_STREAM_CREATE, &r))
	return TRUE;
    p->ISPD_outStream = (StreamToken) r.DR_bx;
    ReadIniOutputFlushTime();
    if (IrCommInitThread()) {
	memset(&r, 0, sizeof(r));
	r.DR_bx = p->ISPD_outStream;
	r.DR_ax = STREAM_DISCARD;
	(void) StreamStrategy(DR_STREAM_DESTROY, &r);
	p->ISPD_outStream = 0;
	return TRUE;
    }
    memset(&r, 0, sizeof(r));
    r.DR_bx = p->ISPD_outStream;
    r.DR_ax = SNT_READER | (SNE_DATA << SNT_EVENT_OFFSET) | SNM_ROUTINE;
    r.DR_bp = 0;
    r.DR_farPtr = (void *) PortEmulatorNotify;
    (void) StreamStrategy(DR_STREAM_SET_NOTIFY, &r);
    SetOutputThreshold(p, 0);
    return FALSE;
}

/*
 * PortEmulatorStreamSetup: the streams of a connection; *credits is the
 * credit to give the peer.  TRUE on an error: no streams then.
 */
Boolean PortEmulatorStreamSetup(IrSerialPortData *p, word *credits)
{
    GeodeHandle owner = GeodeGetProcessHandle();

    if (SetupInputStream(p, owner, credits))
	return TRUE;
    if (SetupOutputStream(p, owner)) {
	DriverRegs r;

	memset(&r, 0, sizeof(r));
	r.DR_bx = p->ISPD_inStream;
	r.DR_ax = STREAM_DISCARD;
	(void) StreamStrategy(DR_STREAM_DESTROY, &r);
	p->ISPD_inStream = 0;
	return TRUE;
    }
    return FALSE;
}

/* ----------------------------------------------------- line settings */

/* PortEmulatorSendLineSettings: our DTE (or DCE) setting to the peer */
void PortEmulatorSendLineSettings(IrSerialPortData *p)
{
    byte buf[4];

    buf[0] = 3;				/* clen */
    buf[2] = 1;				/* PL */
    if (p->ISPD_clientRole == SR_DCE) {
	buf[1] = ICCP_DCE;
	buf[3] = p->ISPD_dceSetting;
    } else {
	buf[1] = ICCP_DTE;
	buf[3] = p->ISPD_dteSetting;
    }
    PortEmulatorWriteControlData(p, buf);
}

void PortEmulatorSendInitialLineSettings(IrSerialPortData *p)
{
    PortEmulatorSendLineSettings(p);
}

/* ------------------------------------------------------- connecting */

/*
 * PortEmulatorEstablishConnection: discovery, IAS, connect, streams,
 * the credit and the line settings.  TRUE on an error: there is no
 * connection (the TinyTP client is the caller's to unregister).
 */
Boolean PortEmulatorEstablishConnection(IrSerialPortData *p)
{
    ClientHandle ias;
    IrlmpConnectArgs ca;
    word credits;

    openAddr = NO_ADDR;
    if (DoDiscovery())
	return TRUE;
    if (GetLSAP(&ias))
	return TRUE;
    /* PortEmulatorConnect */
    memset(&ca, 0, sizeof(ca));
    ca.ICA_lsapID.ILI_irlapAddr = openAddr;
    ca.ICA_lsapID.ILI_lsapSel = ircommLSAP;
    ca.ICA_QoS.QOS_flags = QOSF_DEFAULT_PARAMS;
    if (IrCommConnectRequest(p, ias, &ca))
	return TRUE;
    if (PortEmulatorStreamSetup(p, &credits)) {
	/* (the asm leaves the connection up) */
	(void) IrCommDisconnectRequest(p);
	return TRUE;
    }
    IrCommAdvanceTTPCredit(p, credits);
    PortEmulatorSendInitialLineSettings(p);
    return FALSE;
}

/* ---------------------------------------------------------- the IAS */

/*
 * IrAddToIas: the IrCOMM service in the IAS of this device (the server
 * side of an open): the object IrDA:IrCOMM with the LSAP of the port
 * and the parameters.  TRUE on an error.  The entry goes with the
 * client.
 */
Boolean IrAddToIas(IrSerialPortData *p, byte lsap)
{
    word id, count;
    dword sel = lsap;
    Boolean fail = TRUE;

    if (IrdbOpenDatabase())
	return TRUE;
    if (!IrdbCreateEntry((const char *) ircommClass + 1, ircommClass[0],
			 p->ISPD_client, 0, &id) &&
	!IrdbAddAttribute(id, (const char *) ircommAttr + 1, ircommAttr[0],
			  IIVT_INTEGER, &sel, 0, &count) &&
	!IrdbAddAttribute(id, ircommParameters, sizeof(ircommParameters) - 1,
			  IIVT_OCTET_SEQUENCE, paramOctetSeq,
			  sizeof(paramOctetSeq), &count))
	fail = FALSE;
    if (IrdbCloseDatabase())
	fail = TRUE;
    return fail;
}

static const char ircommCategory[] = "IrCOMM";
static const char flushTimeKey[] = "flushTime";

/* ReadIniOutputFlushTime: [IrCOMM] flushTime, in ticks */
void ReadIniOutputFlushTime(void)
{
    word v;

    flushTime = OUTPUT_FLUSH_TIME;
    if (!InitFileReadInteger(ircommCategory, flushTimeKey, &v))
	flushTime = v;
}
