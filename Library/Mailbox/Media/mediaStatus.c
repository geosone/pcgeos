/*
 * mediaStatus.c -- after mediaStatus.asm: which media units exist and are
 * connected.  A medium is a MediumType; a unit of it is nothing
 * (MUT_NONE), a word (MUT_INT) or a block of bytes (MUT_MEM_BLOCK; the
 * block of a notification stays the caller's, the Check calls free it); MUT_REASON_ENCLOSED is a
 * MediumUnitAndReason block with the unit, then the text of the reason the
 * unit is not there.  Each unit has an element of the status map:
 * available, connected (counted: every "connected" needs a "not
 * connected"), the transports and addresses it is connected to, the
 * reason.  The map is in the admin file but made new in every session.
 *
 * What changes is told to the Outbox (messages may be sendable now) and
 * the application object (the timer for the next event is calculated again);
 * both are interim.
 */
#include "mailboxInt.h"
#include <string.h>

typedef struct {
    const byte	*data;
    word	size;
    MediumUnitType type;
    word	intUnit;	/* the storage of an INT unit */
    MemHandle	block;		/* to free after use */
    const char	*reason;	/* of REASON_ENCLOSED */
} Unit;

/* what the unit parameters say: the bytes that identify the unit */
static void ResolveUnit(Unit *u, dword unitNum, MediumUnitType type)
{
    memset(u, 0, sizeof(*u));
    u->type = type;
    switch (type) {
    case MUT_NONE:
    case MUT_ANY:
	break;
    case MUT_INT:
	u->intUnit = unitNum;
	u->data = (byte *) &u->intUnit;
	u->size = sizeof(word);
	break;
    case MUT_MEM_BLOCK:
	u->block = unitNum;
	u->data = MemLock(unitNum);
	u->size = (word) MemGetInfo(unitNum, MGIT_SIZE);
	break;
    case MUT_REASON_ENCLOSED: {
	MediumUnitAndReason *r;

	u->block = unitNum;
	r = MemLock(unitNum);
	u->type = r->MUAR_type;
	u->data = MUAR_UNIT_DATA(r);
	u->size = r->MUAR_size;
	u->reason = (const char *) MUAR_REASON(r);
	break;
    }
    default:
	EC_ERROR(UNKNOWN_MEDIUM_UNIT_TYPE);
    }
}

/* the block of a unit (MUT_MEM_BLOCK, MUT_REASON_ENCLOSED): the Check calls
 * free it, the notifications do not (their caller does: MPMediumNotify) */
static void FreeUnit(Unit *u, Boolean freeBlock)
{
    if (u->block) {
	MemUnlock(u->block);
	if (freeBlock)
	    MemFree(u->block);
    }
}

/* the status map locked: its array */
static optr MSLock(MemHandle *mh)
{
    VMFileHandle file = MailboxGetAdminFile();
    word map = AdminGetMediaStatusMap();
    LMemBlockHeader *h;
#if ERROR_CHECK
    VMInfoStruct info;

    EC_ERROR_IF(!VMInfo(file, map, &info) || info.userId != MBVMID_MEDIA_STATUS,
		MEDIA_STATUS_MAP_INVALID);
#endif
    h = VMLock(file, map, mh);
    return ConstructOptr(*mh, h->LMBH_offset);
}

static void MSUnlock(MemHandle mh)
{
    VMUnlock(mh);
}

/*
 * MSFindUnit: the index of the element of the medium and unit (type ANY:
 * the first of the medium; from `start' on); CA_NULL_ELEMENT if none.
 */
static word MSFindUnit(optr arr, MediumType medium, const Unit *u, word start)
{
    word count = ChunkArrayGetCount(arr), i, size;

    for (i = start; i < count; i++) {
	MediaStatusElement *e = ChunkArrayElementToPtr(arr, i, &size);

	if (e->MSE_mediumId != medium.MET_id ||
	    e->MSE_mediumManuf != medium.MET_manuf)
	    continue;
	if (u->type == MUT_ANY)
	    return i;
	EC_ERROR_IF(e->MSE_unitType != u->type,
		    INCONSISTENT_UNIT_TYPES_FOR_MEDIUM);
	if ((word) (size - sizeof(MediaStatusElement)) == u->size &&
	    !memcmp(MSE_UNIT_DATA(e), u->data, u->size))
	    return i;
    }
    return CA_NULL_ELEMENT;
}

