/*
 * outboxRegister.c -- after outboxRegister.asm: a message that comes into
 * the outbox, its addresses, and the API on them.
 *
 * A message in the outbox has an address for each recipient; each address
 * has a medium unit (outbox media).  When the message is added, every
 * address that is not marked is marked with a new TalID, together with the
 * others of its medium, and judged: is the transmission window open, is the
 * medium available?  The application object is told: a confirmation that
 * the message can go at once, or that it waits and why.
 *
 * Not ported (their constants are FALSE): _OUTBOX_SEND_WITHOUT_QUERY and
 * _AUTO_RETRY_AFTER_TEMP_FAILURE.
 */
#include <string.h>
#include "mailboxInt.h"

/* the reason a medium is not there: its own (MediaGetReason), or by what
 * is the matter; the text to MBFree */
char *ORGetMediumNotAvailReason(word medium)
{
    word size = OMGetMediumDesc(medium, NULL, 0);
    MailboxMediumDesc *d = MBAlloc(size + sizeof(MailboxMediumDesc));
    MemHandle block = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    ChunkHandle ch;
    const char *text;
    char *result;

    OMGetMediumDesc(medium, d, size);
    ch = MediaGetReason(d, block);
    if (ch)
	text = LMemDeref(ConstructOptr(block, ch));
    else if (MediaCheckMediumAvailableByPtr(d))
	text = MailboxLocalString(MBS_MEDIUM_BUSY);
    else
	text = MailboxLocalString(MBS_MEDIUM_NOT_AVAILABLE);
    result = MBAlloc((word) strlen(text) + 1);
    strcpy(result, text);
    MBFree(d);
    MemFree(block);
    return result;
}

typedef struct {
    word	talID;
    word	medium;
} MarkData;

/* the addresses of the medium have the list's mark */
static Boolean MarkSame(void *element, void *data)
{
    MarkData *m = data;
    MailboxInternalTransAddr *a = element;

    if (a->MITA_medium == m->medium) {
	EC_ERROR_IF(a->MITA_addrList, NEW_ADDRESS_IS_ALREADY_MARKED);
	a->MITA_addrList = m->talID;
    }
    return FALSE;
}

/* OUUnmarkAddresses' callback: the mark of the medium's addresses is `talID' */
static Boolean MarkSameForce(void *element, void *data)
{
    MarkData *m = data;
    MailboxInternalTransAddr *a = element;

    if (a->MITA_medium == m->medium)
	a->MITA_addrList = m->talID;
    return FALSE;
}

/* the address waits, for the reason; one more try */
static void StoreWait(MailboxInternalTransAddr *a, const char *text)
{
    a->MITA_reason = ORStoreReason(text);
    if ((a->MITA_flags & MTF_TRIES_MASK) < MTF_INFINITY)
	a->MITA_flags++;
}

/* a is later than b (the date first) */
Boolean OutboxFileDateTimeAfter(dword a, dword b)
{
    if ((a & 0xffff) != (b & 0xffff))
	return (a & 0xffff) > (b & 0xffff);
    return (a >> 16) > (b >> 16);
}

static Boolean AddedCallback(MailboxInternalTransAddr *a, optr arr, optr msg,
			     void *data)
{
    MailboxMessage item = *(MailboxMessage *) data;
    MarkData m;
    MailboxMessageDesc *d;
    word appMessage;
    dword now;

    if (a->MITA_addrList)
	return FALSE;
    m.talID = AdminAllocTALID();
    m.medium = a->MITA_medium;
    ChunkArrayEnum(arr, &m, MarkSame);
    d = MessageDesc(msg);
    {
	TimerFileDateTime t = TimerGetFileDateTime();

	/* a FileDateAndTime has the date in its low word, the time above */
	now = ((dword) t.TFDT_fileTime << 16) | t.TFDT_fileDate;
    }
    if (OutboxFileDateTimeAfter(d->MMD_transWinOpen, now)) {
	/* the window is not open yet: the timer wakes us then */
	MailboxAppMessage(MAM_START_NEXT_EVENT_TIMER, d->MMD_transWinOpen, 0, 0,
			  0);
	StoreWait(a, MailboxLocalString(MBS_NOT_TIME_FOR_TRANSMISSION));
	appMessage = MAM_OUTBOX_CONFIRMATION;
    } else {
	d->MMD_flags |= MIMF_NOTIFIED_TRANS_WIN_OPEN;
	if (d->MMD_transWinClose != (dword) MAILBOX_ETERNITY)
	    MailboxAppMessage(MAM_START_NEXT_EVENT_TIMER, d->MMD_transWinClose,
			      0, 0, 0);
	if (OMCheckMediumAvailable(a->MITA_medium)) {
	    appMessage = MAM_OUTBOX_SENDABLE_CONFIRMATION;
	} else {
	    char *reason = ORGetMediumNotAvailReason(a->MITA_medium);

	    StoreWait(a, reason);
	    MBFree(reason);
	    appMessage = MAM_OUTBOX_CONFIRMATION;
	}
    }
    MessageDirty(msg);
    DBQAddRef(MailboxGetAdminFile(), item);
    MailboxAppMessage(appMessage, item >> 16, item & 0xffff, m.talID, 0);
    return FALSE;
}

