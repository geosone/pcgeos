/*
 * outboxMedia.c -- after outboxMedia.asm: the outbox media block of the
 * admin file.  Two element arrays: the pairs of medium and transport (and
 * transport option) that messages in the outbox need (OutboxMTPair), and
 * the media units (a MailboxMediumDesc each).  The token of a unit is what
 * the addresses of a message have in MITA_medium; each address holds a
 * reference, each pair is referenced once for each unit of it.
 *
 * What is not ported: OMGetAllMediaTransportPairs and the transport string
 * and verb routines of the outbox (OutboxMediaGetTransportString/Verb: the
 * UI layer's lists), _TRANSMIT_THREADS_KEYED_BY_MEDIUM and
 * _HONK_IF_MEDIUM_REMOVED are FALSE (OMFind goes with them).
 */
#include <string.h>
#include <stddef.h>
#include "mailboxInt.h"

#define DESC_HEADER	offsetof(MailboxMediumDesc, MMD_unit)
#define OMU_DESC(e)	((byte *) (e) + sizeof(RefElementHeader))
#define EH_USED(e)	(((RefElementHeader *) (e))->REH_refCount.WAAH_high != EA_FREE_ELEMENT)
#define EH_REFS(e)	(((RefElementHeader *) (e))->REH_refCount.WAAH_low | \
			 ((word) (byte) ((RefElementHeader *) (e))->REH_refCount.WAAH_high << 16))

/* the block locked: the pairs array (first chunk); the units are the second */
static optr OMLock(MemHandle *mh, optr *units)
{
    VMFileHandle file = MailboxGetAdminFile();
    word map = AdminGetOutboxMedia();
    LMemBlockHeader *h;
    optr pairs;
#if ERROR_CHECK
    VMInfoStruct info;

    EC_ERROR_IF(!VMInfo(file, map, &info) ||
		info.userId != MBVMID_OUTBOX_MEDIA, OUTBOX_MEDIA_MAP_INVALID);
#endif
    h = VMLock(file, map, mh);
    pairs = ConstructOptr(*mh, h->LMBH_offset);
    *units = ConstructOptr(*mh, h->LMBH_offset + 2);
    return pairs;
}

/* the header of the descriptor of an element (aligned copy), its unit data */
static const byte *ReadDesc(const void *element, MailboxMediumDesc *h)
{
    memset(h, 0, sizeof(*h));
    memcpy(h, OMU_DESC(element), DESC_HEADER);
    return OMU_DESC(element) + DESC_HEADER;
}

/* the descriptors of a medium unit: equal if the media are, and the units
 * are (an ANY unit equals every one of the medium) */
static Boolean DescEqual(const MailboxMediumDesc *a, const byte *ua,
			 const MailboxMediumDesc *b, const byte *ub)
{
    if (a->MMD_medium.MET_id != b->MMD_medium.MET_id ||
	a->MMD_medium.MET_manuf != b->MMD_medium.MET_manuf)
	return FALSE;
    if (a->MMD_unitType == MUT_ANY || b->MMD_unitType == MUT_ANY)
	return TRUE;
    EC_ERROR_IF(a->MMD_unitType != b->MMD_unitType,
		INCONSISTENT_UNIT_TYPES_FOR_MEDIUM);
    return a->MMD_unitSize == b->MMD_unitSize &&
	   !memcmp(ua, ub, a->MMD_unitSize);
}

/* as the callback of ElementArrayAddElementSized: both are whole elements */
static Boolean UnitMatch(void *toAdd, void *fromArray, dword value)
{
    MailboxMediumDesc a, b;
    const byte *ua = ReadDesc(toAdd, &a), *ub;

    (void) value;
    if (!EH_USED(fromArray))
	return FALSE;
    ub = ReadDesc(fromArray, &b);
    return DescEqual(&a, ua, &b, ub);
}

static Boolean PairMatch(void *toAdd, void *fromArray, dword value)
{
    (void) value;
    return EH_USED(fromArray) &&
	   !memcmp((byte *) toAdd + sizeof(RefElementHeader),
		   (byte *) fromArray + sizeof(RefElementHeader),
		   sizeof(OutboxMTPair) - sizeof(RefElementHeader));
}

