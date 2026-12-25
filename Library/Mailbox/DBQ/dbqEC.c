/*
 * dbqEC.c -- after dbqEC.asm: the checks of the queue routines.
 */
#include "mailboxInt.h"

#if ERROR_CHECK


/* the handle is the block of a huge array's directory and a DBQ */
void DBQCheckQueue(VMFileHandle file, VMBlockHandle queue)
{
    VMInfoStruct info;
    MemHandle mh;
    DBQHeader *h;
    Boolean is;

    EC_ERROR_IF(!VMInfo(file, queue, &info) || info.userId != SVMID_HA_DIR_ID,
		INVALID_DBQ_HANDLE);
    h = VMLock(file, queue, &mh);
    is = h->DBQH_magic == DBQ_MAGIC_NUMBER;
    VMUnlock(mh);
    EC_ERROR_IF(!is, NOT_A_DBQ);
    ECCheckHugeArray(file, queue);
}

/* the item can be locked */
void DBQCheckGroupAndItem(VMFileHandle file, DBGroupAndItem item)
{
    void *p = DBLockUngrouped(file, item);

    DBUnlock(p);
}

#endif
