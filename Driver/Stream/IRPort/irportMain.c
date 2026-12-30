/*
 * irportMain.c -- the IR port driver (irport.geo) in C, beside
 * irportMain.asm: a stream driver whose port is a printer reached over
 * IrDA (the IrLPT protocol).  Port32/ABI.md 13ii.
 *
 * DR_STREAM_OPEN takes the nickname of the printer (the handle of a
 * block: the character set byte, the name, a zero byte) and finds it
 * by discovery (a device whose first service hint says "printer" and
 * whose name matches), asks its IAS for the LSAP of the IrLPT object
 * and connects to it; the stream of the port is a stream of the Stream
 * driver, and what the caller writes is sent in packets of the size
 * IrLAP negotiated, from the notification of the stream's reader (here:
 * SendData).  The driver reads nothing: DR_STREAM_READ fails.
 *
 * The asm uses the word ISD_stream both as the stream and as the state
 * of the connection (-1 free, 0 connecting, 1 connected, else the
 * stream); here the state is a field of its own.  Everything else is as
 * in the asm; the places where the C code differs are marked.
 */
#include <geos.h>
#include <driver.h>
#include <geosdriver.h>
#include <heap.h>
#include <lmem.h>
#include <chunkarr.h>
#include <sem.h>
#include <timer.h>
#include <geode.h>
#include <string.h>
#include <streamC.h>
#include <Internal/streamDr.h>
#include <Internal/strDrInt.h>
#include "netutils32.h"
#include "irlmp.h"

#define NUM_ISD_ENTRIES		4	/* 4 should be plenty */

#ifndef PERROR_FATAL
#define PERROR_FATAL		0x18	/* Internal/printDr.h */
#endif

typedef enum {
    ISD_FREE,			/* the slot is not in use */
    ISD_CONNECTING,		/* the connect request is out */
    ISD_CONNECTED,		/* connected, the stream not made yet */
    ISD_OPEN			/* the port is open */
} IsdState;

#define ISDF_FLUSHING		0x0001	/* send the last partial packet */
#define ISDF_ERROR		0x0002	/* an error was reported */

typedef struct {
    ClientHandle	client;		/* IrLMP client handle */
    IsdState		state;
    StreamToken		stream;
    word		packetSize;	/* negotiated, less the IrLMP header */
    HugeLMemHandle	hugelmem;	/* for allocating packets */
    word		flags;
} IrportStrData;

static IrportStrData isd[NUM_ISD_ENTRIES];

static SemaphoreHandle slotAllocSem;	/* protects the allocation of a unit */
static SemaphoreHandle discoverySem;	/* blocks until discovery is done */
static SemaphoreHandle statusSem;	/* blocks until the status is in */

static dword openAddr;			/* address of the printer */
static MemHandle openNick;		/* the nickname looked for */
static byte lptLSAP;			/* LSAP of the printer's IrLPT */
static byte iasIgnore;			/* set after the first IAS answer: a
					   disconnect while connecting to the
					   LSAP is not for discoverySem */
static ConnectionStatus connStatus;	/* IrLAP status */

#define NO_ADDR			0xffffffffUL
#define NO_LSAP			0xff

/* -------------------------------------------------------- discovery */

/* the name of the device looked for: TRUE if this log entry is it,
 * with its address in *addr */
static Boolean CheckDevice(const DiscoveryLog *l, const byte *nick,
			   word nickSize, dword *addr)
{
    word size, i;
    const byte *info;

    /* make sure the thing is a printer */
    if (!(l->DL_info[0] & IDSA_PRINTER))
	return FALSE;
    size = (word) ((l->DL_flags & DLF_INFO_SIZE) >> DLF_INFO_SIZE_OFFSET);
    /* skip over the service hints to get to the nickname */
    info = l->DL_info;
    do {
	if (!size)
	    return FALSE;
	size--;
	info++;
    } while (info[-1] & IDSA_EXTENDED);
    /* compare the nicknames: all the bytes the frame has after the hints
     * (the name is followed by zeros there), and the name wanted must end
     * there.  The asm expects the block to be padded with zeros as far as
     * the frame goes and reads what is behind a shorter one; here a
     * shorter block ends in zeros. */
    for (i = 0; i < size; i++)
	if (info[i] != (i < nickSize ? nick[i] : 0))
	    return FALSE;
    if (size < nickSize && nick[size] != 0)
	return FALSE;			/* the name wanted is longer */
    *addr = l->DL_devAddr;
    return TRUE;
}