typedef struct {
    OutboxMTPair	want;
    word		index;
    word		count;
} PairFind;

static Boolean PairFindCallback(void *element, void *data)
{
    PairFind *f = data;

    if (EH_USED(element) &&
	!memcmp((byte *) element + sizeof(RefElementHeader),
		(byte *) &f->want + sizeof(RefElementHeader),
		sizeof(OutboxMTPair) - sizeof(RefElementHeader))) {
	f->index = f->count;
	return TRUE;
    }
    f->count++;
    return FALSE;
}

static word FindPair(optr pairs, MediumType medium, MailboxTransport transport,
		     word transOption)
{
    PairFind f;

    memset(&f, 0, sizeof(f));
    f.want.OMTP_medium = medium;
    f.want.OMTP_transportId = (word) transport.MT_id;
    f.want.OMTP_transportManuf = transport.MT_manuf;
    f.want.OMTP_transOption = transOption;
    f.index = CA_NULL_ELEMENT;
    ChunkArrayEnum(pairs, &f, PairFindCallback);
    return f.index;
}

/* the element for the unit: the header, then the descriptor */
static void *MakeElement(MediumType medium, MediumUnitType type, dword unit,
			 word *size, Boolean *freeBlock)
{
    const byte *data = NULL;
    word dsize = 0;
    word intUnit;
    MediumUnitType t = type;
    void *e;
    MailboxMediumDesc d;
    MemHandle block = 0;

    *freeBlock = FALSE;
    switch (type) {
    case MUT_NONE:
    case MUT_ANY:
	break;
    case MUT_INT:
	intUnit = (word) unit;
	data = (byte *) &intUnit;
	dsize = sizeof(word);
	break;
    case MUT_MEM_BLOCK:
	block = unit;
	dsize = (word) MemGetInfo(block, MGIT_SIZE);
	data = MemLock(block);
	*freeBlock = TRUE;
	break;
    case MUT_REASON_ENCLOSED: {
	MediumUnitAndReason *r;

	block = unit;
	r = MemLock(block);
	t = r->MUAR_type;
	dsize = r->MUAR_size;
	data = MUAR_UNIT_DATA(r);
	break;
    }
    default:
	EC_ERROR(UNKNOWN_MEDIUM_UNIT_TYPE);
    }
    *size = (word) (sizeof(RefElementHeader) + DESC_HEADER + dsize);
    e = MBAlloc(*size);
    memset(e, 0, *size);
    memset(&d, 0, sizeof(d));
    d.MMD_medium = medium;
    d.MMD_unitSize = dsize;
    d.MMD_unitType = t;
    memcpy(OMU_DESC(e), &d, DESC_HEADER);
    if (dsize)
	memcpy(OMU_DESC(e) + DESC_HEADER, data, dsize);
    if (block)
	MemUnlock(block);
    return e;
}

/*
 * OMRegister: a reference to the unit and to the pair of its medium with
 * the transport (made if new, and told to the transport map and the UI's
 * list).  A MEM_BLOCK unit is freed.  Returns the unit's token.
 */
word OMRegister(MediumType medium, MediumUnitType unitType, dword unit,
		MailboxTransport transport, word transOption)
{
    word size, token;
    Boolean freeBlock, newPair;
    void *e = MakeElement(medium, unitType, unit, &size, &freeBlock);
    MemHandle mh;
    optr units, pairs = OMLock(&mh, &units);
    OutboxMTPair pair;

    /* the pair array's elements have a fixed size: the unit's variable one */
    {
	word actual = (word) (size > 0 ? size : 0);

	/* ElementArrayAddElementSized: the sized add of the variable array */
	token = ElementArrayAddElementSized(units, e, actual, 0, UnitMatch);
    }
    MBFree(e);
    if (freeBlock)
	MemFree(unit);
    memset(&pair, 0, sizeof(pair));
    pair.OMTP_medium = medium;
    pair.OMTP_transportId = (word) transport.MT_id;
    pair.OMTP_transportManuf = transport.MT_manuf;
    pair.OMTP_transOption = transOption;
    newPair = FindPair(pairs, medium, transport, transOption) == CA_NULL_ELEMENT;
    ElementArrayAddElement(pairs, &pair, 0, PairMatch);
    MediaEnsureTransportInfo(transport, transOption, medium);
    if (newPair)
	OMSendRebuild();
    VMDirty(mh);
    VMUnlock(mh);
    return token;
}

