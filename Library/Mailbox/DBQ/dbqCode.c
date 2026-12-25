/*
 * dbqCode.c, dbqManager.asm -- after dbqCode.asm: queues of DB items.
 *
 * A queue is a huge array (in a VM file) of DBGroupAndItem, with a
 * DBQHeader after the huge array's directory: the size of an item, the
 * routine that cleans an item up before it is freed, the routine that is
 * told of each item added, a magic number.  Every item starts with a
 * DBQData (reference count, the cleanup routine copied for the item).  An
 * item is in a queue with one reference; whoever else keeps it
 * (DBQGetItem, DBQAddRef) holds one, too; the last DelRef calls the
 * cleanup routine and frees the item.
 *
 * The routines are named by numbers because they are stored in the file
 * (the asm used the library's entry numbers); the library registers them
 * with DBQRegisterRoutine.
 *
 * Differences: the enumeration callback gets the file, the item and a
 * pointer (the asm passed cx, dx, bp, es along); DBQGetCount is also there
 * without error checking.
 */
#include "mailboxInt.h"
#include <string.h>


#define MAX_ROUTINES	16

static struct {
    word	number;
    void	*routine;
} routines[MAX_ROUTINES];

void DBQRegisterRoutine(word number, void *routine)
{
    int i;

    for (i = 0; i < MAX_ROUTINES; i++)
	if (routines[i].routine == NULL || routines[i].number == number) {
	    routines[i].number = number;
	    routines[i].routine = routine;
	    return;
	}
    EC_ERROR(DBQ_ROUTINE_NOT_REGISTERED);
}

static void *GetRoutine(word number)
{
    int i;

    for (i = 0; i < MAX_ROUTINES; i++)
	if (routines[i].routine && routines[i].number == number)
	    return routines[i].routine;
    EC_ERROR(DBQ_ROUTINE_NOT_REGISTERED);
    return NULL;
}

#define CHECK_QUEUE(f, q) EC(DBQCheckQueue((f), (q));)
#define CHECK_ITEM(f, i) EC(DBQCheckGroupAndItem((f), (i));)

VMBlockHandle DBQCreate(VMFileHandle file, word itemSize, word cleanup,
			word addRoutine)
{
    VMBlockHandle q = HugeArrayCreate(file, sizeof(DBGroupAndItem),
				      sizeof(DBQHeader));
    MemHandle mh;
    DBQHeader *h;

    EC(if (cleanup != DBQ_NO_CLEANUP) GetRoutine(cleanup);)
    EC(if (addRoutine != DBQ_NO_ADD_ROUTINE) GetRoutine(addRoutine);)
    h = VMLock(file, q, &mh);
    h->DBQH_itemSize = itemSize;
    h->DBQH_cleanup = cleanup;
    h->DBQH_addRoutine = addRoutine;
    h->DBQH_magic = DBQ_MAGIC_NUMBER;
    VMDirty(mh);
    VMUnlock(mh);
    return q;
}

/* the queue's header data */
static void QueueData(VMFileHandle file, VMBlockHandle q, word *itemSize,
		      word *cleanup, word *addRoutine)
{
    MemHandle mh;
    DBQHeader *h = VMLock(file, q, &mh);

    if (itemSize)
	*itemSize = h->DBQH_itemSize;
    if (cleanup)
	*cleanup = h->DBQH_cleanup;
    if (addRoutine)
	*addRoutine = h->DBQH_addRoutine;
    VMUnlock(mh);
}

void DBQAddRef(VMFileHandle file, DBGroupAndItem item)
{
    DBQData *d;

    CHECK_ITEM(file, item);
    d = DBLockUngrouped(file, item);
    d->DBQD_refCount++;
    EC_ERROR_IF(!d->DBQD_refCount, DBQ_REF_COUNT_OVERFLOW);
    DBDirty(d);
    DBUnlock(d);
}