/*
 * IrportDiscoveryCallback: the IrLMP callback for discovery being
 * complete; looks for the nickname in the devices found and sets
 * openAddr if it is there.  discoverySem is V'd.
 */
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
	byte *nick = (byte *) MemLock(openNick);
	word nickSize = (word) MemGetInfo(openNick, MGIT_SIZE);
	word i, n;

	MemLock(mh);
	n = ChunkArrayGetCount(arr);
	for (i = 0; i < n; i++) {
	    dword a;

	    if (CheckDevice((DiscoveryLog *)
			    ChunkArrayElementToPtr(arr, i, NULL), nick,
			    nickSize, &a)) {
		openAddr = a;
		break;
	    }
	}
	MemUnlock(mh);
	MemUnlock(openNick);
    }
    ThreadVSem(discoverySem);
}

/*
 * IrportDiscoverPrinter: the address of the printer to talk to.  TRUE
 * if it was not found (*err); else *discovery is the client to
 * unregister once the IAS client is registered.
 */
static Boolean DiscoverPrinter(ClientHandle *discovery, word *err)
{
    IrlmpLsapSel sel = IRLMP_XID_DISCOVERY_SAP;

    if (IrlmpRegister(&sel, 0, (void *) DiscoveryCallback, discovery)) {
	*err = STREAM_NO_DEVICE;
	return TRUE;
    }
    (void) IrlmpDiscoverDevicesRequest(*discovery, IUTS_6_SLOT);
    ThreadPSem(discoverySem);
    if (openAddr == NO_ADDR) {
	(void) IrlmpUnregister(*discovery);
	*err = STREAM_NO_DEVICE;
	return TRUE;
    }
    return FALSE;
}

/* ------------------------------------------------------------- IAS */

static const byte irlptClass[] = "\x05" "IrLPT";
static const byte irlptAttr[] = "\x12" "IrDA:IrLMP:LsapSel";
/* the JetEye 9580 has a misspelled attribute */
static const byte jeteyeAttr[] = "\x12" "IrDA:IrLMP:LSAPSel";
static const byte ircommClass[] = "\x0b" "IrDA:IrCOMM";

/*
 * IrportIasCallback: the answer to the IAS query; lptLSAP is the LSAP
 * (the first value, an integer), NO_LSAP on an error; discoverySem is
 * V'd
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
    /* (a disconnect after the first answer is not an answer) */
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
	    /* IrlmpIasIdAndValue as the library builds it: the object id
	     * (a word), the type, the value (a dword); the LSAP is the
	     * low byte of an integer */
	    if (size >= 4 && e[2] == IIVT_INTEGER)
		lsap = e[3];
	}
	MemUnlock(mh);
    }
    lptLSAP = lsap;
    ThreadVSem(discoverySem);
}

/* one query of the IAS: the LSAP or NO_LSAP */
static byte AskIas(const IrlmpGetValueByClassRequestArgs *a, ClientHandle c)
{
    iasIgnore = 0;
    lptLSAP = NO_LSAP;
    (void) IrlmpGetValueByClassRequest(
	c, (IrlmpGetValueByClassRequestArgs *) a);
    ThreadPSem(discoverySem);
    return lptLSAP;
}

/*
 * IrportGetLsap: talk to the printer to get the LSAP to connect to;
 * the discovery client is unregistered.  TRUE on an error (*err); else
 * *lsap is the LSAP and *ias the client to unregister after the
 * connect.
 */
static Boolean GetLsap(ClientHandle discovery, word unit, byte *lsap,
		       ClientHandle *ias, word *err)
{
    IrlmpLsapSel sel = IRLMP_ANY_LSAP_SEL;
    IrlmpGetValueByClassRequestArgs a;
    IrlmpError e;
    byte l;

    e = IrlmpRegister(&sel, unit, (void *) IasCallback, ias);
    /* unregister the discovery client now, before checking the error */
    (void) IrlmpUnregister(discovery);
    if (e) {
	*err = STREAM_NO_DEVICE;
	return TRUE;
    }
    a.IGVBCRA_irlapAddr = openAddr;
    a.IGVBCRA_className = (char *) irlptClass;
    a.IGVBCRA_attributeName = (char *) irlptAttr;
    l = AskIas(&a, *ias);
    if (l == NO_LSAP) {
	a.IGVBCRA_attributeName = (char *) jeteyeAttr;
	l = AskIas(&a, *ias);
    }
    if (l == NO_LSAP) {
	/* also check the class IrDA:IrCOMM */
	a.IGVBCRA_className = (char *) ircommClass;
	a.IGVBCRA_attributeName = (char *) irlptAttr;
	l = AskIas(&a, *ias);
    }
    if (l == NO_LSAP) {
	/* disconnect from the IAS; if there is an error, the client
	 * handle is removed from IrLMP by hand */
	(void) IrlmpDisconnectIas(*ias);
	(void) IrlmpUnregister(*ias);
	*err = STREAM_NO_DEVICE;
	return TRUE;
    }
    *lsap = l;
    return FALSE;
}