static void FreeAddrs(optr arr, word index)
{
    MediaStatusElement *e = ChunkArrayElementToPtr(arr, index, NULL);
    word ch = e->MSE_addrs;

    e->MSE_addrs = 0;
    while (ch) {
	word next = ((MediaConnectedData *)
		     LMemDeref(ConstructOptr(OptrToHandle(arr), ch)))->MCD_next;

	LMemFree(ConstructOptr(OptrToHandle(arr), ch));
	ch = next;
    }
}

/*
 * MSRecord: a notification about a unit.  TRUE if available or connected
 * changed.
 */
/* the descriptor of a resolved unit (MBFree it) */
static MailboxMediumDesc *MakeDesc(MediumType medium, const Unit *u)
{
    MailboxMediumDesc *d = MBAlloc((word) (sizeof(MailboxMediumDesc) + u->size));

    d->MMD_medium = medium;
    d->MMD_unitSize = u->size;
    d->MMD_unitType = u->type;
    if (u->size)
	memcpy(d->MMD_unit, u->data, u->size);
    return d;
}

static Boolean MSRecord(MediumType medium, dword unitNum, MediumUnitType type,
			MediumSubsystemNotification what, MailboxMediumDesc **desc)
{
    Unit u;
    MemHandle mh;
    optr arr;
    word idx;
    byte old, flags;
    MediaStatusElement *e;
    Boolean changed;

    EC_ERROR_IF(type == MUT_ANY,
		MUT_ANY_NOT_ALLOWED_WHEN_NOTIFYING_ABOUT_MEDIA_STATUS);
    ResolveUnit(&u, unitNum, type);
    arr = MSLock(&mh);
    idx = MSFindUnit(arr, medium, &u, 0);
    if (idx == CA_NULL_ELEMENT) {
	e = ChunkArrayAppend(arr, (word) (sizeof(MediaStatusElement) + u.size));
	memset(e, 0, sizeof(*e));
	e->MSE_mediumId = medium.MET_id;
	e->MSE_mediumManuf = medium.MET_manuf;
	e->MSE_unitType = u.type;
	memcpy(MSE_UNIT_DATA(e), u.data, u.size);
	idx = ChunkArrayGetCount(arr) - 1;
	MediaTransportNewMedium(medium);
	/* the map may have moved */
	mh = OptrToHandle(arr);
    }
    e = ChunkArrayElementToPtr(arr, idx, NULL);
    old = flags = e->MSE_flags;
    switch (what) {
    case MESN_MEDIUM_AVAILABLE:
	flags |= MSF_AVAILABLE;
	break;
    case MESN_MEDIUM_CONNECTED:
	if (!(flags & MSF_AVAILABLE)) {
	    EC_WARNING(MESN_MEDIUM_CONNECTED_RECEIVED_WHEN_MEDIUM_NOT_AVAILABLE);
	    break;
	}
	flags |= MSF_CONNECTED;
	EC_ERROR_IF((flags & MSF_CONNECT_COUNT) == MSF_CONNECT_COUNT,
		    CONNECT_COUNT_OVERFLOW);
	flags++;
	break;
    case MESN_MEDIUM_NOT_CONNECTED:
	if (!(flags & MSF_CONNECT_COUNT)) {
	    EC_WARNING(MESN_MEDIUM_NOT_CONNECTED_RECEIVED_WHEN_MEDIUM_NOT_YET_CONNECTED_OR_AVAILABLE);
	    break;
	}
	flags--;
	if (!(flags & MSF_CONNECT_COUNT)) {
	    flags &= ~MSF_CONNECTED;
	    e->MSE_flags = flags;
	    FreeAddrs(arr, idx);
	}
	break;
    case MESN_MEDIUM_NOT_AVAILABLE:
	flags = 0;
	e->MSE_flags = flags;
	FreeAddrs(arr, idx);
	break;
    }
    e = ChunkArrayElementToPtr(arr, idx, NULL);
    e->MSE_flags = flags;
    changed = ((old ^ flags) & (MSF_AVAILABLE | MSF_CONNECTED)) != 0;
    if (type == MUT_REASON_ENCLOSED) {
	/* the reason is stored, as the text of the enclosed block */
	word len = (word) (strlen(u.reason) + 1), ch;

	if (e->MSE_reason)
	    LMemFree(ConstructOptr(mh, e->MSE_reason));
	ch = LMemAlloc(mh, len);
	e = ChunkArrayElementToPtr(arr, idx, NULL);
	e->MSE_reason = ch;
	memcpy(LMemDerefHandles(mh, ch), u.reason, len);
    } else if (changed && e->MSE_reason) {
	LMemFree(ConstructOptr(mh, e->MSE_reason));
	e = ChunkArrayElementToPtr(arr, idx, NULL);
	e->MSE_reason = 0;
    }
    VMDirty(mh);
    MSUnlock(mh);
    *desc = changed ? MakeDesc(medium, &u) : NULL;
    FreeUnit(&u, FALSE);
    return changed;
}