/*
 * OutboxMessageAdded (the DBQ add routine of the outbox): every address
 * is looked at, the application object is told that there is a message.
 */
void OutboxMessageAdded(VMFileHandle file, VMBlockHandle queue,
			DBGroupAndItem item)
{
    (void) file; (void) queue;
    MessageAddrEnum(item, AddedCallback, &item);
    MailboxAppMessage(MAM_BOX_CHANGED, item >> 16, item & 0xffff,
		      MABC_MAKE(MACT_EXISTS, TRUE, MABC_ALL), MAPP_FORCE_QUEUE);
}

/* ORMarkAddresses: the addresses of the unit's medium are marked `talID' */
void ORMarkAddresses(optr arr, word medium, word talID)
{
    MarkData m;

    m.talID = talID;
    m.medium = medium;
    ChunkArrayEnum(arr, &m, MarkSameForce);
}

/* ---- the addresses, when they are stored (MailboxRegisterMessage) ---- */

/* the new (last) address is the duplicate of an earlier one: chained to the
 * same-address list of it */
static void CheckDuplicate(optr msg, MailboxTransport transport, word option)
{
    optr arr = ConstructOptr(OptrToHandle(msg), MessageDesc(msg)->MMD_transAddrs);
    word count = ChunkArrayGetCount(arr), i, sig;
    MailboxInternalTransAddr *last;

    if (count < 2)
	return;
    last = ChunkArrayElementToPtr(arr, count - 1, NULL);
    sig = OMGetSigAddrBytes(last->MITA_medium, transport, option);
    for (i = 0; i < count - 1; i++) {
	MailboxInternalTransAddr *a = ChunkArrayElementToPtr(arr, i, NULL);
	word j;

	if (a->MITA_medium != last->MITA_medium ||
	    !OUCompareAddresses(a, last, sig))
	    continue;
	/* the end of the chain of the same addresses */
	j = i;
	while (a->MITA_next != MITA_NIL) {
	    j = a->MITA_next;
	    a = ChunkArrayElementToPtr(arr, j, NULL);
	    EC_ERROR_IF(!a, INVALID_DUPLICATE_ADDR_LIST);
	}
	a->MITA_next = count - 1;
	last->MITA_flags |= MTF_DUP_BIT;
	return;
    }
}

/* the medium and unit of the address, from the transport driver */
static MailboxError StoreOne(optr msg, GeodeHandle driver,
			     const MailboxTransAddr *addr,
			     MailboxTransport transport, word option)
{
    MBTDInfoC *info = (MBTDInfoC *) GeodeInfoDriver(driver);
    MBTDMediumMapArgs args;
    DriverRegs regs;
    word token;

    memset(&args, 0, sizeof(args));
    args.MBTDMMA_transOption = option;
    args.MBTDMMA_transAddrLen = (word) addr->MTA_transAddrLen;
    args.MBTDMMA_transAddr = (void *) addr->MTA_transAddr;
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = &args;
    if (DriverCall(&info->MBTDI_common, DR_MBTD_GET_ADDRESS_MEDIUM, &regs))
	return ME_ADDRESS_INVALID;
    token = OMRegister(args.MBTDMMA_medium, args.MBTDMMA_unitType,
		       args.MBTDMMA_unit, transport, option);
    if (MessageStoreAddress(msg, addr, token)) {
	OMUnregister(transport, option, token);
	return ME_NOT_ENOUGH_MEMORY;
    }
    return ME_SUCCESS;
}

MailboxError OutboxStoreAddresses(optr msg, const MailboxTransAddr *a, word num,
				  word option)
{
    MailboxMessageDesc *d = MessageDesc(msg);
    MailboxTransport transport;
    GeodeLoadError error;
    GeodeHandle driver;
    MailboxError e = ME_SUCCESS;
    word i;

    transport.MT_id = d->MMD_transportId;
    transport.MT_manuf = d->MMD_transportManuf;
    driver = MailboxLoadTransportDriver(transport, &error);
    if (!driver)
	return ME_CANNOT_LOAD_TRANSPORT_DRIVER;
    for (i = 0; i < num && !e; i++) {
	e = StoreOne(msg, driver, &a[i], transport, option);
	if (!e)
	    CheckDuplicate(msg, transport, option);
    }
    MailboxFreeDriver(driver);
    return e;
}

/* ---- the API on the addresses of a message ---- */

/* the address of the message (locked: *ref), NULL if the address or the
 * message is not */
static MailboxInternalTransAddr *LockAddr(MailboxMessage msg, word number,
					  optr *ref, optr *arr, word *size)
{
    MailboxMessageDesc *d = MessageLock(msg, ref);

    if (!d)
	return NULL;
    if (!d->MMD_transAddrs) {
	MessageUnlock(*ref);
	*ref = 0;
	return NULL;
    }
    *arr = ConstructOptr(OptrToHandle(*ref), d->MMD_transAddrs);
    if (number >= ChunkArrayGetCount(*arr)) {
	MessageUnlock(*ref);
	*ref = 0;
	return NULL;
    }
    return ChunkArrayElementToPtr(*arr, number, size);
}