/* ---------------------------------------------------------- connect */

static void MaybeFreeData(word size, optr data)
{
    if (size)
	(void) HugeLMemFree(data);
}

/* the data size IrLAP negotiated (ICP_dataSize is a mask of the sizes
 * 64 ... 2048, bit 0 the smallest): the largest */
static word PacketSizeOf(byte mask)
{
    word size = 8192;

    /* the asm shifts the mask until the sign bit is set (and loops
     * for ever on an empty one: here the smallest size) */
    if (!(mask & 0x7f))
	return 64 - IRLMP_HEADER_SIZE;
    do {
	size >>= 1;
	mask <<= 1;
    } while (!(mask & 0x80));
    return (word) (size - IRLMP_HEADER_SIZE);
}

/*
 * IrportCallback: the IrLMP callback for the connection to the printer
 */
static void _pascal IrportCallback(ClientHandle client,
				   IrlmpIndicationOrConfirmation type,
				   word unit, IrlmpCallbackData data,
				   word status)
{
    IrportStrData *d = &isd[unit];

    (void) client;
    switch (type) {
    case IIC_STATUS_CONFIRMATION:
	connStatus = status;
	ThreadVSem(statusSem);
	break;
    case IIC_CONNECT_CONFIRMATION: {
	IrlmpConnectArgs *a = data;

	MaybeFreeData(a->ICA_dataSize, a->ICA_data);
	d->packetSize = PacketSizeOf(
	    (byte) a->ICA_QoS.QOS_param.ICP_dataSize);
	d->state = ISD_CONNECTED;
	ThreadVSem(discoverySem);
	break;
    }
    case IIC_DISCONNECT_INDICATION: {
	IrlmpDataArgs *a = data;

	MaybeFreeData(a->IDA_dataSize, a->IDA_data);
	if (d->state == ISD_CONNECTING) {
	    ThreadVSem(discoverySem);
	} else if (d->state == ISD_OPEN) {
	    /* indicate an error */
	    DriverRegs r;

	    d->flags |= ISDF_ERROR;
	    memset(&r, 0, sizeof(r));
	    r.DR_bx = d->stream;
	    r.DR_cx = PERROR_FATAL;
	    r.DR_ax = (dword) STREAM_READ;
	    (void) StreamStrategy(DR_STREAM_SET_ERROR, &r);
	}
	break;
    }
    case IIC_DATA_INDICATION:
    case IIC_UDATA_INDICATION: {
	IrlmpDataArgs *a = data;

	MaybeFreeData(a->IDA_dataSize, a->IDA_data);
	break;
    }
    default:
	break;
    }
}

/*
 * IrportConnect: connect to the printer at the LSAP; the IAS client is
 * unregistered.  TRUE on an error (*err); else *client is the client.
 */
static Boolean Connect(ClientHandle ias, byte lsap, word unit,
		       ClientHandle *client, word *err)
{
    IrlmpLsapSel sel = IRLMP_ANY_LSAP_SEL;
    IrlmpConnectArgs ca;
    Boolean fail = FALSE;

    if (IrlmpRegister(&sel, unit, (void *) IrportCallback, client)) {
	*err = STREAM_CANNOT_ALLOC;
	fail = TRUE;
    } else {
	isd[unit].state = ISD_CONNECTING;
	memset(&ca, 0, sizeof(ca));
	ca.ICA_dataSize = 0;		/* no extra data, thanks */
	ca.ICA_lsapID.ILI_irlapAddr = openAddr;
	ca.ICA_lsapID.ILI_lsapSel = lsap;
	ca.ICA_QoS.QOS_flags = QOSF_DEFAULT_PARAMS;
	(void) IrlmpConnectRequest(*client, &ca);
	ThreadPSem(discoverySem);
	if (isd[unit].state != ISD_CONNECTED) {
	    (void) IrlmpUnregister(*client);
	    *err = STREAM_NO_DEVICE;
	    fail = TRUE;
	}
    }
    (void) IrlmpDisconnectIas(ias);
    (void) IrlmpUnregister(ias);
    return fail;
}

