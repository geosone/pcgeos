/*
 * test_inetmsg.c -- the Internet message library (Library/Breadbox/INetMsg,
 * inetmsg.geo as a library of its entries, the order of inetmsg32.gp).  The
 * library has no connections of its own (the mail and news programs bring
 * the lines in and out), so there is no server: the attachment encoder (AEL)
 * makes MIME base64, quoted-printable and uuencode messages from data the
 * test passes, and the automatic decoder (ADL) is given the lines of
 * messages line by line and has to find the encoding, the file name and the
 * boundaries and decode the data back.  The original sources had faults the
 * test covers (Port32/ABI.md 13dq): the variables of the decoder could not
 * be read, quoted-printable was neither found nor decoded, the base64 and
 * quoted-printable encoders mishandled bytes above 127 and longer data.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char inetmsg_geode[], extui_geode[], ansic_geode[],
    math_geode[], ui_geode[];
extern const unsigned long inetmsg_geode_size, extui_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size;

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

typedef unsigned short word;
typedef unsigned char byte;
typedef unsigned int Handle32;

/* ----- AEL (CInclude/INetMsg/AEL.goh) ----- */

#define AEL_ITEM_NAME_LENGTH 40
#define AEL_MAX_ITEMS 20
#define AEL_FILE_PATH_LENGTH 200
#define AEL_ADB_SIZE 6000
#define AEL_AAI_MIME_PARAM_LENGTH 40

enum { AEL_CONTENT_BINARY, AEL_CONTENT_GIF, AEL_CONTENT_JPG,
       AEL_CONTENT_TEXT_PLAIN };
enum { AEL_ENCODING_NONE, AEL_ENCODING_BASE64, AEL_ENCODING_UU,
       AEL_ENCODING_QP };
enum { AEL_WRAPPER_NONE, AEL_WRAPPER_MIME, AEL_WRAPPER_SPLIT };

typedef struct {
    char	AAI_name[AEL_ITEM_NAME_LENGTH];
    char	AAI_path[AEL_FILE_PATH_LENGTH];
    short	AAI_isFile;
    word	AAI_type;
    word	AAI_encoding;
    char	AAI_mimeBoundary[AEL_AAI_MIME_PARAM_LENGTH];
    char	AAI_mimeID[AEL_AAI_MIME_PARAM_LENGTH];
    word	AAI_mimeSplitParts;
    word	AAI_mimeSplitPartSize;
    word	AAI_wrapper;
} AItem;

typedef struct {
    word	AAP_wrapper;
    word	AAP_numItems;
    AItem	AAP_items[AEL_MAX_ITEMS];
    char	AAP_mimeBoundary[AEL_AAI_MIME_PARAM_LENGTH];
} AParams;

typedef struct {
    Handle32	ADB_next;
    word	ADB_errorStatus;
    word	ADB_numLines;
    char	ADB_lines[AEL_ADB_SIZE];
    word	ADB_numBytes;
} ABlock;

/* ----- ADL (CInclude/INetMsg/ADL.goh) ----- */

#define AD_MAX_MESSAGE_LEVEL 20
enum { ADV_FILENAME = 0, ADV_BOUNDARY = AD_MAX_MESSAGE_LEVEL };
enum { ADSF_NEW = 1, ADSF_LINE_CONT = 2, ADSF_MIME = 4, ADSF_LEVEL_END = 8 };
enum { ADPLF_DECODE = 1 };
enum { ADEN_NONE, ADEN_PLAIN, ADEN_BASE64, ADEN_UU, ADEN_QP };

typedef struct {
    word	ADLS_flags;
    byte	ADLS_encoding;
} ALevel;

typedef struct {
    ALevel	ADS_level;
    word	ADS_flags;
    word	ADS_length;
    byte	ADS_lev;
} AState;

/* the entries, in the order of inetmsg32.gp */
enum { E_ADCREATE, E_ADPUTLINE, E_ADGETVAR, E_ADDESTROY, E_COMPOSER,
       E_AELPROCESS, E_AELCREATE, E_AELDESTROY, E_AELRECYCLE, E_COUNT };
static void *fn[E_COUNT];

