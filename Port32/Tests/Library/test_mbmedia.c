/*
 * test_mbmedia.c -- the media status of the Mailbox library
 * (Library/Mailbox/Media, Port32/ABI.md 13ge): units of media that appear
 * (int, block, none), get connected (counted), disappear with a reason; the
 * connection addresses and the check whether a medium can be used for an
 * address; a new session starts with an empty status map.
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

static int fails;

#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260];

static void Remove(const char *rel)
{
    char path[300];

    sprintf(path, "%s/%s", top, rel);
    remove(path);
}

static MemHandle Block(const void *data, word size)
{
    MemHandle mh = MemAlloc(size, HF_SWAPABLE, HAF_STANDARD);

    memcpy(MemLock(mh), data, size);
    MemUnlock(mh);
    return mh;
}

/* a block for MUT_REASON_ENCLOSED: the header, the unit, the reason */
static MemHandle ReasonBlock(MediumUnitType type, const void *unit, word size,
			     const char *reason)
{
    word total = (word) (sizeof(MediumUnitAndReason) + size +
			 strlen(reason) + 1);
    MemHandle mh = MemAlloc(total, HF_SWAPABLE, HAF_STANDARD);
    MediumUnitAndReason *r = MemLock(mh);

    r->MUAR_type = type;
    r->MUAR_size = size;
    memcpy(MUAR_UNIT_DATA(r), unit, size);
    strcpy((char *) MUAR_UNIT_DATA(r) + size, reason);
    MemUnlock(mh);
    return mh;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    MediumType modem = { GMID_DATA_MODEM, 0 }, net = { GMID_NETWORK, 0 },
	       ir = { GMID_INFRARED, 0 }, none = { GMID_LOOPBACK, 0 };
    MediumUnitType ut;
    word unit, trans1;
    MemHandle mh;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBMEDIATOP");
    {
	char p[300];

	ghal_fs_mkdir(top);
	sprintf(p, "%s/PRIVDATA", top);
	ghal_fs_mkdir(p);
    }
    Remove("PRIVDATA/MAILBOX/Mbox Admin File");
    Remove("PRIVDATA/MAILBOX/Messages 0");
    Remove("geos.ini");
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    AdminSemsInit();
    CHECK(!AdminInit());
    CHECK(AdminGetMediaStatusMap() != 0 && AdminGetMediaTransportMap() != 0);
    trans1 = AdminGetMediaTransportMap();

    /* nothing known yet */
    CHECK(!MailboxCheckMediumAvailable(modem, 1, MUT_INT));
    CHECK(MailboxGetFirstMediumUnit(modem, &ut) == 0 && ut == MUT_NONE);

    /* an int unit appears, is connected twice, and goes */
    MediaNotifyMediumAvailable(modem, 1, MUT_INT);
    CHECK(MailboxCheckMediumAvailable(modem, 1, MUT_INT));
    CHECK(!MailboxCheckMediumAvailable(modem, 2, MUT_INT));
    CHECK(!MailboxCheckMediumConnected(modem, 1, MUT_INT));
    MediaNotifyMediumConnected(modem, 1, MUT_INT);
    MediaNotifyMediumConnected(modem, 1, MUT_INT);
    CHECK(MailboxCheckMediumConnected(modem, 1, MUT_INT));
    MediaNotifyMediumNotConnected(modem, 1, MUT_INT);
    CHECK(MailboxCheckMediumConnected(modem, 1, MUT_INT));	/* counted */
    MediaNotifyMediumNotConnected(modem, 1, MUT_INT);
    CHECK(!MailboxCheckMediumConnected(modem, 1, MUT_INT));
    CHECK(MailboxCheckMediumAvailable(modem, 1, MUT_INT));
    CHECK(MailboxGetFirstMediumUnit(modem, &ut) == 1 && ut == MUT_INT);

    /* a connection that does not need the medium to be there is ignored */
    MediaNotifyMediumConnected(net, 0, MUT_NONE);
    CHECK(!MailboxCheckMediumConnected(net, 0, MUT_NONE));

    /* a unit with no number, a unit that is a block */
    MediaNotifyMediumAvailable(none, 0, MUT_NONE);
    CHECK(MailboxCheckMediumAvailable(none, 0, MUT_NONE));
    mh = Block("COM1", 5);
    MediaNotifyMediumAvailable(ir, mh, MUT_MEM_BLOCK);
    MemFree(mh);	/* (the caller's: the notification only reads it) */
    mh = Block("COM1", 5);
    CHECK(MailboxCheckMediumAvailable(ir, mh, MUT_MEM_BLOCK));
    mh = Block("COM2", 5);
    CHECK(!MailboxCheckMediumAvailable(ir, mh, MUT_MEM_BLOCK));
    unit = MailboxGetFirstMediumUnit(ir, &ut);
    CHECK(ut == MUT_MEM_BLOCK && unit != 0);
    CHECK(!strcmp(MemLock(unit), "COM1"));
    MemUnlock(unit);
    MemFree(unit);

    /* where the medium is connected to; can it be used for an address? */
    {
	MailboxMediumDesc *desc = alloca(sizeof(*desc) + 8);
	MailboxDisplayByMediumData *md = alloca(sizeof(*md) + 8);
	MailboxDisplayByTransportData *td = alloca(sizeof(*td) + 8);
	MailboxTransport t5 = { 5, 4 }, t6 = { 6, 4 };

	desc->MMD_medium = modem;
	desc->MMD_unitSize = 2;
	desc->MMD_unitType = MUT_INT;
	memcpy(desc->MMD_unit, &(word) { 1 }, 2);
	CHECK(MediaCheckMediumAvailableByPtr(desc));
	CHECK(MediaCheckConnectable(desc, t5, 0, "abc", 3));  /* not connected */
	MediaNotifyMediumConnected(modem, 1, MUT_INT);
	CHECK(!MediaCheckConnectable(desc, t5, 0, "abc", 3));
	md->MDBMD_transport = t5;
	md->MDBMD_transOption = 0;
	memcpy(&md->MDBMD_medium, desc, sizeof(*desc) + 2);
	td->MDBTD_transport = t5;
	td->MDBTD_transOption = 0;
	td->MDBTD_medium = modem;
	td->MDBTD_addrSize = 3;
	memcpy(td->MDBTD_addr, "abc", 3);
	MediaRecordConnectionAddress(md, td);
	CHECK(MediaCheckConnectable(desc, t5, 0, "abc", 3));
	CHECK(!MediaCheckConnectable(desc, t5, 0, "abd", 3));
	CHECK(!MediaCheckConnectable(desc, t5, 1, "abc", 3));	/* option */
	CHECK(!MediaCheckConnectable(desc, t6, 0, "abc", 3));	/* transport */
	CHECK(MediaCheckConnectable(desc, t5, 0, "ab", 2));	/* shorter */
	/* it is no longer connected: the addresses are gone */
	MediaNotifyMediumNotConnected(modem, 1, MUT_INT);
	CHECK(MediaCheckConnectable(desc, t6, 0, "xyz", 3));
	/* any unit of a medium */
	{
	    MailboxMediumDesc any = *desc;

	    any.MMD_unitType = MUT_ANY;
	    any.MMD_unitSize = 0;
	    CHECK(MediaCheckConnectable(&any, t5, 0, "abc", 3));
	}
    }

    /* it goes, with a reason */
    {
	word one = 1;
	MemHandle r = ReasonBlock(MUT_INT, &one, 2, "modem unplugged");
	MailboxMediumDesc *desc = alloca(sizeof(*desc) + 8);
	MemHandle lm = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	ChunkHandle ch;

	MediaNotifyMediumNotAvailable(modem, r, MUT_REASON_ENCLOSED);
	MemFree(r);
	CHECK(!MailboxCheckMediumAvailable(modem, 1, MUT_INT));
	desc->MMD_medium = modem;
	desc->MMD_unitSize = 2;
	desc->MMD_unitType = MUT_INT;
	memcpy(desc->MMD_unit, &one, 2);
	ch = MediaGetReason(desc, lm);
	CHECK(ch != 0 && !strcmp(LMemDerefHandles(lm, ch), "modem unplugged"));
	/* when it is back, the reason is gone */
	MediaNotifyMediumAvailable(modem, 1, MUT_INT);
	CHECK(MediaGetReason(desc, lm) == 0);
	MemFree(lm);
    }

    /* a new session: the media are not known, the transport map stays */
    AdminExit();
    CHECK(!AdminInit());
    CHECK(!MailboxCheckMediumAvailable(modem, 1, MUT_INT));
    CHECK(AdminGetMediaTransportMap() == trans1);
    AdminExit();
    AdminSemsFree();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