void MediaNotifyMediumAvailable(MediumType medium, dword unitNum,
				MediumUnitType unitType)
{
    MailboxMediumDesc *desc;

    if (MSRecord(medium, unitNum, unitType, MESN_MEDIUM_AVAILABLE, &desc)) {
	UtilUpdateAdminFile();
	OutboxNotifyMediumAvailable(desc);
	MailboxAppMessage(MAM_RECALC_NEXT_EVENT_TIMER, 0, 0, 0, 0);
	MBFree(desc);
    }
}

void MediaNotifyMediumNotAvailable(MediumType medium, dword unitNum,
				   MediumUnitType unitType)
{
    MailboxMediumDesc *desc;

    if (MSRecord(medium, unitNum, unitType, MESN_MEDIUM_NOT_AVAILABLE, &desc)) {
	UtilUpdateAdminFile();
	MailboxAppMessage(MAM_RECALC_NEXT_EVENT_TIMER, 0, 0, 0, 0);
	MBFree(desc);
    }
}

void MediaNotifyMediumConnected(MediumType medium, dword unitNum,
				MediumUnitType unitType)
{
    MailboxMediumDesc *desc;

    if (MSRecord(medium, unitNum, unitType, MESN_MEDIUM_CONNECTED, &desc)) {
	OutboxNotifyMediumConnected(desc);
	MailboxAppMessage(MAM_RECALC_NEXT_EVENT_TIMER, 0, 0, 0, 0);
	MBFree(desc);
    }
}

void MediaNotifyMediumNotConnected(MediumType medium, dword unitNum,
				   MediumUnitType unitType)
{
    MailboxMediumDesc *desc;

    if (MSRecord(medium, unitNum, unitType, MESN_MEDIUM_NOT_CONNECTED, &desc)) {
	OutboxNotifyMediumNotConnected(desc);
	MailboxAppMessage(MAM_RECALC_NEXT_EVENT_TIMER, 0, 0, 0, 0);
	MBFree(desc);
    }
}

/* MSCheckMediumCommon: TRUE if the unit exists and has the status bit */
static Boolean MSCheckMediumCommon(MediumType medium, word unitNum,
				   MediumUnitType type, byte bit)
{
    Unit u;
    MemHandle mh;
    optr arr;
    word idx;
    Boolean yes = FALSE;

    ResolveUnit(&u, unitNum, type);
    arr = MSLock(&mh);
    idx = MSFindUnit(arr, medium, &u, 0);
    if (idx != CA_NULL_ELEMENT)
	yes = (((MediaStatusElement *) ChunkArrayElementToPtr(arr, idx, NULL))
	       ->MSE_flags & bit) != 0;
    MSUnlock(mh);
    FreeUnit(&u, TRUE);
    return yes;
}

Boolean MailboxCheckMediumAvailable(MediumType medium, word unitNum,
				    MediumUnitType unitType)
{
    return MSCheckMediumCommon(medium, unitNum, unitType, MSF_AVAILABLE);
}