static Handle32 AelCreate(AParams *p)
{ return ((Handle32 (*)(AParams *)) fn[E_AELCREATE])(p); }
static Handle32 AelProcess(Handle32 s, const char *d, word len, int eoi, int eop)
{ return ((Handle32 (*)(Handle32, const char *, word, short, short)) fn[E_AELPROCESS])(s, d, len, eoi, eop); }
static void AelDestroy(Handle32 s)
{ ((void (*)(Handle32)) fn[E_AELDESTROY])(s); }
static void AelRecycle(Handle32 s, Handle32 b)
{ ((void (*)(Handle32, Handle32)) fn[E_AELRECYCLE])(s, b); }

/* ADError is an enum: an int on the host */
static Handle32 AdCreate(unsigned *err)
{ return ((Handle32 (*)(unsigned *)) fn[E_ADCREATE])(err); }
static unsigned AdPutLine(Handle32 h, const char *in, byte *out, AState *st, word fl)
{ return ((unsigned (*)(Handle32, const char *, byte *, AState *, word)) fn[E_ADPUTLINE])(h, in, out, st, fl); }
static Handle32 AdGetVar(Handle32 h, byte var, unsigned *err)
{ return ((Handle32 (*)(Handle32, byte, unsigned *)) fn[E_ADGETVAR])(h, var, err); }
static unsigned AdDestroy(Handle32 h)
{ return ((unsigned (*)(Handle32)) fn[E_ADDESTROY])(h); }

/* a line of a message to the decoder; the decoded bytes are appended to out */
static byte dec[4000];
static int decLen, newCount, levelEnds;
static AState lastState;

static unsigned Line(Handle32 h, const char *l)
{
    byte buf[1100];
    unsigned e;

    memset(&lastState, 0, sizeof(lastState));
    e = AdPutLine(h, l, buf, &lastState, ADPLF_DECODE);
    if (lastState.ADS_flags & ADSF_NEW)
	newCount++;
    if (lastState.ADS_flags & ADSF_LEVEL_END)
	levelEnds++;
    if (lastState.ADS_length && decLen + lastState.ADS_length < (int) sizeof(dec)) {
	memcpy(dec + decLen, buf, lastState.ADS_length);
	decLen += lastState.ADS_length;
    }
    return e;
}

static char *Var(Handle32 h, byte v, char *out)
{
    unsigned err = 0;
    Handle32 blk = AdGetVar(h, v, &err);

    if (!blk) {
	out[0] = 0;
	return NULL;
    }
    strcpy(out, MemLock(blk));
    MemUnlock(blk);
    MemFree(blk);
    return out;
}

/* feed the lines of a message (NULL ends the list); returns the first error */
static unsigned Feed(Handle32 h, const char *const *lines)
{
    unsigned e = 0, r;

    decLen = newCount = levelEnds = 0;
    for (; *lines; lines++) {
	r = Line(h, *lines);
	if (r && !e)
	    e = r;
    }
    return e;
}

