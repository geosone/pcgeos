/* iftpkg.h -- the install document of the installer tests (iftest.goc,
 * ictest.goc): made byte by byte at the DOS16 offsets */
/* ----- the layout of the install document at the DOS16 offsets ---------- */

/* the map block (ICMapBlock, 822 bytes) */
#define MB_SIZE		822
#define MB_MAINARRAY	2
#define MB_PROGRAMNAME	4
#define MB_COPYRIGHT	134
#define MB_DESCRIPTION	264
#define MB_APPFLAGS	778
#define MB_RBASICFLAGS	814
#define MB_DOCFLAGS	816
/* an entry (InstallEntry, 309 bytes), IOT_FILE (FileMainParams) */
#define E_SIZE		309
#define E_DOSNAME	0
#define E_MAGIC		16
#define E_FDAT		18
#define E_GEOSNAME	36
#define E_PATH		72
#define E_DH		270
#define E_PROTOCOL	272
#define E_RELEASE	276
#define E_FILETYPE	284
#define E_FILESIZE	286
#define E_APPTOKEN	290
#define E_CREATORTOKEN	296
#define E_DATA		302
#define E_FILEATTRS	304
#define E_INSTFLAGS	305
#define E_TYPE		307
/* the GeosFileHeader (DOS16, Include/Internal/fileStr.def), 256 bytes */
#define H_SIZE		256
#define H_SIGNATURE	0
#define H_LONGNAME	4
#define H_TYPE		40
#define H_FLAGS		42
#define H_RELEASE	44
#define H_PROTOCOL	52
#define H_TOKEN		56
#define H_CREATOR	62
#define H_USERNOTES	68
#define H_NOTICE	168
#define H_CREATED	200
#define H_PASSWORD	204

/* the structures of the installer are those of DOS16 */
_Static_assert(sizeof(ICMapBlock) == MB_SIZE, "map block size");
_Static_assert(offsetof(ICMapBlock, mainArray) == MB_MAINARRAY, "mainArray");
_Static_assert(offsetof(ICMapBlock, programName) == MB_PROGRAMNAME, "name");
_Static_assert(offsetof(ICMapBlock, copyright) == MB_COPYRIGHT, "copyright");
_Static_assert(offsetof(ICMapBlock, beschreibung) == MB_DESCRIPTION, "text");
_Static_assert(offsetof(ICMapBlock, appInstDefaultFlags) == MB_APPFLAGS,
	       "app flags");
_Static_assert(offsetof(ICMapBlock, rbasicInstDefaultFlags) == MB_RBASICFLAGS,
	       "rbasic flags");
_Static_assert(offsetof(ICMapBlock, docInstDefaultFlags) == MB_DOCFLAGS,
	       "doc flags");
_Static_assert(sizeof(InstallEntry) == E_SIZE, "entry size");
_Static_assert(offsetof(InstallEntry, instFlags) == E_INSTFLAGS, "flags");
_Static_assert(offsetof(InstallEntry, type) == E_TYPE, "type");
_Static_assert(offsetof(FileMainParams, extendedMagic) == E_MAGIC, "magic");
_Static_assert(offsetof(FileMainParams, fdat) == E_FDAT, "fdat");
_Static_assert(offsetof(FileMainParams, geosName) == E_GEOSNAME, "geosName");
_Static_assert(offsetof(FileMainParams, path) == E_PATH, "path");
_Static_assert(offsetof(FileMainParams, dh) == E_DH, "dh");
_Static_assert(offsetof(FileMainParams, protocol) == E_PROTOCOL, "protocol");
_Static_assert(offsetof(FileMainParams, release) == E_RELEASE, "release");
_Static_assert(offsetof(FileMainParams, fileType) == E_FILETYPE, "fileType");
_Static_assert(offsetof(FileMainParams, fileSize) == E_FILESIZE, "fileSize");
_Static_assert(offsetof(FileMainParams, appToken) == E_APPTOKEN, "appToken");
_Static_assert(offsetof(FileMainParams, creatorToken) == E_CREATORTOKEN,
	       "creatorToken");
