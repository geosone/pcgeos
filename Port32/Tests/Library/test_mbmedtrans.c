/*
 * test_mbmedtrans.c -- the transport map of the Mailbox library (Library/
 * Mailbox/Media/mediaTransport.c, Port32/ABI.md 13gk): which transports (and
 * options) work with a medium, asked of the transport driver dmtrans (option
 * 0 uses the medium 7, option 1 the medium 8), the verb, the abbreviation
 * and the significant address bytes, what the application object is told,
 * the formats a transport takes, the map as it is after the admin file is
 * opened again.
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

/* what goes to the application object */
static struct { word msg; dword cx, dx, bp; word flags; } appMsgs[256];
static int appCount;

dword MailboxAppMessage(word message, dword cx, dword dx, dword bp, word flags)
{
    if (appCount < 256) {
	appMsgs[appCount].msg = message;
	appMsgs[appCount].cx = cx;
	appMsgs[appCount].dx = dx;
	appMsgs[appCount].bp = bp;
	appMsgs[appCount].flags = flags;
	appCount++;
    }
    switch (message) {
    case MAM_DISPLAY_OUTBOX_PANEL:
	if (dx)
	    MemFree(dx);
	if (cx == MDPT_BY_TRANSPORT && bp)
	    MemFree(bp);
	break;
    case MAM_OUTBOX_CONFIRMATION:
    case MAM_OUTBOX_SENDABLE_CONFIRMATION:
    case MAM_NOTIFY_UNSENDABLE:
	DBQFree(MailboxGetAdminFile(), (cx << 16) | dx);
	break;
    }
    return 0;
}

static int CountApp(word msg)
{
    int i, n = 0;

    for (i = 0; i < appCount; i++)
	if (appMsgs[i].msg == msg)
	    n++;
    return n;
}

static int FindApp(word msg, int nth)
{
    int i;

    for (i = 0; i < appCount; i++)
	if (appMsgs[i].msg == msg && !nth--)
	    return i;
    return -1;
}

GeodeHandle MainOwner(void)
{
    return GeodeGetProcessHandle();
}

void MainProgressBoxRemove(optr progress)
{
    (void) progress;
}

void MainProgressBoxSetup(optr box, ThreadHandle thread, word gen)
{
    (void) box; (void) thread; (void) gen;
}

