/*
 * test_irlmp.c -- the IrLMP library (Library/Irlmp, irlmp.geo, the order
 * of the entries of irlmp32.gp), as far as it is ported: the IR object
 * database (Irdb).  The test calls the entries and then reads the
 * database file (a VM file in SP_USER_DATA, shared with the library) for
 * itself: the object array in the map block, the attribute arrays.  The
 * objects of the ini file (category IRDB) are there when the library is
 * loaded.  The expectations are what irdbApi.asm and irdbInternal.asm
 * do, not what the library answers (Port32/ABI.md 13hz).
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <lmem.h>
#include <vm.h>
#include <chunkarr.h>
#include <initfile.h>
#include <Internal/irlapDr.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char irlmp_geode[], netutils_geode[], ansic_geode[],
    math_geode[],
    ui_geode[];
extern const unsigned long irlmp_geode_size, netutils_geode_size,
    ansic_geode_size,
    math_geode_size, ui_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

enum { E_OPEN, E_CLOSE, E_CREATE, E_DELETE, E_ADD, E_COUNT };
static void *fn[E_COUNT];

typedef unsigned short word;
typedef unsigned char byte;

#define IET_OK		0
#define IET_NO_OBJECT	10
#define ICEF_PERMANENT	0x80
#define IIVT_MISSING	0
#define IIVT_INTEGER	1
#define IIVT_OCTET	2
#define IIVT_STRING	3

static word Open(void)
{
    return ((word (*)(void)) fn[E_OPEN])();
}
static word Close(void)
{
    return ((word (*)(void)) fn[E_CLOSE])();
}
static word Create(const char *name, word len, word client, word flags,
		   word *id)
{
    return ((word (*)(const char *, word, word, word, word *))
	    fn[E_CREATE])(name, len, client, flags, id);
}
static word Delete(word id)
{
    return ((word (*)(word)) fn[E_DELETE])(id);
}
static word Add(word id, const char *name, word nlen, word type,
		const void *data, word dlen, word *count)
{
    return ((word (*)(word, const char *, word, word, const void *, word,
		      word *)) fn[E_ADD])(id, name, nlen, type, data, dlen,
					  count);
}

/* ----- the file, read for itself ----- */

/* the layout of the structures (irdbConstant.def, packed) */
#define OAE_ID(e)	(e[0] | (e[1] << 8))
#define OAE_CLIENT(e)	(e[2] | (e[3] << 8))
#define OAE_FLAGS(e)	(e[4])
#define OAE_ABLK(e)	(e[5] | (e[6] << 8))
#define OAE_ACH(e)	(e[7] | (e[8] << 8))
#define OAE_NSIZE(e)	(e[9])
#define OAE_NAME(e)	((const char *) (e + 10))
#define AAE_TYPE(a)	(a[0])
#define AAE_NAME(a)	(a[1] | (a[2] << 8))
#define AAE_NSIZE(a)	(a[3])
#define AAE_DATA(a)	(a + 4)

static VMFileHandle file;

static int OpenFile(void)
{
    FilePushDir();
    FileSetStandardPath(SP_USER_DATA);
    file = VMOpen("IR Object Database",
		  VMAF_FORCE_SHARED_MULTIPLE | VMAF_FORCE_READ_WRITE,
		  VMO_OPEN, 0);
    FilePopDir();
    return file != 0;
}

/* lock the object array: the memory block, the array */
static optr ObjArray(MemHandle *mh)
{
    MemHandle mm;
    const byte *mb;
    VMBlockHandle blk;
    word ch;

    mb = VMLock(file, VMGetMapBlock(file), &mm);
    blk = mb[0] | (mb[1] << 8);
    ch = mb[2] | (mb[3] << 8);
    VMUnlock(mm);
    VMLock(file, blk, mh);
    return ConstructOptr(*mh, ch);
}

static word Count(void)
{
    MemHandle mh;
    optr a = ObjArray(&mh);
    word n = ChunkArrayGetCount(a);

    VMUnlock(mh);
    return n;
}

