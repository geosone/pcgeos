/*
 * test_mbmessage.c -- the messages of the Mailbox library
 * (Library/Mailbox/Message, Port32/ABI.md 13gd): register a message in the
 * inbox and in the outbox (the body stored by the data driver dmbody, the
 * transport dmtrans asked about the format), the getters, the body (get,
 * done, steal), changing the body, the addresses, delete (the body deleted
 * by the driver, the transport told), the integrity check, reply.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mailboxInt.h"

extern const unsigned char dmbody_geode[], dmtrans_geode[];
extern const unsigned long dmbody_geode_size, dmtrans_geode_size;

static int fails;

/* the owner of the threads: the test is no geode */
GeodeHandle MainOwner(void)
{
    return GeodeGetProcessHandle();
}

#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260];

static void Path(char *dst, const char *rel)
{
    sprintf(dst, "%s/%s", top, rel);
}

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300];
    ghal_file *f;
    size_t done = 0;

    Path(path, rel);
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    ghal_fs_close(f);
}

static int Exists(const char *rel)
{
    char path[300];
    ghal_file *f;

    Path(path, rel);
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return 0;
    ghal_fs_close(f);
    return 1;
}

static void Remove(const char *rel)
{
    char path[300];

    Path(path, rel);
    remove(path);
}

typedef struct { int n; char texts[4][16]; } AddrState;

static Boolean AddrCb(MailboxInternalTransAddr *a, optr arr, optr msg,
		      void *data)
{
    AddrState *s = data;

    (void) arr; (void) msg;
    if (s->n < 4)
	strcpy(s->texts[s->n], (char *) MITA_OPAQUE(a) + a->MITA_opaqueLen);
    s->n++;
    return FALSE;
}