void OMSendRebuild(void)
{
    MailboxAppMessage(MAM_REBUILD_OUTBOX_TRANSPORT_LIST, 0, 0, 0,
		      MAPP_FORCE_QUEUE);
}

/*
 * OMUnregister: a reference less to the unit and to the pair (found by the
 * unit's medium, the transport and the option); the UI's list is built
 * again if the pair is gone.
 */
void OMUnregister(MailboxTransport transport, word transOption, word token)
{
    MemHandle mh;
    optr units, pairs = OMLock(&mh, &units);
    void *e = ChunkArrayElementToPtr(units, token, NULL);
    MediumType medium;
    word index;

    EC_ERROR_IF(!e || !EH_USED(e), INVALID_OUTBOX_MEDIUM_TOKEN);
    memcpy(&medium, OMU_DESC(e), sizeof(medium));
    ElementArrayRemoveReference(units, token, 0, NULL);
    index = FindPair(pairs, medium, transport, transOption);
    EC_ERROR_IF(index == CA_NULL_ELEMENT, MEDIUM_AND_TRANSPORT_NOT_IN_OMTP_ARRAY);
    if (index != CA_NULL_ELEMENT) {
	e = ChunkArrayElementToPtr(pairs, index, NULL);
	if (EH_REFS(e) == 1)
	    OMSendRebuild();
	ElementArrayRemoveReference(pairs, index, 0, NULL);
    }
    VMDirty(mh);
    VMUnlock(mh);
    UtilUpdateAdminFile();
}

MediumType OMGetMedium(word token)
{
    MemHandle mh;
    optr units, pairs = OMLock(&mh, &units);
    void *e = ChunkArrayElementToPtr(units, token, NULL);
    MediumType m;

    (void) pairs;
    EC_ERROR_IF(!e, INVALID_OUTBOX_MEDIUM_TOKEN);
    memcpy(&m, OMU_DESC(e), sizeof(m));
    VMUnlock(mh);
    return m;
}

word OMGetMediumDesc(word token, MailboxMediumDesc *buf, word bufSize)
{
    MemHandle mh;
    optr units, pairs = OMLock(&mh, &units);
    void *e;
    word size;

    e = ChunkArrayElementToPtr(units, token, &size);
    size -= (word) sizeof(RefElementHeader);

    (void) pairs;
    if (size <= bufSize)
	memcpy(buf, OMU_DESC(e), size);
    VMUnlock(mh);
    return size;
}

/* the descriptor of a unit, in memory to MBFree */
static MailboxMediumDesc *UnitDesc(word token)
{
    word size = OMGetMediumDesc(token, NULL, 0);
    MailboxMediumDesc *d = MBAlloc(size + sizeof(MailboxMediumDesc));

    OMGetMediumDesc(token, d, size);
    return d;
}

Boolean OMCompare(word token, const MailboxMediumDesc *medium)
{
    MailboxMediumDesc *d = UnitDesc(token);
    Boolean eq = DescEqual(d, d->MMD_unit, medium, medium->MMD_unit);

    MBFree(d);
    return eq;
}

Boolean OMCheckMediumAvailable(word token)
{
    MailboxMediumDesc *d = UnitDesc(token);
    Boolean yes = MediaCheckMediumAvailableByPtr(d);

    MBFree(d);
    return yes;
}

Boolean OMCheckConnectable(word token, MailboxTransport transport,
			   word transOption, const void *addr, word addrSize)
{
    MailboxMediumDesc *d = UnitDesc(token);
    Boolean yes = MediaCheckConnectable(d, transport, transOption, addr,
					addrSize);

    MBFree(d);
    return yes;
}

word OMGetSigAddrBytes(word token, MailboxTransport transport, word transOption)
{
    return MediaGetTransportSigAddrBytes(OMGetMedium(token), transport,
					 transOption);
}

/* ---- the repair of the admin file (AdminFixFile) ---- */