void DBQDelRef(VMFileHandle file, DBGroupAndItem item)
{
    DBQData *d;
    word cleanup;

    CHECK_ITEM(file, item);
    d = DBLockUngrouped(file, item);
    EC_ERROR_IF(!d->DBQD_refCount, DBQ_REF_COUNT_UNDERFLOW);
    if (--d->DBQD_refCount) {
	DBDirty(d);
	DBUnlock(d);
	return;
    }
    cleanup = d->DBQD_cleanup;
    DBUnlock(d);
    if (cleanup != DBQ_NO_CLEANUP)
	((DBQCleanupRoutine) GetRoutine(cleanup))(file, item);
    DBFreeUngrouped(file, item);
}

void DBQAdd(VMFileHandle file, VMBlockHandle queue, DBGroupAndItem item)
{
    word addRoutine;

    CHECK_QUEUE(file, queue);
    CHECK_ITEM(file, item);
    DBQAddRef(file, item);
    HugeArrayAppend(file, queue, 1, &item);
    QueueData(file, queue, NULL, NULL, &addRoutine);
    if (addRoutine != DBQ_NO_ADD_ROUTINE)
	((DBQAddRoutine) GetRoutine(addRoutine))(file, queue, item);
}

typedef struct {
    DBGroupAndItem	item;
    dword		index;
    Boolean		found;
} FindData;

static Boolean FindCallback(void *element, void *enumData)
{
    FindData *d = enumData;
    DBGroupAndItem it;

    memcpy(&it, element, sizeof(it));
    if (it == d->item) {
	d->found = TRUE;
	return TRUE;
    }
    d->index++;
    return FALSE;
}

static Boolean Find(VMFileHandle file, VMBlockHandle queue,
		    DBGroupAndItem item, dword *index)
{
    FindData d;

    d.item = item;
    d.index = 0;
    d.found = FALSE;
    HugeArrayEnum(file, queue, FindCallback, 0, 0xffffffffUL, &d);
    if (index)
	*index = d.index;
    return d.found;
}

Boolean DBQRemove(VMFileHandle file, VMBlockHandle queue, DBGroupAndItem item)
{
    dword index;

    CHECK_QUEUE(file, queue);
    CHECK_ITEM(file, item);
    if (!Find(file, queue, item, &index))
	return FALSE;
    DBQDelRef(file, item);
    HugeArrayDelete(file, queue, 1, index);
    return TRUE;
}

DBGroupAndItem DBQGetItemNoRef(VMFileHandle file, VMBlockHandle queue,
			       dword index)
{
    void *p;
    word size;
    DBGroupAndItem item;

    CHECK_QUEUE(file, queue);
    if (!HAL_COUNT(HugeArrayLock(file, queue, index, &p, &size)))
	return 0;
    memcpy(&item, p, sizeof(item));
    HugeArrayUnlock(p);
    CHECK_ITEM(file, item);
    return item;
}

DBGroupAndItem DBQGetItem(VMFileHandle file, VMBlockHandle queue, dword index)
{
    DBGroupAndItem item = DBQGetItemNoRef(file, queue, index);

    if (item)
	DBQAddRef(file, item);
    return item;
}

typedef struct {
    VMFileHandle	file;
    DBQEnumCallback	callback;
    void		*enumData;
} EnumData;

static Boolean EnumCallback(void *element, void *enumData)
{
    EnumData *d = enumData;
    DBGroupAndItem item;

    memcpy(&item, element, sizeof(item));
    return d->callback(d->file, item, d->enumData);
}

Boolean DBQEnum(VMFileHandle file, VMBlockHandle queue,
		DBQEnumCallback callback, void *enumData)
{
    EnumData d;

    CHECK_QUEUE(file, queue);
    d.file = file;
    d.callback = callback;
    d.enumData = enumData;
    return HugeArrayEnum(file, queue, EnumCallback, 0, 0xffffffffUL, &d);
}

typedef struct {
    VMFileHandle	file;
    VMBlockHandle	result;
    const byte		*buf;
    word		size;
    word		offset;
} MatchData;