void MainTellApp(Boolean haveClients)
{
    (void) haveClients;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    MediumType m7, m8, m9;
    MailboxTransport tr;
    MailboxTransport list[4];
    word options[4], n, caps;
    MediaTransportPair pairs[4];
    MailboxDataFormat formats[3];
    char *text;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBMEDTRANSTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MBDATA", NULL, 0);
    Put("SYSTEM/MBTRANS", NULL, 0);
    Put("SYSTEM/MBDATA/dmbody.geo", dmbody_geode, dmbody_geode_size);
    Put("SYSTEM/MBTRANS/dmtrans.geo", dmtrans_geode, dmtrans_geode_size);
    Put("PRIVDATA", NULL, 0);
    Remove("PRIVDATA/MAILBOX/Mbox Admin File");
    Remove("PRIVDATA/MAILBOX/Messages 0");
    Remove("geos.ini");
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    AdminSemsInit();
    MainThreadsInit();
    CHECK(!AdminInit());
    memset(&tr, 0, sizeof(tr));
    tr.MT_id = 5;
    tr.MT_manuf = 4;
    m7.MET_id = 7;
    m7.MET_manuf = 4;
    m8.MET_id = 8;
    m8.MET_manuf = 4;
    m9.MET_id = 9;
    m9.MET_manuf = 4;

    /* nothing is known yet */
    CHECK(MediaGetTransports(m7, list, options, 4) == 0);
    CHECK(MediaGetAllTransportCapabilities() == 0);
    CHECK(MediaGetTransportSigAddrBytes(m7, tr, 0) == 0xffff);

    /* a new medium: the driver says option 0 uses it */
    appCount = 0;
    MediaTransportNewMedium(m7);
    CHECK(MediaGetTransports(m7, list, options, 4) == 1);
    CHECK(list[0].MT_id == 5 && list[0].MT_manuf == 4 && options[0] == 0);
    CHECK(CountApp(MAM_NEW_TRANSPORT) == 1);
    CHECK(CountApp(MAM_MESSAGE_RETRIEVAL_POSSIBLE) == 1);	/* its caps */
    CHECK(MediaGetAllTransportCapabilities() & MBTC_MESSAGE_RETRIEVE);
    CHECK(MediaGetTransportSigAddrBytes(m7, tr, 0) == 0xffff);
    text = MediaGetTransportVerb(m7, tr, 0);
    CHECK(text && !strcmp(text, "Test"));
    MBFree(text);
    text = MediaGetTransportAbbrev(m7, tr, 0);
    CHECK(text && !strcmp(text, "T"));
    MBFree(text);
    text = MediaGetTransportString(m7, tr, 0);		/* no moniker: the verb */
    CHECK(text && !strcmp(text, "Test"));
    MBFree(text);
    CHECK(MediaGetTransportVerb(m8, tr, 0) == NULL);

    /* the same medium again: no change; another transport option for
     * another medium */
    appCount = 0;
    MediaTransportNewMedium(m7);
    CHECK(MediaGetTransports(m7, list, options, 4) == 1 &&
	  CountApp(MAM_NEW_TRANSPORT) == 0);
    MediaEnsureTransportInfo(tr, 1, m8);
    CHECK(MediaGetTransports(m8, list, options, 4) == 1 && options[0] == 1);
    CHECK(CountApp(MAM_NEW_TRANSPORT) == 1);
    CHECK(CountApp(MAM_MESSAGE_RETRIEVAL_POSSIBLE) == 0);	/* not new */
    CHECK(MediaGetTransportSigAddrBytes(m8, tr, 1) == 1);
    CHECK(MediaGetTransportSigAddrBytes(m7, tr, MAILBOX_ANY_TRANSPORT_OPTION) == 0xffff);
    text = MediaGetTransportVerb(m8, tr, 1);
    CHECK(text && !strcmp(text, "Beep"));
    MBFree(text);
    text = MediaGetTransportString(m8, tr, 1);
    CHECK(text && !strcmp(text, "Beep (send)"));
    MBFree(text);
    CHECK(MediaGetTransportString(m9, tr, 1) == NULL);

    /* a medium nobody uses: known, no transports */
    MediaTransportNewMedium(m9);
    CHECK(MediaGetTransports(m9, list, options, 4) == 0);
    MediaEnsureTransportInfo(tr, 0, m9);
    CHECK(MediaGetTransports(m9, list, options, 4) == 0);

    /* all of them; a short list is counted anyway */
    n = MediaGetAllTransports(pairs, 4);
    CHECK(n == 2);
    CHECK(pairs[0].MTP_medium.MET_id == 7 && pairs[0].MTP_transOption == 0 &&
	  pairs[1].MTP_medium.MET_id == 8 && pairs[1].MTP_transOption == 1);
    CHECK(MediaGetAllTransports(pairs, 1) == 2);

    /* a new transport driver is asked about every medium: nothing new */
    appCount = 0;
    MediaTransportNewTransport(MailboxMakeToken(5, 4));
    CHECK(MediaGetAllTransports(pairs, 4) == 2 && CountApp(MAM_NEW_TRANSPORT) == 0);

    /* the formats: a transport that is not picky takes any, one that is not
     * known none */
    formats[0].MDF_id = 2;
    formats[0].MDF_manuf = 4;
    formats[1].MDF_id = 0;
    formats[1].MDF_manuf = 0;
    CHECK(MediaCheckSupportedFormat(tr, 0, formats));
    tr.MT_id = 99;
    CHECK(!MediaCheckSupportedFormat(tr, 0, formats));
    tr.MT_id = 5;
    caps = MediaGetAllTransportCapabilities();
    CHECK(caps == MBTC_MESSAGE_RETRIEVE);

    /* the file is closed and opened again: the map is as it was */
    AdminExit();
    CHECK(!AdminInit());
    CHECK(MediaGetAllTransports(pairs, 4) == 2);
    CHECK(MediaGetTransportSigAddrBytes(m8, tr, 1) == 1);
    text = MediaGetTransportVerb(m7, tr, 0);
    CHECK(text && !strcmp(text, "Test"));
    MBFree(text);
    CHECK(MediaGetAllTransportCapabilities() == MBTC_MESSAGE_RETRIEVE);

    AdminExit();
    MainThreadsExit();
    AdminSemsFree();
    printf("%s\n", fails ? "FAILED" : "OK");
    return fails != 0;
}