static void Decoder(void)
{
    static const char *const b64msg[] = {
	"MIME-Version: 1.0",
	"Content-Type: text/plain; name=\"a.txt\"",
	"Content-Transfer-Encoding: base64",
	"",
	"SGVsbG8sIEdFT1Mgd29ybGQh",
	NULL
    };
    static const char *const qpmsg[] = {
	"MIME-Version: 1.0",
	"Content-Type: text/plain; charset=\"iso-8859-1\"",
	"Content-Transfer-Encoding: quoted-printable",
	"",
	"a=3Db=20c=E4 soft=",
	"break",
	NULL
    };
    static const char *const uuhead[] = {
	"Subject: x",
	"",
	"begin 644 hello.txt",
	"22&5L;&\\L($=%3U,@=V]R;&0A",
	NULL
    };
    static const char *const uuend[] = { "end", NULL };
    static const char *const multimsg[] = {
	"MIME-Version: 1.0",
	"Content-Type: multipart/mixed; boundary=\"outer\"",
	"",
	"--outer",
	"Content-Type: text/plain",
	"Content-Transfer-Encoding: 7bit",
	"",
	"plain text",
	"--outer",
	"Content-Type: application/octet-stream; name=\"b.bin\"",
	"Content-Transfer-Encoding: base64",
	"",
	"AAECAw==",
	"--outer--",
	NULL
    };
    unsigned err = 0;
    Handle32 h;
    char v[200];
    static char long1[1101];

    /* base64 with the name of the part */
    h = AdCreate(&err);
    CHECK(h != 0 && err == 0);
    CHECK(Feed(h, b64msg) == 0);
    CHECK(decLen == 18 && memcmp(dec, "Hello, GEOS world!", 18) == 0);
    CHECK(newCount == 1 && lastState.ADS_level.ADLS_encoding == ADEN_BASE64);
    CHECK(Var(h, ADV_FILENAME, v) && strcmp(v, "a.txt") == 0);
    CHECK(AdDestroy(h) == 0);

    /* quoted-printable with a soft line break */
    h = AdCreate(&err);
    CHECK(Feed(h, qpmsg) == 0);
    CHECK(decLen == 17 && memcmp(dec, "a=b c\xe4 softbreak\n", 17) == 0);
    CHECK(AdDestroy(h) == 0);

    /* uuencode: the file name while the data goes, the end of the level */
    h = AdCreate(&err);
    CHECK(Feed(h, uuhead) == 0);
    CHECK(decLen == 18 && memcmp(dec, "Hello, GEOS world!", 18) == 0);
    CHECK(lastState.ADS_level.ADLS_encoding == ADEN_UU && lastState.ADS_lev == 1);
    CHECK(Var(h, ADV_FILENAME + 1, v) && strstr(v, "hello.txt"));
    CHECK(Feed(h, uuend) == 0);
    CHECK(levelEnds == 1 && decLen == 0);
    CHECK(Var(h, ADV_FILENAME + 1, v) == NULL);
    CHECK(AdDestroy(h) == 0);

    /* multipart: the boundary, the parts, the end */
    h = AdCreate(&err);
    CHECK(Feed(h, multimsg) == 0);
    CHECK(decLen == 15 && memcmp(dec, "plain text\r", 11) == 0 &&
	  dec[11] == 0 && dec[12] == 1 && dec[13] == 2 && dec[14] == 3);
    CHECK(levelEnds == 3);
    CHECK(Var(h, ADV_FILENAME, v) && strcmp(v, "b.bin") == 0);
    CHECK(Var(h, ADV_BOUNDARY, v) && strcmp(v, "outer") == 0);
    CHECK(AdDestroy(h) == 0);

    /* a line that is too long */
    memset(long1, 'x', 1100);
    long1[1100] = 0;
    h = AdCreate(&err);
    err = Line(h, long1);
    CHECK(err == 1);
    CHECK(AdDestroy(h) == 0);
}

/* ----- the encoder ----- */

static void Item(AParams *p, const char *name, int enc, int wrap)
{
    memset(p, 0, sizeof(*p));
    p->AAP_wrapper = wrap;
    p->AAP_numItems = 1;
    strcpy(p->AAP_items[0].AAI_name, name);
    p->AAP_items[0].AAI_type = AEL_CONTENT_BINARY;
    p->AAP_items[0].AAI_encoding = enc;
    p->AAP_items[0].AAI_wrapper = wrap;
    strcpy(p->AAP_items[0].AAI_mimeBoundary, "item-boundary");
}

/* the lines of the blocks of the message made from one piece of data */
static char msg[16000];
static int msgLines;
static const char *line[200];

static void Encode(AParams *p, const char *data, word len)
{
    Handle32 s, blk;
    ABlock *b;
    char *w = msg;
    int i;

    msgLines = 0;
    s = AelCreate(p);
    CHECK(s != 0);
    if (!s)
	return;
    blk = AelProcess(s, data, len, 1, 0);
    CHECK(blk != 0);
    if (blk) {
	b = MemLock(blk);
	CHECK(b->ADB_errorStatus == 0 && b->ADB_next == 0);
	{
	    const char *l = b->ADB_lines;

	    for (i = 0; i < b->ADB_numLines && msgLines < 199; i++) {
		size_t n = strlen(l) + 1;

		memcpy(w, l, n);
		line[msgLines++] = w;
		w += n;
		l += n;
	    }
	}
	MemUnlock(blk);
	AelRecycle(s, blk);
    }
    line[msgLines] = NULL;
    AelDestroy(s);
}

static int HasLine(const char *prefix)
{
    int i;

    for (i = 0; i < msgLines; i++)
	if (strncmp(line[i], prefix, strlen(prefix)) == 0)
	    return 1;
    return 0;
}