/* ------------------------------------------------------------- send */

/*
 * IrportSendData: the stream driver calls to empty the buffer: while
 * there are as many bytes as the packet size (or any, if the stream is
 * lingering or being flushed by the close), packets are made of them
 * and sent.
 */
static void SendData(word unit)
{
    IrportStrData *d = &isd[unit];
    StreamToken s = d->stream;
    StreamData *sd = StreamDataOf(s);
    word size = d->packetSize;
    DriverRegs r;

    /* If a block larger than twice the size of the output buffer is
     * written, there is a problem in receiving the notification for the
     * second time: force the issue by pretending we were not notified. */
    sd->SD_state &= ~SS_RDATA;
    for (;;) {
	optr buf;
	IrlmpDataArgs da;
	word got;
	word avail;

	memset(&r, 0, sizeof(r));
	r.DR_ax = (dword) STREAM_READ;
	r.DR_bx = s;
	(void) StreamStrategy(DR_STREAM_QUERY, &r);
	avail = (word) r.DR_ax;
	if (avail < size) {
	    if (!(d->flags & ISDF_FLUSHING) && !(sd->SD_state & SS_LINGERING))
		break;
	    if (!avail)
		break;
	    size = avail;
	}
	/* size bytes to put in the packet, room for the header too */
	if (HugeLMemAllocLock(d->hugelmem,
			      (word) (size + IRLMP_HEADER_SIZE), FOREVER_WAIT,
			      &buf)) {
	    memset(&r, 0, sizeof(r));
	    r.DR_ax = (dword) STREAM_READ;
	    r.DR_bx = s;
	    (void) StreamStrategy(DR_STREAM_FLUSH, &r);
	    break;
	}
	memset(&r, 0, sizeof(r));
	r.DR_ax = STREAM_BLOCK;
	r.DR_bx = s;
	r.DR_cx = size;
	r.DR_dsSi = (byte *) LMemDeref(buf) + IRLMP_HEADER_SIZE;
	(void) StreamStrategy(DR_STREAM_READ, &r);
	got = (word) r.DR_cx;
	HugeLMemUnlock(OptrToHandle(buf));
	da.IDA_dataSize = got;
	da.IDA_dataOffset = IRLMP_HEADER_SIZE;
	da.IDA_data = buf;
	if (IrlmpDataRequest(d->client, &da)) {
	    (void) HugeLMemFree(da.IDA_data);
	    memset(&r, 0, sizeof(r));
	    r.DR_ax = (dword) STREAM_READ;
	    r.DR_bx = s;
	    (void) StreamStrategy(DR_STREAM_FLUSH, &r);
	    break;
	}
    }
}

/* the notification of the stream's reader: the unit is the data */
static void _pascal SendNotify(word unit, word value, word side)
{
    (void) value;
    (void) side;
    SendData(unit);
}

/* ------------------------------------------------------------- open */

/*
 * DR_STREAM_OPEN: bx = the nickname (a block), dx = the size of the
 * output buffer; returns bx = the unit
 */