static Boolean InitRefCallback(void *element, void *data)
{
    RefElementHeader *h = element;

    (void) data;
    if (h->REH_refCount.WAAH_high != EA_FREE_ELEMENT) {
	h->REH_refCount.WAAH_low = 1;
	h->REH_refCount.WAAH_high = 0;
    }
    return FALSE;
}

/* every unit has the one reference of an unused count again */
void OutboxMediaInitRefCounts(void)
{
    MemHandle mh;
    optr units, pairs = OMLock(&mh, &units);

    (void) pairs;
    ChunkArrayEnum(units, NULL, InitRefCallback);
    VMDirty(mh);
    VMUnlock(mh);
}

static Boolean AddRefForMsgCallback(MailboxInternalTransAddr *a, optr arr,
				    optr msg, void *data)
{
    optr units = *(optr *) data;

    (void) arr; (void) msg;
    ElementArrayAddReference(units, a->MITA_medium);
    return FALSE;
}

/* the message's addresses each have a reference to their unit */
void OutboxMediaAddRefForMsg(MailboxMessage msg)
{
    MemHandle mh;
    optr units, pairs = OMLock(&mh, &units);

    (void) pairs;
    MessageAddrEnum(msg, AddRefForMsgCallback, &units);
    VMDirty(mh);
    VMUnlock(mh);
}

/* the reference InitRefCounts gave each unit goes */
void OutboxMediaDecRefCounts(void)
{
    MemHandle mh;
    optr units, pairs = OMLock(&mh, &units);
    word count, i;

    (void) pairs;
    count = ChunkArrayGetCount(units);
    for (i = 0; i < count; i++) {
	void *e = ChunkArrayElementToPtr(units, i, NULL);

	if (EH_USED(e))
	    ElementArrayRemoveReference(units, i, 0, NULL);
    }
    VMDirty(mh);
    VMUnlock(mh);
}

/* ---- the message's addresses go (MessageCleanup) ---- */

/*
 * OutboxCleanupAddresses: the units of the addresses of a message of the
 * outbox have one reference less each (msg is the message, addrArray its
 * array).
 */
void OutboxCleanupAddresses(optr msg, optr addrArray)
{
    MailboxMessageDesc *d = MessageDesc(msg);
    MailboxTransport transport;
    word transOption;
    word count, i;

    if (!addrArray)
	return;
    transport.MT_id = d->MMD_transportId;
    transport.MT_manuf = d->MMD_transportManuf;
    transOption = d->MMD_transOption;
    /* OMUnregister moves things: take the units first */
    count = ChunkArrayGetCount(addrArray);
    {
	word *tokens = MBAlloc(count * sizeof(word) + 1);

	for (i = 0; i < count; i++)
	    tokens[i] = ((MailboxInternalTransAddr *)
			 ChunkArrayElementToPtr(addrArray, i, NULL))->MITA_medium;
	for (i = 0; i < count; i++)
	    OMUnregister(transport, transOption, tokens[i]);
	MBFree(tokens);
    }
}

typedef struct {
    MediaTransportPair	*list;
    word		max, count;
} AllPairs;

static Boolean AllPairsCallback(void *element, void *data)
{
    AllPairs *a = data;
    OutboxMTPair *p = element;

    if (!EH_USED(element) || a->count >= a->max)
	return FALSE;
    a->list[a->count].MTP_medium = p->OMTP_medium;
    a->list[a->count].MTP_transport.MT_id = p->OMTP_transportId;
    a->list[a->count].MTP_transport.MT_manuf = p->OMTP_transportManuf;
    a->list[a->count].MTP_transOption = p->OMTP_transOption;
    a->count++;
    return FALSE;
}

/*
 * OMGetAllMediaTransportPairs: the pairs of medium and transport that
 * messages in the outbox need (the list of the panel's "Show:").
 */
word OMGetAllMediaTransportPairs(MediaTransportPair *list, word max)
{
    MemHandle mh;
    optr units, pairs = OMLock(&mh, &units);
    AllPairs a;

    a.list = list;
    a.max = max;
    a.count = 0;
    ChunkArrayEnum(pairs, &a, AllPairsCallback);
    VMUnlock(mh);
    return a.count;
}