/* the lines of data in the message (no header, no boundary, no blank) */
static const char *dataLines[200];

static void DataLines(void)
{
    int i, n = 0;

    for (i = 0; i < msgLines; i++) {
	const char *l = line[i];

	if (!*l || l[0] == '\t' || strncmp(l, "--", 2) == 0 ||
	    strncmp(l, "Content-", 8) == 0 || strncmp(l, "begin ", 6) == 0 ||
	    strcmp(l, "end") == 0)
	    continue;
	dataLines[n++] = l;
    }
    dataLines[n] = NULL;
}

/* the data lines through the decoder after the header lines given */
static void Back(const char *encoding)
{
    char enc[100];
    const char *all[220];
    Handle32 h;
    unsigned err;
    int i, n = 0;

    sprintf(enc, "Content-Transfer-Encoding: %s", encoding);
    all[n++] = "MIME-Version: 1.0";
    all[n++] = enc;
    all[n++] = "";
    for (i = 0; dataLines[i]; i++)
	all[n++] = dataLines[i];
    all[n] = NULL;
    h = AdCreate(&err);
    CHECK(Feed(h, all) == 0);
    AdDestroy(h);
}

static void Encoder(void)
{
    static AParams p;
    static char bin[130];
    static const char text[] = "Hello, GEOS world! a=b, \xe4\xf6\xfc\n";
    int i;

    for (i = 0; i < (int) sizeof(bin); i++)
	bin[i] = (char) (i * 5 + 0x7e);

    /* base64: the lines of 54 bytes, bytes above 127, the end of the data */
    Item(&p, "bin.dat", AEL_ENCODING_BASE64, AEL_WRAPPER_MIME);
    Encode(&p, bin, sizeof(bin));
    CHECK(HasLine("Content-Transfer-Encoding: base64"));
    DataLines();
    for (i = 0; dataLines[i]; i++)
	;
    CHECK(i == 3 && strlen(dataLines[0]) == 72 && strlen(dataLines[1]) == 72);
    Back("base64");
    CHECK(decLen == (int) sizeof(bin) && memcmp(dec, bin, sizeof(bin)) == 0);

    /* the short data: all the padding cases */
    for (i = 1; i <= 4; i++) {
	Encode(&p, bin, (word) i);
	DataLines();
	Back("base64");
	CHECK(decLen == i && memcmp(dec, bin, i) == 0);
    }

    /* uuencode */
    Item(&p, "bin.dat", AEL_ENCODING_UU, AEL_WRAPPER_NONE);
    Encode(&p, bin, 45);
    CHECK(HasLine("begin 666 bin.dat") && HasLine("end"));
    DataLines();
    {
	const char *all[220];
	Handle32 h;
	unsigned err;
	int n = 0;

	all[n++] = "";
	for (i = 0; i < msgLines; i++)
	    all[n++] = line[i];
	all[n] = NULL;
	h = AdCreate(&err);
	CHECK(Feed(h, all) == 0);
	CHECK(decLen == 45 && memcmp(dec, bin, 45) == 0);
	AdDestroy(h);
    }

    /* quoted-printable: the bytes above 127 as =XX */
    Item(&p, "text.txt", AEL_ENCODING_QP, AEL_WRAPPER_MIME);
    Encode(&p, text, (word) strlen(text));
    CHECK(HasLine("Content-Transfer-Encoding: quoted-printable"));
    DataLines();
    CHECK(dataLines[0] && strstr(dataLines[0], "=E4=F6=FC") &&
	  strstr(dataLines[0], "a=3Db"));
    Back("quoted-printable");
    /* the new line comes back as CR LF, the decoder adds one LF to the line */
    CHECK(decLen == 30 && memcmp(dec, text, 27) == 0 &&
	  memcmp(dec + 27, "\r\n\n", 3) == 0);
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
    strcat(top, "INETMTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/inetmsg.geo", inetmsg_geode, inetmsg_geode_size);
    Put("SYSTEM/extui.geo", extui_geode, extui_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    lib = GeodeUseLibrary("inetmsg.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("inetmsg.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i < E_COUNT; i++) {
	fn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(fn[i] != 0);
    }
    FileSetStandardPath(SP_TOP);
    Decoder();
    Encoder();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