Boolean MailboxCheckMediumConnected(MediumType medium, word unitNum,
				    MediumUnitType unitType)
{
    return MSCheckMediumCommon(medium, unitNum, unitType, MSF_CONNECTED);
}

/* the unit of a MailboxMediumDesc, for the search */
static void DescUnit(Unit *u, const MailboxMediumDesc *m)
{
    memset(u, 0, sizeof(*u));
    u->type = m->MMD_unitType;
    u->data = m->MMD_unit;
    u->size = m->MMD_unitSize;
}

Boolean MediaCheckMediumAvailableByPtr(const MailboxMediumDesc *m)
{
    Unit u;
    MemHandle mh;
    optr arr = MSLock(&mh);
    word idx;
    Boolean yes = FALSE;

    DescUnit(&u, m);
    idx = MSFindUnit(arr, m->MMD_medium, &u, 0);
    if (idx != CA_NULL_ELEMENT)
	yes = (((MediaStatusElement *) ChunkArrayElementToPtr(arr, idx, NULL))
	       ->MSE_flags & MSF_AVAILABLE) != 0;
    MSUnlock(mh);
    return yes;
}

/*
 * MailboxGetFirstMediumUnit: the first unit of the medium: its number (an
 * INT unit's value, or a new block with the unit's data) and its type;
 * MUT_NONE if there is no unit.
 */
word MailboxGetFirstMediumUnit(MediumType medium, MediumUnitType *unitType)
{
    Unit u;
    MemHandle mh;
    optr arr = MSLock(&mh);
    word idx, result = 0, size;
    MediaStatusElement *e;

    memset(&u, 0, sizeof(u));
    u.type = MUT_ANY;
    *unitType = MUT_NONE;
    idx = MSFindUnit(arr, medium, &u, 0);
    if (idx != CA_NULL_ELEMENT) {
	e = ChunkArrayElementToPtr(arr, idx, &size);
	*unitType = e->MSE_unitType;
	EC_ERROR_IF(e->MSE_unitType == MUT_NONE,
		    UNKNOWN_MEDIUM_UNIT_TYPE);
	if (e->MSE_unitType == MUT_INT)
	    memcpy(&result, MSE_UNIT_DATA(e), sizeof(word));
	else {
	    word n = (word) (size - sizeof(MediaStatusElement));
	    MemHandle block = MemAlloc(n ? n : 1, HF_SHARABLE, HAF_ZERO_INIT);

	    if (!block) {
		EC_WARNING(UNABLE_TO_ALLOCATE_UNIT_DATA_BLOCK);
		*unitType = MUT_NONE;
	    } else {
		memcpy(MemLock(block), MSE_UNIT_DATA(e), n);
		MemUnlock(block);
		result = block;
	    }
	}
    }
    MSUnlock(mh);
    return result;
}

/*
 * MediaRecordConnectionAddress: a connected unit is connected to this
 * transport, option and address (more than one pair is possible).
 */
void MediaRecordConnectionAddress(const MailboxDisplayByMediumData *medium,
				  const MailboxDisplayByTransportData *t)
{
    Unit u;
    MemHandle mh;
    optr arr = MSLock(&mh);
    word idx, size, ch;
    MediaStatusElement *e;
    MediaConnectedData *d;

    DescUnit(&u, &medium->MDBMD_medium);
    idx = MSFindUnit(arr, medium->MDBMD_medium.MMD_medium, &u, 0);
    EC_WARNING_IF(idx == CA_NULL_ELEMENT,
		  ATTEMPTING_TO_RECORD_ADDRESS_FOR_NON_EXISTENT_UNIT);
    if (idx == CA_NULL_ELEMENT) {
	MSUnlock(mh);
	return;
    }
    e = ChunkArrayElementToPtr(arr, idx, NULL);
    EC_WARNING_IF(!(e->MSE_flags & MSF_CONNECTED),
		  RECORDING_ADDRESS_FOR_NON_CONNECTED_UNIT);
    if (!(e->MSE_flags & MSF_CONNECTED)) {
	MSUnlock(mh);
	return;
    }
    size = (word) (offsetof(MediaConnectedData, MCD_data) +
		   offsetof(MailboxDisplayByTransportData, MDBTD_addr) +
		   t->MDBTD_addrSize);
    ch = LMemAlloc(mh, size);
    e = ChunkArrayElementToPtr(arr, idx, NULL);
    d = LMemDerefHandles(mh, ch);
    d->MCD_next = e->MSE_addrs;
    e->MSE_addrs = ch;
    memcpy(d->MCD_data, t, offsetof(MailboxDisplayByTransportData, MDBTD_addr));
    memcpy(d->MCD_data + offsetof(MailboxDisplayByTransportData, MDBTD_addr),
	   t->MDBTD_addr, t->MDBTD_addrSize);
    VMDirty(mh);
    MSUnlock(mh);
}