/* the element with this ID: copied (size bytes) to buf, the number of the
 * element or -1 */
static int Find(word id, byte *buf, word *size)
{
    MemHandle mh;
    optr a = ObjArray(&mh);
    word n = ChunkArrayGetCount(a), i;
    int r = -1;

    for (i = 0; i < n && r < 0; i++) {
	word sz;
	const byte *e = ChunkArrayElementToPtr(a, i, &sz);

	if (OAE_ID(e) == id) {
	    memcpy(buf, e, sz);
	    *size = sz;
	    r = i;
	}
    }
    VMUnlock(mh);
    return r;
}

/* the attributes of the object (copied element; the data read from the
 * chunks): the number of the attributes */
static int AttrCount(const byte *e)
{
    MemHandle mh;
    optr a;
    int n;

    if (!OAE_ABLK(e))
	return 0;
    VMLock(file, OAE_ABLK(e), &mh);
    a = ConstructOptr(mh, OAE_ACH(e));
    n = ChunkArrayGetCount(a);
    VMUnlock(mh);
    return n;
}

/* attribute i of the object: type, name, and the data: for an integer the
 * four bytes in data, for a sequence or string the bytes (dsize) and for
 * a string the character set in *charset */
static int Attr(const byte *e, int i, int *type, char *name, byte *data,
		int *dsize, int *charset)
{
    MemHandle mh;
    optr a;
    const byte *p;
    word sz;

    VMLock(file, OAE_ABLK(e), &mh);
    a = ConstructOptr(mh, OAE_ACH(e));
    p = ChunkArrayElementToPtr(a, i, &sz);
    *type = AAE_TYPE(p);
    {
	word nch = AAE_NAME(p);
	byte *np = LMemDeref(ConstructOptr(mh, nch));

	memcpy(name, np, AAE_NSIZE(p));
	name[AAE_NSIZE(p)] = 0;
    }
    *dsize = 0;
    *charset = 0;
    if (*type == IIVT_INTEGER) {
	memcpy(data, AAE_DATA(p), 4);
	*dsize = 4;
    } else if (*type == IIVT_OCTET || *type == IIVT_STRING) {
	const byte *d = AAE_DATA(p);
	word ch;
	byte *dp;

	if (*type == IIVT_OCTET) {
	    *dsize = d[0] | (d[1] << 8);
	    ch = d[2] | (d[3] << 8);
	} else {
	    *charset = d[0];
	    *dsize = d[1];
	    ch = d[2] | (d[3] << 8);
	}
	dp = LMemDeref(ConstructOptr(mh, ch));
	memcpy(data, dp, *dsize);
    }
    VMUnlock(mh);
    return 1;
}

/* ----- the ini file's objects ----- */

static void IniObjects(void)
{
    static const byte intBytes[4] = { 0x00, 0x00, 0x01, 0x23 };
    static const byte seqBytes[3] = { 0xde, 0xad, 0xbe };

    InitFileWriteStringSection("IRDB", "Objects", "IniObj");
    InitFileWriteStringSection("IRDB", "Objects", "IniTemp");
    InitFileWriteString("IniObj", "ClassName", "IniClass");
    InitFileWriteBoolean("IniObj", "Permanent", TRUE);
    InitFileWriteStringSection("IniObj", "Attributes", "Num");
    InitFileWriteStringSection("IniObj", "Attributes", "Seq");
    InitFileWriteStringSection("IniObj", "Attributes", "Str");
    InitFileWriteStringSection("IniObj", "Attributes", "Gone");
    InitFileWriteInteger("IniObj", "Num_type", IIVT_INTEGER);
    InitFileWriteData("IniObj", "Num_data", intBytes, 4);
    InitFileWriteInteger("IniObj", "Seq_type", IIVT_OCTET);
    InitFileWriteData("IniObj", "Seq_data", seqBytes, 3);
    InitFileWriteInteger("IniObj", "Str_type", IIVT_STRING);
    InitFileWriteString("IniObj", "Str_data", "hello");
    InitFileWriteInteger("IniObj", "Gone_type", IIVT_MISSING);
    InitFileWriteString("IniTemp", "ClassName", "TempClass");
}