Boolean MailboxGetTransAddr(MailboxMessage msg, word addrNumber,
			    void *addressBuffer, word *bufSizePtr)
{
    optr ref = 0, arr;
    word size;
    MailboxInternalTransAddr *a;
    Boolean ok = FALSE;

    EC_ERROR_IF(!addressBuffer && *bufSizePtr, MAILBOX_NULL_BODY_REF);
    a = LockAddr(msg, addrNumber, &ref, &arr, &size);
    if (!a) {
	*bufSizePtr = 0;
	return FALSE;
    }
    if (a->MITA_opaqueLen > *bufSizePtr) {
	*bufSizePtr = a->MITA_opaqueLen;
    } else {
	memcpy(addressBuffer, MITA_OPAQUE(a), a->MITA_opaqueLen);
	*bufSizePtr = a->MITA_opaqueLen;
	ok = TRUE;
    }
    MessageUnlock(ref);
    return ok;
}

MailboxError MailboxGetNumTransAddrs(MailboxMessage msg, word *numAddresses)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    *numAddresses = d->MMD_transAddrs ?
	ChunkArrayGetCount(ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs))
	: 0;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

/*
 * MailboxSetTransAddr: the opaque address of an address that is not sent;
 * its significant bytes (those that tell the duplicates) do not change.
 */
MailboxError MailboxSetTransAddr(MailboxMessage msg, word addrNumber,
				 const void *newAddress, word addrSize)
{
    optr ref = 0, arr;
    word size, textLen;
    MailboxInternalTransAddr *a;
    byte *text;
    MailboxMessageDesc *d;

    if (!MessageCheckIfValid(msg))
	return ME_INVALID_MESSAGE;
    a = LockAddr(msg, addrNumber, &ref, &arr, &size);
    if (!a || MTF_STATE(a) == MAS_SENT) {
	if (ref)
	    MessageUnlock(ref);
	return ME_ADDRESS_INVALID;
    }
#if ERROR_CHECK
    {
	MailboxTransport t;
	word sig, n;

	d = MessageDesc(ref);
	t.MT_id = d->MMD_transportId;
	t.MT_manuf = d->MMD_transportManuf;
	sig = OMGetSigAddrBytes(a->MITA_medium, t, d->MMD_transOption);
	n = a->MITA_opaqueLen < sig ? a->MITA_opaqueLen : sig;
	EC_ERROR_IF(addrSize < n || memcmp(MITA_OPAQUE(a), newAddress, n),
		    CANNOT_CHANGE_SIGNIFICANT_ADDRESS_BYTES);
	a = ChunkArrayElementToPtr(arr, addrNumber, &size);
    }
#endif
    textLen = size - (word) sizeof(MailboxInternalTransAddr) - a->MITA_opaqueLen;
    text = MBAlloc(textLen + 1);
    memcpy(text, MITA_OPAQUE(a) + a->MITA_opaqueLen, textLen);
    if (addrSize != a->MITA_opaqueLen)
	ChunkArrayElementResize(arr, addrNumber,
				(word) (sizeof(MailboxInternalTransAddr) +
					addrSize + textLen));
    a = ChunkArrayElementToPtr(arr, addrNumber, NULL);
    a->MITA_opaqueLen = addrSize;
    memcpy(MITA_OPAQUE(a), newAddress, addrSize);
    memcpy(MITA_OPAQUE(a) + addrSize, text, textLen);
    MBFree(text);
    MessageDirty(ref);
    MessageUnlock(ref);
    UtilUpdateAdminFile();
    return ME_SUCCESS;
}

/* the text for the user of an address, as a chunk of the caller's lmem block */
MailboxError MailboxGetUserTransAddrLMem(MailboxMessage msg, word addrNumber,
					 MemHandle lmemBlock,
					 ChunkHandle *addrChunk)
{
    optr ref = 0, arr;
    word size, len;
    MailboxInternalTransAddr *a;
    ChunkHandle ch;

    if (!MessageCheckIfValid(msg))
	return ME_INVALID_MESSAGE;
    a = LockAddr(msg, addrNumber, &ref, &arr, &size);
    if (!a)
	return ME_ADDRESS_INVALID;
    len = size - (word) sizeof(MailboxInternalTransAddr) - a->MITA_opaqueLen;
    ch = LMemAlloc(lmemBlock, len);
    if (!ch) {
	MessageUnlock(ref);
	return ME_NOT_ENOUGH_MEMORY;
    }
    memcpy(LMemDeref(ConstructOptr(lmemBlock, ch)),
	   MITA_OPAQUE(a) + a->MITA_opaqueLen, len);
    MessageUnlock(ref);
    *addrChunk = ch;
    return ME_SUCCESS;
}
