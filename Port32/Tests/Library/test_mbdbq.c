/*
 * test_mbdbq.c -- the DBQ of the Mailbox library (Library/Mailbox/DBQ,
 * Port32/ABI.md 13gb): queues of DB items in a VM file.  Alloc, add (the
 * add routine is told), count, get with and without a reference, index,
 * membership, enumeration (stopped, too), remove, match, the cleanup
 * routine when the last reference goes, destroy.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mailboxInt.h"

static int fails;

#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

typedef struct {
    DBQData	hdr;
    word	value;
    char	tag[6];
} TestItem;

#define CLEANUP_NO	3
#define ADD_NO		4

static int cleaned, added;
static DBGroupAndItem lastCleaned;

static void Cleanup(VMFileHandle f, DBGroupAndItem item)
{
    (void) f;
    cleaned++;
    lastCleaned = item;
}

static void AddRoutine(VMFileHandle f, VMBlockHandle q, DBGroupAndItem item)
{
    (void) f; (void) q; (void) item;
    added++;
}

static DBGroupAndItem NewItem(VMFileHandle f, VMBlockHandle q, word value,
			      const char *tag)
{
    DBGroupAndItem it = DBQAlloc(f, q);
    TestItem *t = DBLockUngrouped(f, it);

    t->value = value;
    strcpy(t->tag, tag);
    DBDirty(t);
    DBUnlock(t);
    return it;
}

static word Value(VMFileHandle f, DBGroupAndItem it)
{
    TestItem *t = DBLockUngrouped(f, it);
    word v = t->value;

    DBUnlock(t);
    return v;
}

static word Refs(VMFileHandle f, DBGroupAndItem it)
{
    TestItem *t = DBLockUngrouped(f, it);
    word v = t->hdr.DBQD_refCount;

    DBUnlock(t);
    return v;
}

typedef struct { word sum, n, stopAt; } EnumState;

static Boolean EnumCb(VMFileHandle f, DBGroupAndItem it, void *d)
{
    EnumState *s = d;

    s->sum += Value(f, it);
    s->n++;
    return s->n == s->stopAt;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char top[260], *slash, path[300];
    VMFileHandle f;
    VMBlockHandle q, q2;
    DBGroupAndItem a, b, c, g;
    EnumState es;
    dword idx;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBDBQTOP");
    ghal_fs_mkdir(top);
    sprintf(path, "%s/PRIVDATA", top);
    ghal_fs_mkdir(path);
    sprintf(path, "%s/PRIVDATA/dbqtest.vm", top);
    remove(path);
    sprintf(path, "%s/geos.ini", top);
    remove(path);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    FileSetStandardPath(SP_PRIVATE_DATA);
    f = VMOpen("dbqtest.vm", VMAF_FORCE_READ_WRITE, VMO_CREATE_TRUNCATE, 0);
    CHECK(f != 0);
    DBQRegisterRoutine(CLEANUP_NO, (void *) Cleanup);
    DBQRegisterRoutine(ADD_NO, (void *) AddRoutine);

    q = DBQCreate(f, sizeof(TestItem), CLEANUP_NO, ADD_NO);
    CHECK(DBQCheckIsDBQ(f, q));
    CHECK(DBQGetCount(f, q) == 0);
    CHECK(DBQGetItem(f, q, 0) == 0);			/* empty */
    es.sum = es.n = 0; es.stopAt = 0;
    CHECK(!DBQEnum(f, q, EnumCb, &es) && es.n == 0);

    a = NewItem(f, q, 10, "aa");
    b = NewItem(f, q, 20, "bb");
    c = NewItem(f, q, 30, "aa");
    CHECK(Refs(f, a) == 1);
    DBQAdd(f, q, a);					/* the queue's reference */
    DBQAdd(f, q, b);
    DBQAdd(f, q, c);
    CHECK(added == 3);
    CHECK(Refs(f, a) == 2);
    DBQFree(f, a); DBQFree(f, b); DBQFree(f, c);	/* the allocator's */
    CHECK(Refs(f, a) == 1 && cleaned == 0);
    CHECK(DBQGetCount(f, q) == 3);

    /* get with a reference, without */
    g = DBQGetItem(f, q, 1);
    CHECK(g == b && Refs(f, b) == 2);
    DBQDelRef(f, g);
    CHECK(DBQGetItemNoRef(f, q, 2) == c && Refs(f, c) == 1);
    CHECK(DBQGetItemNoRef(f, q, 3) == 0);

    /* index, member */
    CHECK(DBQGetIndex(f, q, c, &idx) && idx == 2);
    CHECK(DBQGetIndex(f, q, a, &idx) && idx == 0);
    CHECK(DBQCheckMember(f, q, b));

    /* enumerate, all and stopped */
    es.sum = es.n = 0; es.stopAt = 0;
    CHECK(!DBQEnum(f, q, EnumCb, &es) && es.n == 3 && es.sum == 60);
    es.sum = es.n = 0; es.stopAt = 2;
    CHECK(DBQEnum(f, q, EnumCb, &es) && es.n == 2 && es.sum == 30);

    /* match: the tag "aa" of a and c */
    q2 = DBQMatch(f, q, "aa", 3, offsetof(TestItem, tag));
    CHECK(q2 != 0 && DBQGetCount(f, q2) == 2);
    CHECK(DBQCheckMember(f, q2, a) && DBQCheckMember(f, q2, c) &&
	  !DBQCheckMember(f, q2, b));
    CHECK(Refs(f, a) == 2);
    DBQDestroy(f, q2);				/* refs back, no cleanup */
    CHECK(Refs(f, a) == 1 && cleaned == 0);

    /* remove: the queue's reference goes, the item is cleaned up */
    CHECK(DBQRemove(f, q, b));
    CHECK(cleaned == 1 && lastCleaned == b);
    g = NewItem(f, q, 99, "zz");
    CHECK(!DBQRemove(f, q, g));			/* not in the queue */
    DBQFree(f, g);
    CHECK(cleaned == 2 && lastCleaned == g);
    cleaned = 1;
    CHECK(DBQGetCount(f, q) == 2);
    CHECK(DBQGetItemNoRef(f, q, 1) == c);

    /* an item that somebody else keeps survives its removal */
    DBQAddRef(f, a);
    CHECK(DBQRemove(f, q, a) && cleaned == 1 && Refs(f, a) == 1);
    DBQDelRef(f, a);
    CHECK(cleaned == 2 && lastCleaned == a);

    /* destroy: the rest of the items go */
    DBQDestroy(f, q);
    CHECK(cleaned == 3 && lastCleaned == c);

    /* a queue without routines */
    q = DBQCreate(f, sizeof(TestItem), DBQ_NO_CLEANUP, DBQ_NO_ADD_ROUTINE);
    a = NewItem(f, q, 7, "x");
    DBQAdd(f, q, a);
    DBQFree(f, a);
    CHECK(DBQGetCount(f, q) == 1 && added == 3);
    DBQDestroy(f, q);
    CHECK(cleaned == 3);

    VMClose(f, FALSE);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