/* the library is loaded: the ini objects are in the file */
static void IniCheck(void)
{
    byte e[300], data[300];
    word size, id;
    char name[300];
    int type, dsize, cs;

    /* two objects with the IDs 0 and 1 */
    CHECK(Count() == 2);
    CHECK(Find(0, e, &size) == 0);
    CHECK(OAE_NSIZE(e) == 8 && !memcmp(OAE_NAME(e), "IniClass", 8));
    CHECK(OAE_FLAGS(e) == ICEF_PERMANENT);
    CHECK(AttrCount(e) == 4);
    Attr(e, 0, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_INTEGER && !strcmp(name, "Num") &&
	  !memcmp(data, "\x00\x00\x01\x23", 4));
    Attr(e, 1, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_OCTET && !strcmp(name, "Seq") && dsize == 3 &&
	  !memcmp(data, "\xde\xad\xbe", 3));
    Attr(e, 2, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_STRING && !strcmp(name, "Str") && dsize == 5 &&
	  !memcmp(data, "hello", 5) && cs == 0);
    Attr(e, 3, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_MISSING && !strcmp(name, "Gone"));
    CHECK(Find(1, e, &size) == 1);
    CHECK(OAE_NSIZE(e) == 9 && !memcmp(OAE_NAME(e), "TempClass", 9));
    CHECK(OAE_FLAGS(e) == 0 && AttrCount(e) == 0);
    (void) id;
}

static void Entries(void)
{
    byte e[300], data[300];
    word size, id, id2, id3, count;
    char name[300];
    int type, dsize, cs, i;
    const word cl = 0x4321;
    unsigned int ival = 0x0a0b0c0d;

    /* the IDs: the last plus one */
    CHECK(Create("Alpha", 0, cl, 0, &id) == IET_OK && id == 2);
    CHECK(Create("BetaClass", 4, 7, ICEF_PERMANENT, &id2) == IET_OK &&
	  id2 == 3);
    CHECK(Find(id, e, &size) == 2);
    CHECK(OAE_NSIZE(e) == 5 && !memcmp(OAE_NAME(e), "Alpha", 5));
    CHECK(OAE_CLIENT(e) == cl && OAE_FLAGS(e) == 0 && OAE_ABLK(e) == 0);
    CHECK(Find(id2, e, &size) == 3);
    CHECK(OAE_NSIZE(e) == 4 && !memcmp(OAE_NAME(e), "Beta", 4));
    CHECK(OAE_CLIENT(e) == 7 && OAE_FLAGS(e) == ICEF_PERMANENT);
    CHECK(Count() == 4);

    /* attributes: an integer in the order of the frames, a sequence, a
     * string with the character set, a missing one; a length given and
     * null terminated */
    CHECK(Add(id, "Int", 0, IIVT_INTEGER, &ival, 0, &count) == IET_OK &&
	  count == 1);
    CHECK(Add(id, "Seq1234", 3, IIVT_OCTET, "\x01\x02\x03\x04\x05", 5,
	      &count) == IET_OK && count == 2);
    CHECK(Add(id, "Str", 0, IIVT_STRING, "text!", 0x0105, &count) ==
	  IET_OK && count == 3);
    CHECK(Add(id, "Nul", 0, IIVT_STRING, "abc", 0, &count) == IET_OK &&
	  count == 4);
    CHECK(Add(id, "Miss", 0, IIVT_MISSING, NULL, 0, &count) == IET_OK &&
	  count == 5);
    CHECK(Find(id, e, &size) == 2 && OAE_ABLK(e) != 0);
    CHECK(AttrCount(e) == 5);
    Attr(e, 0, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_INTEGER && !strcmp(name, "Int") &&
	  !memcmp(data, "\x0a\x0b\x0c\x0d", 4));
    Attr(e, 1, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_OCTET && !strcmp(name, "Seq") && dsize == 5 &&
	  !memcmp(data, "\x01\x02\x03\x04\x05", 5));
    Attr(e, 2, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_STRING && !strcmp(name, "Str") && dsize == 5 &&
	  !memcmp(data, "text!", 5) && cs == 1);
    Attr(e, 3, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_STRING && !strcmp(name, "Nul") && dsize == 3 &&
	  !memcmp(data, "abc", 3) && cs == 0);
    Attr(e, 4, &type, name, data, &dsize, &cs);
    CHECK(type == IIVT_MISSING && !strcmp(name, "Miss"));
    CHECK(Add(99, "X", 0, IIVT_MISSING, NULL, 0, &count) == IET_NO_OBJECT);

    /* delete: not found, the middle, the last; the next ID is the one of
     * the (new) last plus one */
    CHECK(Delete(99) == IET_NO_OBJECT);
    CHECK(Delete(id) == IET_OK && Count() == 3);
    CHECK(Find(id, e, &size) < 0);
    CHECK(Create("Gamma", 0, 9, 0, &id3) == IET_OK && id3 == 4);
    CHECK(Delete(id3) == IET_OK && Delete(id2) == IET_OK);
    CHECK(Create("Delta", 0, 9, 0, &id3) == IET_OK && id3 == 2);
    CHECK(Count() == 3);
    CHECK(Delete(id3) == IET_OK);

    /* the count of the clients: the library holds one */
    CHECK(Open() == IET_OK && Open() == IET_OK);
    CHECK(Close() == IET_OK && Close() == IET_OK);
    CHECK(Count() == 2);
    for (i = 0; i < 20; i++) {
	char nm[8];

	sprintf(nm, "N%d", i);
	CHECK(Create(nm, 0, 1, 0, &id) == IET_OK);
    }
    CHECK(Count() == 22);
}