_Static_assert(offsetof(FileMainParams, data) == E_DATA, "data");
_Static_assert(offsetof(FileMainParams, fileAttrs) == E_FILEATTRS, "attrs");

static void P16(byte *b, unsigned o, word v)
{
    b[o] = (byte) v;
    b[o + 1] = (byte) (v >> 8);
}

static void P32(byte *b, unsigned o, dword v)
{
    P16(b, o, (word) v);
    P16(b, o + 2, (word) (v >> 16));
}

static void PStr(byte *b, unsigned o, const char *s)
{
    strcpy((char *) b + o, s);
}

/* a GeodeToken: four characters and the manufacturer */
static void PTok(byte *b, unsigned o, const char *chars, word manuf)
{
    memcpy(b + o, chars, 4);
    P16(b, o + 4, manuf);
}

/* ----- the files the document installs ---------------------------------- */

#define DOS_FILE	"HELLO.TXT"
#define DOS_SIZE	1000
#define GEOS_NAME	"Install Test Data"
#define GEOS_DOSNAME	"INSTDATA.000"	/* (as DOS16 GEOS names its files) */
#define GEOS_SIZE	700
#define GEOS_NOTES	"made by the installer test"
#define TARGET_DIR	"INSTTEST"
#define MANUF		16480

/* the data of a file by its seed */
static byte DataByte(unsigned seed, unsigned i)
{
    return (byte) (i * 7 + seed);
}

/* HugeArray of 512-byte elements: head bytes, then size bytes of data of
 * the seed (the last element zero-padded); returns the array */
static VMBlockHandle MakeData(VMFileHandle vm, const byte *head,
			      unsigned headSize, unsigned seed, unsigned size)
{
    VMBlockHandle arr = HugeArrayCreate(vm, 512, 0);
    byte elem[512];
    unsigned total = headSize + size, pos = 0, i;

    while (pos < total) {
	memset(elem, 0, sizeof(elem));
	for (i = 0; i < 512 && pos + i < total; i++) {
	    unsigned at = pos + i;

	    elem[i] = at < headSize ? head[at] : DataByte(seed, at - headSize);
	}
	HugeArrayAppend(vm, arr, 1, elem);
	pos += 512;
    }
    return arr;
}