static Boolean Open(DriverRegs *r)
{
    word bufSize = (word) r->DR_dx, unit, err = 0;
    ClientHandle discovery, ias, client;
    byte lsap;
    IrportStrData *d;
    DriverRegs sr;

    ThreadPSem(slotAllocSem);		/* avoid collisions */
    for (unit = 0; unit < NUM_ISD_ENTRIES; unit++)
	if (isd[unit].state == ISD_FREE)
	    break;
    if (unit == NUM_ISD_ENTRIES) {
	/* amazing as it may seem, we have allocated four slots */
	r->DR_ax = STREAM_CANNOT_ALLOC;
	ThreadVSem(slotAllocSem);
	return TRUE;
    }
    d = &isd[unit];
    /* zero-init the client handle, so that we know if the connection
     * was ever established */
    memset(d, 0, sizeof(*d));
    d->state = ISD_CONNECTING;		/* taken */
    openAddr = NO_ADDR;
    openNick = (MemHandle) r->DR_bx;
    if (DiscoverPrinter(&discovery, &err) ||
	GetLsap(discovery, unit, &lsap, &ias, &err) ||
	Connect(ias, lsap, unit, &client, &err)) {
	d->state = ISD_FREE;
	r->DR_ax = err;
	ThreadVSem(slotAllocSem);
	return TRUE;
    }
    d->client = client;
    /* If the negotiated data size is larger than the requested buffer
     * size, adjust the buffer size so that it has room for all the
     * data of a packet. */
    if (bufSize < d->packetSize)
	bufSize = d->packetSize;
    memset(&sr, 0, sizeof(sr));
    sr.DR_ax = bufSize;
    sr.DR_bx = GeodeGetProcessHandle();
    sr.DR_cx = HF_FIXED;
    if (StreamStrategy(DR_STREAM_CREATE, &sr)) {
	word e = (word) sr.DR_ax;

	d->client = 0;
	(void) IrlmpUnregister(client);
	d->state = ISD_FREE;
	r->DR_ax = e;
	ThreadVSem(slotAllocSem);
	return TRUE;
    }
    d->stream = (StreamToken) sr.DR_bx;
    d->state = ISD_OPEN;
    ThreadVSem(slotAllocSem);
    /* set up a notification so that we can send out the stream buffer
     * when it gets full: we are the reader */
    memset(&sr, 0, sizeof(sr));
    sr.DR_bx = d->stream;
    sr.DR_ax = SNT_READER | (SNE_DATA << SNT_EVENT_OFFSET) | SNM_ROUTINE;
    sr.DR_bp = unit;
    sr.DR_farPtr = (void *) SendNotify;
    (void) StreamStrategy(DR_STREAM_SET_NOTIFY, &sr);
    /* how often to be notified: the packet size */
    memset(&sr, 0, sizeof(sr));
    sr.DR_bx = d->stream;
    sr.DR_ax = (dword) STREAM_READ;
    sr.DR_cx = d->packetSize;
    (void) StreamStrategy(DR_STREAM_SET_THRESHOLD, &sr);
    /* we have no error handler */
    memset(&sr, 0, sizeof(sr));
    sr.DR_bx = d->stream;
    sr.DR_ax = SNT_READER | (SNE_ERROR << SNT_EVENT_OFFSET) | SNM_NONE;
    (void) StreamStrategy(DR_STREAM_SET_NOTIFY, &sr);
    /* limit the amount of pending data */
    d->hugelmem = HugeLMemCreate(8, 512, 2048);
    if (!d->hugelmem) {
	/* couldn't create the HugeLMem heap: destroy the stream and
	 * unregister the client */
	ClientHandle c = d->client;

	memset(&sr, 0, sizeof(sr));
	sr.DR_bx = d->stream;
	sr.DR_ax = STREAM_DISCARD;
	(void) StreamStrategy(DR_STREAM_DESTROY, &sr);
	d->client = 0;
	(void) IrlmpUnregister(c);
	d->state = ISD_FREE;
	r->DR_ax = STREAM_CANNOT_ALLOC;
	return TRUE;
    }
    r->DR_bx = unit;
    return FALSE;
}

/* ------------------------------------------------------------ close */

/*
 * DR_STREAM_CLOSE: ax = STREAM_LINGER or STREAM_DISCARD
 */