/* ----- Utils: endpoints, sets, PDUs, QOS ----- */

enum { U_INIT = 5, U_EXIT, U_ALLOC, U_GETLOCKED, U_GETEXCL, U_UNLOCK,
       U_FREE, U_TEST, U_BYLOCAL, U_BYLSAPS, U_GETLSAPS, U_GETDEST,
       U_CSET, U_DSET, U_CLEAR, U_ADD, U_REMOVE, U_ENUM, U_COUNT, U_MEMBER,
       U_ALLOCPDU, U_MKCONN, U_MKDISC, U_MKCONF, U_MKDATA, U_PDULSAPS,
       U_PDUOP, U_PDUPARAM, U_SETREQ, U_GETREQ, U_GETQOS, U_SETPARAMS,
       U_ALLOCHUGE, U_LAST };
static void *ufn[U_LAST];
static void *hlock, *hunlock;

/* the endpoint (irlmpInt.goh, packed): the bytes of the fields we use */
#define EP_NEXT(e)	((e)[0] | ((e)[1] << 8))
#define EP_LSAP(e)	((e)[3])
#define EP_DESTSEL(e)	((e)[8])

static unsigned UAlloc(unsigned char sel, unsigned short *ep,
		       unsigned char **e)
{
    return ((unsigned (*)(unsigned char, unsigned short *,
			  unsigned char **)) ufn[U_ALLOC])(sel, ep, e);
}
static void UUnlock(void)
{
    ((void (*)(void)) ufn[U_UNLOCK])();
}
static unsigned char *UGet(unsigned short ep)
{
    return ((unsigned char *(*)(unsigned short)) ufn[U_GETLOCKED])(ep);
}
static int ByLocal(unsigned char sel, unsigned short *ep)
{
    return ((unsigned char (*)(unsigned char, unsigned short *))
	    ufn[U_BYLOCAL])(sel, ep);
}
static int ByLsaps(unsigned char l, unsigned char d, unsigned short *ep)
{
    return ((unsigned char (*)(unsigned char, unsigned char,
			       unsigned short *)) ufn[U_BYLSAPS])(l, d, ep);
}

