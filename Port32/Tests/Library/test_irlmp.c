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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char irlmp_geode[], ansic_geode[], math_geode[],
    ui_geode[];
extern const unsigned long irlmp_geode_size, ansic_geode_size,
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
    const unsigned long v = 0x0a0b0c0dUL;
    unsigned int ival = 0x0a0b0c0d;

    (void) v;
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

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic;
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
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