/*
 * MediaCheckConnectable: the medium (MUT_ANY: any unit of it) can be used
 * to send to this address: it is available and not connected to anything,
 * or connected to this address through this transport and option (the
 * shorter of the two addresses is compared).
 */
Boolean MediaCheckConnectable(const MailboxMediumDesc *medium,
			      MailboxTransport transport, word transOption,
			      const void *addr, word addrSize)
{
    Unit u;
    MemHandle mh;
    optr arr = MSLock(&mh);
    word idx = 0;
    Boolean ok = FALSE;

    DescUnit(&u, medium);
    while (!ok &&
	   (idx = MSFindUnit(arr, medium->MMD_medium, &u, idx)) !=
	   CA_NULL_ELEMENT) {
	MediaStatusElement *e = ChunkArrayElementToPtr(arr, idx, NULL);
	byte fl = e->MSE_flags & (MSF_AVAILABLE | MSF_CONNECTED);

	if (fl == MSF_AVAILABLE)
	    ok = TRUE;
	else if (fl == (MSF_AVAILABLE | MSF_CONNECTED)) {
	    word ch = e->MSE_addrs;

	    while (ch && !ok) {
		MediaConnectedData *d = LMemDerefHandles(mh, ch);
		MailboxDisplayByTransportData t;

		memcpy(&t, d->MCD_data, offsetof(MailboxDisplayByTransportData,
						 MDBTD_addr));
		if (t.MDBTD_transport.MT_id == transport.MT_id &&
		    t.MDBTD_transport.MT_manuf == transport.MT_manuf &&
		    t.MDBTD_transOption == transOption) {
		    word n = t.MDBTD_addrSize < addrSize ? t.MDBTD_addrSize
							 : addrSize;

		    ok = !memcmp(d->MCD_data + offsetof(
				     MailboxDisplayByTransportData, MDBTD_addr),
				 addr, n);
		}
		ch = d->MCD_next;
	    }
	}
	if (u.type != MUT_ANY)
	    break;
	idx++;
    }
    MSUnlock(mh);
    return ok;
}

/* MediaGetReason: the reason the unit is not there, copied into a new
 * chunk of an lmem block; 0 if there is none. */
ChunkHandle MediaGetReason(const MailboxMediumDesc *medium, MemHandle lmemBlock)
{
    Unit u;
    MemHandle mh;
    optr arr = MSLock(&mh);
    word idx;
    ChunkHandle result = 0;

    DescUnit(&u, medium);
    idx = MSFindUnit(arr, medium->MMD_medium, &u, 0);
    if (idx != CA_NULL_ELEMENT) {
	word r = ((MediaStatusElement *) ChunkArrayElementToPtr(arr, idx, NULL))
		 ->MSE_reason;

	if (r) {
	    word size = LMemGetChunkSize(ConstructOptr(mh, r));
	    char *copy = MBAlloc(size);

	    memcpy(copy, LMemDerefHandles(mh, r), size);
	    MSUnlock(mh);
	    result = LMemAlloc(lmemBlock, size);
	    memcpy(LMemDerefHandles(lmemBlock, result), copy, size);
	    MBFree(copy);
	    return result;
	}
    }
    MSUnlock(mh);
    return 0;
}