static Boolean MatchCallback(void *element, void *enumData)
{
    MatchData *d = enumData;
    DBGroupAndItem item;
    byte *p;

    memcpy(&item, element, sizeof(item));
    p = DBLockUngrouped(d->file, item);
#if ERROR_CHECK
    {
	word size, got;

	DBInfoUngrouped(d->file, item, &size);
	got = size;
	EC_ERROR_IF(got < d->offset, COMPARISON_OFFSET_BEYOND_BOUNDS_OF_ITEM);
	EC_ERROR_IF(got < d->offset + d->size,
		    ITEM_TOO_SMALL_FOR_COMPLETE_COMPARISON);
    }
#endif
    {
	Boolean same = !memcmp(p + d->offset, d->buf, d->size);

	DBUnlock(p);
	if (same)
	    DBQAdd(d->file, d->result, item);
    }
    return FALSE;
}

VMBlockHandle DBQMatch(VMFileHandle file, VMBlockHandle queue, const void *buf,
		       word size, word offset)
{
    MatchData d;
    word itemSize, cleanup;

    CHECK_QUEUE(file, queue);
    QueueData(file, queue, &itemSize, &cleanup, NULL);
    d.file = file;
    d.result = DBQCreate(file, itemSize, cleanup, DBQ_NO_ADD_ROUTINE);
    d.buf = buf;
    d.size = size;
    d.offset = offset;
    HugeArrayEnum(file, queue, MatchCallback, 0, 0xffffffffUL, &d);
    return d.result;
}

static Boolean DestroyCallback(void *element, void *enumData)
{
    VMFileHandle file = *(VMFileHandle *) enumData;
    DBGroupAndItem item;

    memcpy(&item, element, sizeof(item));
    if (DBInfoUngrouped(file, item, NULL))
	DBQDelRef(file, item);
    return FALSE;
}

void DBQDestroy(VMFileHandle file, VMBlockHandle queue)
{
    CHECK_QUEUE(file, queue);
    HugeArrayEnum(file, queue, DestroyCallback, 0, 0xffffffffUL, &file);
    HugeArrayDestroy(file, queue);
}

DBGroupAndItem DBQAlloc(VMFileHandle file, VMBlockHandle queue)
{
    word itemSize, cleanup;
    DBGroupAndItem item;
    DBQData *d;

    CHECK_QUEUE(file, queue);
    QueueData(file, queue, &itemSize, &cleanup, NULL);
    item = DBAllocUngrouped(file, itemSize);
    d = DBLockUngrouped(file, item);
    d->DBQD_refCount = 1;
    d->DBQD_cleanup = cleanup;
    DBDirty(d);
    DBUnlock(d);
    return item;
}

void DBQFree(VMFileHandle file, DBGroupAndItem item)
{
    DBQDelRef(file, item);
}

dword DBQGetCount(VMFileHandle file, VMBlockHandle queue)
{
    CHECK_QUEUE(file, queue);
    return HugeArrayGetCount(file, queue);
}

Boolean DBQCheckMember(VMFileHandle file, VMBlockHandle queue,
		       DBGroupAndItem item)
{
    CHECK_QUEUE(file, queue);
    CHECK_ITEM(file, item);
    return Find(file, queue, item, NULL);
}

Boolean DBQGetIndex(VMFileHandle file, VMBlockHandle queue,
		    DBGroupAndItem item, dword *index)
{
    CHECK_QUEUE(file, queue);
    CHECK_ITEM(file, item);
    return Find(file, queue, item, index);
}

/* dbqCode.asm, the Init resource: is the block a DBQ? (after a crash) */
Boolean DBQCheckIsDBQ(VMFileHandle file, VMBlockHandle block)
{
    MemHandle mh;
    DBQHeader *h = VMLock(file, block, &mh);
    Boolean is = h->DBQH_magic == DBQ_MAGIC_NUMBER;

    VMUnlock(mh);
    return is;
}