/* the install document INSTPKG.INS in the DOCUMENT directory */
static Boolean MakePackage(void)
{
    VMFileHandle vm;
    VMBlockHandle map, main, data;
    MemHandle mh;
    byte *m, e[E_SIZE], head[H_SIZE];
    GeodeToken tok;

    FilePushDir();
    FileSetStandardPath(SP_DOCUMENT);
    vm = VMOpen("INSTPKG.INS", 0, VMO_CREATE_TRUNCATE, 0);
    if (!vm) {
	FilePopDir();
	return FALSE;
    }
    /* the tokens and the protocol the installer's document control wants */
    memcpy(tok.GT_chars, "InsD", 4);
    tok.GT_manufID = MANUF;
    FileSetHandleExtAttributes(vm, FEA_TOKEN, &tok, sizeof(tok));
    memcpy(tok.GT_chars, "IstF", 4);
    FileSetHandleExtAttributes(vm, FEA_CREATOR, &tok, sizeof(tok));
    {
	byte pn[4];

	P16(pn, 0, DOCUMENT_PROTOCOL_MAJOR);
	P16(pn, 2, DOCUMENT_PROTOCOL_MINOR);
	FileSetHandleExtAttributes(vm, FEA_PROTOCOL, pn, sizeof(pn));
    }

    main = HugeArrayCreate(vm, E_SIZE, 0);
    map = VMAlloc(vm, MB_SIZE, 0);
    VMSetMapBlock(vm, map);
    m = VMLock(vm, map, &mh);
    memset(m, 0, MB_SIZE);
    P16(m, MB_MAINARRAY, main);
    PStr(m, MB_PROGRAMNAME, "Installer Test");
    PStr(m, MB_COPYRIGHT, "(c) the test");
    PStr(m, MB_DESCRIPTION, "Two files for the installer test.");
    P16(m, MB_APPFLAGS, APP_INST_DEFAULT_FLAGS);
    P16(m, MB_DOCFLAGS, DOC_INST_DEFAULT_FLAGS);
    P16(m, MB_RBASICFLAGS, RBASIC_INST_DEFAULT_FLAGS);
    VMDirty(mh);
    VMUnlock(mh);

    /* 1. a DOS file */
    memset(e, 0, sizeof(e));
    PStr(e, E_DOSNAME, DOS_FILE);
    P16(e, E_MAGIC, EXTENDED_MAGIC);
    P32(e, E_FDAT, 0x2a21a000);		/* some date and time */
    PStr(e, E_GEOSNAME, DOS_FILE);
    PStr(e, E_PATH, TARGET_DIR);
    P16(e, E_DH, SP_DOCUMENT);
    P16(e, E_FILETYPE, GFT_NOT_GEOS_FILE);
    P32(e, E_FILESIZE, DOS_SIZE);
    data = MakeData(vm, NULL, 0, 3, DOS_SIZE);
    P16(e, E_DATA, data);
    P16(e, E_INSTFLAGS, DOC_INST_DEFAULT_FLAGS | INST_IGNORE_P_AND_R);
    P16(e, E_TYPE, IOT_FILE);
    HugeArrayAppend(vm, main, 1, e);

    /* 2. a GEOS data file: its header, then its data */
    memset(head, 0, sizeof(head));
    head[H_SIGNATURE] = 'G' | 0x80;
    head[H_SIGNATURE + 1] = 'E';
    head[H_SIGNATURE + 2] = 'A' | 0x80;
    head[H_SIGNATURE + 3] = 'S';
    PStr(head, H_LONGNAME, GEOS_NAME);
    P16(head, H_TYPE, GFT_DATA);
    P16(head, H_FLAGS, 0);
    P16(head, H_RELEASE, 3);
    P16(head, H_RELEASE + 2, 4);
    P16(head, H_RELEASE + 4, 5);
    P16(head, H_RELEASE + 6, 6);
    P16(head, H_PROTOCOL, 7);
    P16(head, H_PROTOCOL + 2, 8);
    PTok(head, H_TOKEN, "ITst", MANUF);
    PTok(head, H_CREATOR, "ITcr", MANUF);
    PStr(head, H_USERNOTES, GEOS_NOTES);
    P32(head, H_CREATED, 0x2a21a000);
    memset(e, 0, sizeof(e));
    PStr(e, E_DOSNAME, GEOS_DOSNAME);
    P16(e, E_MAGIC, EXTENDED_MAGIC);
    P32(e, E_FDAT, 0x2a21a000);
    PStr(e, E_GEOSNAME, GEOS_NAME);
    PStr(e, E_PATH, TARGET_DIR);
    P16(e, E_DH, SP_DOCUMENT);
    P16(e, E_PROTOCOL, 7);
    P16(e, E_PROTOCOL + 2, 8);
    P16(e, E_RELEASE, 3);
    P16(e, E_RELEASE + 2, 4);
    P16(e, E_RELEASE + 4, 5);
    P16(e, E_RELEASE + 6, 6);
    P16(e, E_FILETYPE, GFT_DATA);
    P32(e, E_FILESIZE, H_SIZE + GEOS_SIZE);
    PTok(e, E_APPTOKEN, "ITst", MANUF);
    PTok(e, E_CREATORTOKEN, "ITcr", MANUF);
    data = MakeData(vm, head, H_SIZE, 9, GEOS_SIZE);
    P16(e, E_DATA, data);
    P16(e, E_INSTFLAGS, DOC_INST_DEFAULT_FLAGS);
    P16(e, E_TYPE, IOT_FILE);
    HugeArrayAppend(vm, main, 1, e);

    VMUpdate(vm);
    VMClose(vm, FALSE);
    FilePopDir();
    return TRUE;
}