static void Endpoints(void)
{
    unsigned short ep[200], x, y;
    unsigned char *e;
    int i, n;

    CHECK(((unsigned char (*)(void)) ufn[U_INIT])() == 0);
    CHECK(((unsigned char (*)(void)) ufn[U_TEST])() != 0);
    /* a given LSAP-Sel */
    CHECK(UAlloc(0x10, &ep[0], &e) == 0 && EP_LSAP(e) == 0x10);
    UUnlock();
    CHECK(ByLocal(0x10, &x) == 0 && x == ep[0]);
    CHECK(ByLocal(0x11, &x) != 0);
    /* any: the first unused from 1 on */
    CHECK(UAlloc(0xff, &ep[1], &e) == 0 && EP_LSAP(e) == 1);
    UUnlock();
    CHECK(UAlloc(0xff, &ep[2], &e) == 0 && EP_LSAP(e) == 2);
    UUnlock();
    /* the same LSAP-Sel again: the newest first, the other linked */
    CHECK(UAlloc(1, &ep[3], &e) == 0 && EP_NEXT(e) == ep[1]);
    UUnlock();
    CHECK(ByLocal(1, &x) == 0 && x == ep[3]);
    /* the destination LSAP-Sel tells them apart */
    e = UGet(ep[3]);
    e[8] = 0x31;
    UUnlock();
    e = UGet(ep[1]);
    e[8] = 0x32;
    UUnlock();
    CHECK(ByLsaps(1, 0x31, &x) == 0 && x == ep[3]);
    CHECK(ByLsaps(1, 0x32, &x) == 0 && x == ep[1]);
    CHECK(ByLsaps(1, 0x33, &x) != 0);
    CHECK(ByLsaps(5, 0x31, &x) != 0);
    /* the LSAP-Sels: source low, destination high; the remote ID */
    CHECK(((unsigned short (*)(unsigned short)) ufn[U_GETLSAPS])(ep[3]) ==
	  (0x3100 | 1));
    e = UGet(ep[3]);
    e[4] = 0x78; e[5] = 0x56; e[6] = 0x34; e[7] = 0x12;
    UUnlock();
    {
	dword addr = 0;
	unsigned char sel = 0;

	((void (*)(unsigned short, dword *, unsigned char *))
	 ufn[U_GETDEST])(ep[3], &addr, &sel);
	CHECK(addr == 0x12345678 && sel == 0x31);
    }
    /* freeing the first of the chain, then the one behind it */
    ((void (*)(unsigned short)) ufn[U_FREE])(ep[3]);
    CHECK(ByLocal(1, &x) == 0 && x == ep[1]);
    ((void (*)(unsigned short)) ufn[U_FREE])(ep[1]);
    CHECK(ByLocal(1, &x) != 0);
    /* all LSAP-Sels (1..0x80) in use: 1 is free again, 2 and 0x10 are not;
     * the others are allocated, then no more */
    n = 0;
    for (i = 0; i < 200; i++) {
	unsigned r = UAlloc(0xff, &y, &e);

	if (r != 0) {
	    CHECK(r == 4);
	    break;
	}
	UUnlock();
	ep[n++] = y;
    }
    CHECK(n == 0x80 - 2);		/* 1..0x80 without 2 and 0x10 */
    /* the one freed is used again */
    ((void (*)(unsigned short)) ufn[U_FREE])(ep[5]);
    CHECK(UAlloc(0xff, &y, &e) == 0 && EP_LSAP(e) == 7);
    UUnlock();
}

static int EnumSum;
static unsigned char EnumCb(void *elt, void *data)
{
    EnumSum += *(unsigned short *) elt;
    return *(unsigned short *) elt == *(unsigned short *) data;
}