static MailboxRegisterMessageArgs Args(const char *body, const char *summary,
				       word transId, word dataFormat)
{
    MailboxRegisterMessageArgs a;

    memset(&a, 0, sizeof(a));
    a.MRA_bodyStorage.MS_id = 1;
    a.MRA_bodyStorage.MS_manuf = 4;
    a.MRA_bodyFormat.MDF_id = dataFormat;
    a.MRA_bodyFormat.MDF_manuf = 0;
    a.MRA_bodyRef = body;
    a.MRA_bodyRefLen = (word) strlen(body) + 1;
    a.MRA_transport.MT_id = transId;
    a.MRA_transport.MT_manuf = transId ? 4 : 0;
    a.MRA_summary = summary;
    memcpy(a.MRA_destApp.GT_chars, "TEST", 4);
    a.MRA_startBound = MAILBOX_NOW;
    a.MRA_endBound = MAILBOX_ETERNITY;
    return a;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    MailboxRegisterMessageArgs a;
    MailboxMessage in1, in2, out1, out2, out3, rep;
    MailboxTransAddr addrs[2];
    MailboxStorage st;
    MailboxDataFormat df;
    MailboxMessageFlags fl;
    MailboxTransport tr;
    GeodeToken tok;
    FileDateAndTime fdt;
    dword td;
    MemHandle mh;
    char buf[64];
    word size;
    AddrState as;
    MailboxChangeBodyFormatArgs cb;
    MailboxReplyToMessageArgs ra;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBMESSAGETOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MBDATA", NULL, 0);
    Put("SYSTEM/MBTRANS", NULL, 0);
    Put("SYSTEM/MBDATA/dmbody.geo", dmbody_geode, dmbody_geode_size);
    Put("SYSTEM/MBTRANS/dmtrans.geo", dmtrans_geode, dmtrans_geode_size);
    Put("PRIVDATA", NULL, 0);
    Remove("PRIVDATA/MAILBOX/Mbox Admin File");
    Remove("PRIVDATA/MAILBOX/Messages 0");
    Remove("PRIVDATA/dmbody.deleted");
    Remove("PRIVDATA/dmtrans.deleted");
    Remove("geos.ini");
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    AdminSemsInit();
    CHECK(!AdminInit());
    CHECK(AdminGetInbox() != 0 && AdminGetOutbox() != 0);

    /* a message to the inbox, with an address */
    a = Args("hello", "Subject A", 0, 1);
    addrs[0].MTA_transAddr = "ab";
    addrs[0].MTA_transAddrLen = 2;
    addrs[0].MTA_userTransAddr = "Alice";
    a.MRA_transAddrs = addrs;
    a.MRA_numTransAddrs = 1;
    a.MRA_transData = 0x12345678;
    CHECK(MailboxRegisterMessage(&a, &in1) == ME_SUCCESS && in1 != 0);
    CHECK(MessageCheckIfValid(in1));
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetInbox()) == 1);

    /* the getters */
    CHECK(MailboxGetStorageType(in1, &st) == ME_SUCCESS && st.MS_id == 1 &&
	  st.MS_manuf == 4);
    CHECK(MailboxGetBodyFormat(in1, &df) == ME_SUCCESS && df.MDF_id == 1);
    CHECK(MailboxGetMessageFlags(in1, &fl) == ME_SUCCESS && fl == 0);
    CHECK(MailboxGetDestApp(in1, &tok) == ME_SUCCESS &&
	  !memcmp(tok.GT_chars, "TEST", 4));
    CHECK(MailboxGetStartBound(in1, &fdt) == ME_SUCCESS &&
	  fdt == MAILBOX_NOW);
    CHECK(MailboxGetEndBound(in1, &fdt) == ME_SUCCESS &&
	  fdt == (FileDateAndTime) MAILBOX_ETERNITY);
    CHECK(MailboxGetTransData(in1, &td) == ME_SUCCESS && td == 0x12345678);
    CHECK(MailboxSetTransData(in1, 0x9abc) == ME_SUCCESS);
    CHECK(MailboxGetTransData(in1, &td) == ME_SUCCESS && td == 0x9abc);
    CHECK(MailboxGetTransport(in1, &tr) == ME_SUCCESS && tr.MT_id == 0 &&
	  tr.MT_manuf == 0);
    CHECK(MailboxGetSubjectBlock(in1, &mh) == ME_SUCCESS);
    CHECK(!strcmp(MemLock(mh), "Subject A"));
    MemUnlock(mh);
    MemFree(mh);
    CHECK(MailboxGetBodyMboxRefBlock(in1, &mh) == ME_SUCCESS);
    CHECK(!strcmp(MemLock(mh), "hello"));
    MemUnlock(mh);
    MemFree(mh);
    {
	MemHandle lm = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	ChunkHandle ch;

	CHECK(MailboxGetSubjectLMem(in1, lm, &ch) == ME_SUCCESS);
	CHECK(!strcmp(LMemDerefHandles(lm, ch), "Subject A"));
	MemFree(lm);
    }
    CHECK(MailboxGetMessageFlags(0x7f7f0001, &fl) == ME_INVALID_MESSAGE);

    /* the addresses */
    memset(&as, 0, sizeof(as));
    CHECK(!MessageAddrEnum(in1, AddrCb, &as) && as.n == 1 &&
	  !strcmp(as.texts[0], "Alice"));

    /* the body: get, done; too small a buffer */
    size = 64;
    memset(buf, 0, sizeof(buf));
    CHECK(MailboxGetBodyRef(in1, buf, &size) == ME_SUCCESS && size == 6 &&
	  !strcmp(buf, "hello"));
    MailboxDoneWithBody(in1, buf, size);
    size = 10;
    CHECK(MailboxGetBodyRef(in1, buf, &size) == ME_APP_REF_BUF_TOO_SMALL);
    CHECK(!MessageCheckBodyIntegrity(in1));

    /* steal: the message has no body afterwards */
    a = Args("stolen", "Subject B", 0, 1);
    CHECK(MailboxRegisterMessage(&a, &in2) == ME_SUCCESS);
    size = 64;
    CHECK(MailboxStealBody(in2, buf, &size) == ME_SUCCESS && size == 7 &&
	  !strcmp(buf, "stolen"));
    CHECK(MailboxGetBodyRef(in2, buf, &size) == ME_MESSAGE_BODY_INVALID);
    CHECK(MessageCheckBodyIntegrity(in2));	/* no body: invalid */

    /* an unknown storage; a body that is too long for the driver */
    a = Args("x", "S", 0, 1);
    a.MRA_bodyStorage.MS_id = 9;
    CHECK(MailboxRegisterMessage(&a, &rep) == ME_CANNOT_LOAD_DATA_DRIVER);
    {
	char longbody[100];

	memset(longbody, 'a', sizeof(longbody) - 1);
	longbody[sizeof(longbody) - 1] = 0;
	a = Args(longbody, "S", 0, 1);
	CHECK(MailboxRegisterMessage(&a, &rep) ==
	      ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY);
    }
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetInbox()) == 2);

    /* the outbox: the transport takes only format 2 */
    a = Args("out", "Subject C", 5, 3);
    CHECK(MailboxRegisterMessage(&a, &out1) == ME_UNSUPPORTED_BODY_FORMAT);
    a = Args("out", "Subject C", 5, 2);
    addrs[0].MTA_transAddr = "12";
    addrs[0].MTA_transAddrLen = 2;
    addrs[0].MTA_userTransAddr = "Bob";
    addrs[1].MTA_transAddr = "34";
    addrs[1].MTA_transAddrLen = 2;
    addrs[1].MTA_userTransAddr = NULL;
    a.MRA_transAddrs = addrs;
    a.MRA_numTransAddrs = 2;
    a.MRA_flags = MMF_DELETE_BODY_AFTER_TRANSMISSION;
    a.MRA_transData = 77;
    CHECK(MailboxRegisterMessage(&a, &out1) == ME_SUCCESS);
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 1);
    CHECK(MailboxGetTransport(out1, &tr) == ME_SUCCESS && tr.MT_id == 5 &&
	  tr.MT_manuf == 4);
    memset(&as, 0, sizeof(as));
    CHECK(!MessageAddrEnum(out1, AddrCb, &as) && as.n == 2 &&
	  !strcmp(as.texts[0], "Bob") && !strcmp(as.texts[1], ""));
    /* a message to a transport without addresses is refused */
    a = Args("out", "S", 5, 2);
    CHECK(MailboxRegisterMessage(&a, &out2) == ME_ADDRESS_INVALID);
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 1);

    /* change the body, reformat */
    cb.MCBFA_bodyStorage = st;
    cb.MCBFA_bodyFormat.MDF_id = 2;
    cb.MCBFA_bodyFormat.MDF_manuf = 0;
    cb.MCBFA_bodyRef = "newbody";
    cb.MCBFA_bodyRefLen = 8;
    cb.MCBFA_newBodyFlags = 0;
    CHECK(MailboxChangeBodyFormat(in1, &cb) == ME_SUCCESS);
    size = 64;
    CHECK(MailboxGetBodyRef(in1, buf, &size) == ME_SUCCESS &&
	  !strcmp(buf, "newbody"));
    MailboxDoneWithBody(in1, buf, size);
    df.MDF_id = 7;
    df.MDF_manuf = 0;
    CHECK(MailboxBodyReformatted(in1, df, MMF_SEND_WITHOUT_QUERY) ==
	  ME_SUCCESS);
    CHECK(MailboxGetBodyFormat(in1, &df) == ME_SUCCESS && df.MDF_id == 7);
    CHECK(MailboxGetMessageFlags(in1, &fl) == ME_SUCCESS &&
	  fl == MMF_SEND_WITHOUT_QUERY);

    /* the integrity of the body */
    a = Args("Xbad", "Subject D", 0, 1);
    CHECK(MailboxRegisterMessage(&a, &out3) == ME_SUCCESS);
    CHECK(MessageCheckBodyIntegrity(out3));
    MailboxDeleteMessage(out3);
    CHECK(!MessageCheckIfValid(out3));

    /* a reply goes to the transport in the transData of the message */
    memset(&ra, 0, sizeof(ra));
    ra.MRTMA_message = in1;
    ra.MRTMA_bodyStorage = st;
    ra.MRTMA_bodyFormat.MDF_id = 2;
    ra.MRTMA_bodyRef = "reply";
    ra.MRTMA_bodyRefLen = 6;
    ra.MRTMA_summary = "Re: Subject A";
    ra.MRTMA_endBound = MAILBOX_ETERNITY;
    MailboxSetTransData(in1, 0x00040005);
    CHECK(MailboxReplyToMessage(&ra, &rep) == ME_SUCCESS);
    CHECK(MailboxGetTransport(rep, &tr) == ME_SUCCESS && tr.MT_id == 5 &&
	  tr.MT_manuf == 4);
    memset(&as, 0, sizeof(as));
    CHECK(!MessageAddrEnum(rep, AddrCb, &as) && as.n == 1 &&
	  !strcmp(as.texts[0], "Alice"));

    /* delete: inbox message leaves the inbox */
    CHECK(!Exists("PRIVDATA/dmbody.deleted"));
    CHECK(!Exists("PRIVDATA/dmtrans.deleted"));
    MailboxDeleteMessage(in1);
    CHECK(!MessageCheckIfValid(in1));
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetInbox()) == 1);
    CHECK(!Exists("PRIVDATA/dmbody.deleted"));	/* its flags: keep the body */
    /* an outbox message whose body goes with it, the transport is told */
    MailboxDeleteMessage(out1);
    CHECK(!MessageCheckIfValid(out1));
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 1);
    CHECK(Exists("PRIVDATA/dmbody.deleted"));
    CHECK(Exists("PRIVDATA/dmtrans.deleted"));
    MailboxDeleteMessage(rep);
    MailboxDeleteMessage(in2);

    AdminExit();
    AdminSemsFree();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