static void Close(word unit, sword how)
{
    IrportStrData *d = &isd[unit];
    ClientHandle c;
    HugeLMemHandle h;
    StreamToken s;
    DriverRegs r;

    if (how != STREAM_DISCARD) {
	/* send out any remaining partial packet before waiting for the
	 * data to be transmitted (the flag makes SendData send it) */
	d->flags |= ISDF_FLUSHING;
	SendData(unit);
	d->flags &= ~ISDF_FLUSHING;
	/* wait for the data to be acknowledged */
	for (;;) {
	    if (!d->client)
		break;			/* someone else closed while we waited */
	    if (IrlmpStatusRequest(d->client)) {
		/* the connection is already hosed: report it, unless
		 * that was done before */
		if (!(d->flags & ISDF_ERROR)) {
		    memset(&r, 0, sizeof(r));
		    r.DR_bx = d->stream;
		    r.DR_cx = PERROR_FATAL;
		    r.DR_ax = (dword) STREAM_READ;
		    (void) StreamStrategy(DR_STREAM_SET_ERROR, &r);
		}
		break;
	    }
	    ThreadPSem(statusSem);
	    if (!(connStatus & CS_UNACKED_DATA))
		break;			/* no more unacked data */
	    TimerSleep(120);		/* 2 secs */
	}
    }
    /* destroy the HugeLMem and the stream (the HugeLMem first, to
     * unblock anyone blocked waiting on HugeLMemAllocLock) */
    h = d->hugelmem;
    d->hugelmem = 0;
    if (h)
	(void) HugeLMemDestroy(h);
    s = d->stream;
    d->stream = 0;
    d->state = ISD_FREE;		/* mark the stream free */
    if (s) {
	memset(&r, 0, sizeof(r));
	r.DR_bx = s;
	r.DR_ax = (dword) how;
	(void) StreamStrategy(DR_STREAM_DESTROY, &r);
    }
    c = d->client;
    d->client = 0;
    if (c) {
	/* only unregister with IrLMP if it was not done already */
	IrlmpDataArgs da;

	memset(&da, 0, sizeof(da));
	(void) IrlmpDisconnectRequest(c, &da, IDR_USER_REQUEST);
	(void) IrlmpUnregister(c);
    }
}

/* ---------------------------------------------------------- strategy */

static Boolean IrportStrategy(word function, DriverRegs *r)
{
    IrportStrData *d;
    Boolean carry;
    DriverRegs w;
    dword unitNo;

    switch (function) {
    case DR_INIT:
	slotAllocSem = ThreadAllocSem(1);
	discoverySem = ThreadAllocSem(0);
	statusSem = ThreadAllocSem(0);
	return FALSE;
    case DR_EXIT:
	ThreadFreeSem(slotAllocSem);
	ThreadFreeSem(discoverySem);
	ThreadFreeSem(statusSem);
	return FALSE;
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	return FALSE;
    case DR_STREAM_GET_DEVICE_MAP:
	/* (the asm passes the call on to the Stream driver with a stream
	 * read from a slot the port number does not name: none here) */
	r->DR_ax = 0;
	return FALSE;
    case DR_STREAM_OPEN:
	return Open(r);
    case DRV_ESC_QUERY_ESC:
	r->DR_ax = 0;			/* no escapes */
	return FALSE;
    default:
	break;
    }
    /* the rest is about an open unit */
    if (r->DR_bx >= NUM_ISD_ENTRIES || isd[r->DR_bx].state != ISD_OPEN) {
	r->DR_ax = STREAM_CLOSED;
	return TRUE;
    }
    d = &isd[r->DR_bx];
    switch (function) {
    case DR_STREAM_CLOSE:
	Close((word) r->DR_bx, (sword) r->DR_ax);
	return FALSE;
    case DR_STREAM_SET_NOTIFY:
	/* we do no reads: the caller may set the writing side only */
	if (r->DR_ax & SNT_READER)
	    return FALSE;
	/* FALLTHROUGH */
    case DR_STREAM_GET_ERROR:
    case DR_STREAM_SET_ERROR:
    case DR_STREAM_FLUSH:
    case DR_STREAM_SET_THRESHOLD:
    case DR_STREAM_QUERY:
	/* the stream driver, as the writer of the stream */
	w = *r;
	unitNo = r->DR_bx;
	if (function != DR_STREAM_SET_NOTIFY)
	    w.DR_ax = (dword) STREAM_WRITE;
	w.DR_bx = d->stream;
	carry = StreamStrategy(function, &w);
	*r = w;
	r->DR_bx = unitNo;
	return carry;
    case DR_STREAM_READ:		/* written only */
	r->DR_cx = 0;
	r->DR_ax = STREAM_CLOSED;
	return TRUE;
    case DR_STREAM_READ_BYTE:
	r->DR_ax = STREAM_CLOSED;
	return TRUE;
    case DR_STREAM_WRITE:
    case DR_STREAM_WRITE_BYTE:
	w = *r;
	unitNo = r->DR_bx;
	w.DR_bx = d->stream;
	carry = StreamStrategy(function, &w);
	*r = w;
	r->DR_bx = unitNo;
	return carry;
    default:
	return TRUE;
    }
}

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(IrportStrategy), DA_CHARACTER, DRIVER_TYPE_STREAM
};