static void Sets(void)
{
    unsigned short s = ((unsigned short (*)(void)) ufn[U_CSET])();
    unsigned short stop = 30;

    CHECK(s != 0);
    CHECK(((unsigned short (*)(unsigned short)) ufn[U_COUNT])(s) == 0);
    ((void (*)(unsigned short, unsigned short)) ufn[U_ADD])(s, 10);
    ((void (*)(unsigned short, unsigned short)) ufn[U_ADD])(s, 20);
    ((void (*)(unsigned short, unsigned short)) ufn[U_ADD])(s, 30);
    ((void (*)(unsigned short, unsigned short)) ufn[U_ADD])(s, 40);
    CHECK(((unsigned short (*)(unsigned short)) ufn[U_COUNT])(s) == 4);
    CHECK(((unsigned char (*)(unsigned short, unsigned short))
	   ufn[U_MEMBER])(s, 20));
    CHECK(!((unsigned char (*)(unsigned short, unsigned short))
	    ufn[U_MEMBER])(s, 25));
    CHECK(((unsigned char (*)(unsigned short, unsigned short))
	   ufn[U_REMOVE])(s, 20));
    CHECK(!((unsigned char (*)(unsigned short, unsigned short))
	    ufn[U_REMOVE])(s, 20));
    CHECK(((unsigned short (*)(unsigned short)) ufn[U_COUNT])(s) == 3);
    /* the enumeration stops where the callback says so: 10 + 30 */
    EnumSum = 0;
    CHECK(((unsigned char (*)(unsigned short, void *, void *))
	   ufn[U_ENUM])(s, (void *) EnumCb, &stop));
    CHECK(EnumSum == 40);
    stop = 99;
    EnumSum = 0;
    CHECK(!((unsigned char (*)(unsigned short, void *, void *))
	    ufn[U_ENUM])(s, (void *) EnumCb, &stop));
    CHECK(EnumSum == 80);
    ((void (*)(unsigned short)) ufn[U_CLEAR])(s);
    CHECK(((unsigned short (*)(unsigned short)) ufn[U_COUNT])(s) == 0);
    ((void (*)(unsigned short)) ufn[U_DSET])(s);
}

typedef struct {
    unsigned short size, offset;
    optr data;
} Args;				/* IrlmpDataArgs */

static unsigned char *PduBytes(optr buf, unsigned short offset)
{
    unsigned char *base =
	((unsigned char *(*)(unsigned short)) hlock)(OptrToHandle(buf));
    unsigned char *p = (unsigned char *) LMemDeref(buf) + offset;

    (void) base;
    return p;
}

static void Pdus(void)
{
    optr buf;
    unsigned short off, size, no, ns;
    unsigned char *p;
    Args a;

    CHECK(!((unsigned char (*)(optr *, unsigned short *,
			       unsigned short *)) ufn[U_ALLOCPDU])(&buf, &off,
								  &size));
    CHECK(off == 4 && size == 0);
    /* lsaps: source 0x10, destination 0x22 (0x2210) */
    ((void (*)(unsigned short, optr, unsigned short,
	       unsigned short, unsigned short *, unsigned short *))
     ufn[U_MKCONN])(0x2210, buf, off, size, &no, &ns);
    CHECK(no == 0 && ns == 4);
    p = PduBytes(buf, no);
    CHECK(p[0] == 0xa2 && p[1] == 0x10 && p[2] == 1 && p[3] == 0);
    ((void (*)(unsigned short)) hunlock)(OptrToHandle(buf));
    a.size = ns; a.offset = no; a.data = buf;
    CHECK(((unsigned char (*)(Args *)) ufn[U_PDUOP])(&a) == 1);
    CHECK(((unsigned short (*)(optr, unsigned short))
	   ufn[U_PDULSAPS])(buf, no) == 0x2210);
    ((void (*)(unsigned short, unsigned char, optr, unsigned short,
	       unsigned short, unsigned short *, unsigned short *))
     ufn[U_MKDISC])(0x2210, 5, buf, 4, 0, &no, &ns);
    CHECK(no == 0 && ns == 4);
    CHECK(((unsigned char (*)(Args *)) ufn[U_PDUOP])(&a) == 2);
    CHECK(((unsigned char (*)(Args *)) ufn[U_PDUPARAM])(&a) == 5);
    ((void (*)(unsigned short, optr, unsigned short,
	       unsigned short, unsigned short *, unsigned short *))
     ufn[U_MKCONF])(0x2210, buf, 4, 0, &no, &ns);
    CHECK(((unsigned char (*)(Args *)) ufn[U_PDUOP])(&a) == 0x81);
    CHECK(((unsigned char (*)(Args *)) ufn[U_PDUPARAM])(&a) == 0);
    /* a source LSAP-Sel with the top bit: cleared in a control PDU */
    ((void (*)(unsigned short, optr, unsigned short,
	       unsigned short, unsigned short *, unsigned short *))
     ufn[U_MKCONN])(0x22f0, buf, 4, 0, &no, &ns);
    p = PduBytes(buf, no);
    CHECK(p[0] == 0xa2 && p[1] == 0x70);
    ((void (*)(unsigned short)) hunlock)(OptrToHandle(buf));
    /* a data PDU: two bytes before the data, no control bit */
    {
	optr d =
	    ((optr (*)(unsigned short)) ufn[U_ALLOCHUGE])(10);
	unsigned char *q = (unsigned char *) LMemDeref(d);

	memset(q, 0xee, 10);
	((void (*)(unsigned short)) hunlock)(OptrToHandle(d));
	/* the buffer has space for the header: offset 6 of 10 bytes */
	((void (*)(unsigned short, optr, unsigned short,
		   unsigned short, unsigned short *, unsigned short *))
	 ufn[U_MKDATA])(0x2210, d, 6, 4, &no, &ns);
	CHECK(no == 4 && ns == 6);
	q = PduBytes(d, no);
	CHECK(q[0] == 0x22 && q[1] == 0x10 && q[2] == 0xee);
	((void (*)(unsigned short)) hunlock)(OptrToHandle(d));
	a.size = ns; a.offset = no; a.data = d;
	CHECK(((unsigned char (*)(Args *)) ufn[U_PDUOP])(&a) == 0xff);
	CHECK(((unsigned short (*)(optr, unsigned short))
	       ufn[U_PDULSAPS])(d, no) == 0x2210);
    }
}

static void Qos(void)
{
    QualityOfService q;
    const QualityOfService *r;
    IrlapConnectionParams cp;

    memset(&q, 0x5a, sizeof(q));
    ((void (*)(const QualityOfService *)) ufn[U_SETREQ])(&q);
    r = ((const QualityOfService *(*)(void)) ufn[U_GETREQ])();
    CHECK(!memcmp(r, &q, sizeof(q)));
    r = ((const QualityOfService *(*)(void)) ufn[U_GETQOS])();
    CHECK(r->QOS_devAddr == 0);
    memset(&cp, 0x33, sizeof(cp));
    ((void (*)(const IrlapConnectionParams *)) ufn[U_SETPARAMS])(&cp);
    r = ((const QualityOfService *(*)(void)) ufn[U_GETQOS])();
    CHECK(!memcmp(&r->QOS_param, &cp, sizeof(cp)) && r->QOS_devAddr == 0);
}
int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic, nu;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "IRLMPTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("SYSTEM/irlmp.geo", irlmp_geode, irlmp_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    IniObjects();
    lib = GeodeUseLibrary("irlmp.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("irlmp.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i < E_COUNT; i++) {
	fn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(fn[i] != 0);
    }
    FileSetStandardPath(SP_TOP);
    CHECK(OpenFile());
    IniCheck();
    Entries();
    VMClose(file, FALSE);
    for (i = U_INIT; i < U_LAST; i++) {
	ufn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(ufn[i] != 0);
    }
    FileSetStandardPath(SP_SYSTEM);
    nu = GeodeUseLibrary("netutils.geo", 0, 0, &e);
    CHECK(nu != 0);
    hlock = ProcGetLibraryEntry(nu, 6);
    hunlock = ProcGetLibraryEntry(nu, 7);
    FileSetStandardPath(SP_TOP);
    Endpoints();
    Sets();
    Pdus();
    Qos();
    ((void (*)(void)) ufn[U_EXIT])();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
