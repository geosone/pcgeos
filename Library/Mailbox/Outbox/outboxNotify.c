/*
 * outboxNotify.c -- after outboxNotify.asm: what the Outbox does when the
 * status of a medium changes.  (_CONNECTED_MEDIUM_NOTIFICATION is TRUE,
 * _TRANSMIT_THREADS_KEYED_BY_MEDIUM and _HONK_IF_MEDIUM_REMOVED are FALSE:
 * no thread is woken, no "medium removed" box, and
 * OutboxNotifyMediumNotAvailable is not needed.)
 *
 * A medium that is there or no longer connected: each of its transports
 * may have messages for it; the application object is told to show the
 * outbox panel by medium.  A medium that is connected: the same by
 * transport: the transport driver tells with which address (if any) it
 * could use the connection (DR_MBTD_CHECK_MEDIUM_CONNECTION), which is kept
 * (MediaRecordConnectionAddress).  The blocks that are sent to the
 * application object belong to it (the UI layer frees them).
 */
#include <string.h>
#include <stddef.h>
#include "mailboxInt.h"

#define MAX_TRANSPORTS	32

/* the block for the panel by medium: the transport, the option, the medium */
static MemHandle ByMediumBlock(MailboxTransport transport, word transOption,
			       const MailboxMediumDesc *unit)
{
    word size = (word) (offsetof(MailboxDisplayByMediumData, MDBMD_medium) +
			sizeof(MailboxMediumDesc) + unit->MMD_unitSize);
    MemHandle mh = MemAlloc(size, HF_SHARABLE, HAF_STANDARD | HAF_ZERO_INIT);
    MailboxDisplayByMediumData *b = MemLock(mh);

    b->MDBMD_transport = transport;
    b->MDBMD_transOption = transOption;
    b->MDBMD_medium = *unit;
    if (unit->MMD_unitSize)
	memcpy(b->MDBMD_medium.MMD_unit, unit->MMD_unit, unit->MMD_unitSize);
    MemUnlock(mh);
    return mh;
}

static void ByMediumNotify(MailboxTransport transport, word transOption,
			   const MailboxMediumDesc *unit)
{
    MemHandle block = ByMediumBlock(transport, transOption, unit);

    MailboxAppMessage(MAM_DISPLAY_OUTBOX_PANEL, MDPT_BY_MEDIUM, block, 0, 0);
}

/* what a driver is given as the unit: an INT unit's value, the handle of a
 * block with the unit's bytes for a MEM_BLOCK unit (*temp, to free) */
static dword DriverUnit(const MailboxMediumDesc *unit, MemHandle *temp)
{
    *temp = 0;
    switch (unit->MMD_unitType) {
    case MUT_INT: {
	word v;

	memcpy(&v, unit->MMD_unit, sizeof(v));
	return v;
    }
    case MUT_MEM_BLOCK: {
	MemHandle mh = MemAlloc(unit->MMD_unitSize ? unit->MMD_unitSize : 1,
				HF_SWAPABLE, HAF_STANDARD);

	memcpy(MemLock(mh), unit->MMD_unit, unit->MMD_unitSize);
	MemUnlock(mh);
	*temp = mh;
	return mh;
    }
    default:
	return 0;
    }
}

static void ByTransportNotify(MailboxTransport transport, word transOption,
			      const MailboxMediumDesc *unit)
{
    GeodeLoadError error;
    GeodeHandle driver = MailboxLoadTransportDriver(transport, &error);
    MBTDInfoC *info;
    MBTDMediumMapArgs args;
    DriverRegs regs;
    MemHandle temp, tblock;
    MailboxDisplayByTransportData *t;
    word maxAddr;
    Boolean can;

    if (!driver)
	return;
    info = (MBTDInfoC *) GeodeInfoDriver(driver);
    memset(&regs, 0, sizeof(regs));
    regs.DR_ax = transOption;
    DriverCall(&info->MBTDI_common, DR_MBTD_GET_MAX_ADDRESS_SIZE, &regs);
    maxAddr = (word) regs.DR_ax;
    tblock = MemAlloc((word) (sizeof(MailboxDisplayByTransportData) + maxAddr),
		      HF_SHARABLE, HAF_STANDARD | HAF_ZERO_INIT);
    t = MemLock(tblock);
    memset(&args, 0, sizeof(args));
    args.MBTDMMA_medium = unit->MMD_medium;
    args.MBTDMMA_unit = DriverUnit(unit, &temp);
    args.MBTDMMA_unitType = unit->MMD_unitType;
    args.MBTDMMA_transOption = transOption;
    args.MBTDMMA_transAddrLen = maxAddr;
    args.MBTDMMA_transAddr = t->MDBTD_addr;
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = &args;
    can = DriverCall(&info->MBTDI_common, DR_MBTD_CHECK_MEDIUM_CONNECTION,
		     &regs);
    if (temp)
	MemFree(temp);
    if (can) {
	MemHandle mblock;
	MailboxDisplayByMediumData *m;

	t->MDBTD_transport = transport;
	t->MDBTD_transOption = transOption;
	t->MDBTD_medium = unit->MMD_medium;
	t->MDBTD_addrSize = args.MBTDMMA_transAddrLen;
	mblock = ByMediumBlock(transport, transOption, unit);
	m = MemLock(mblock);
	MediaRecordConnectionAddress(m, t);
	MemUnlock(mblock);
	MemUnlock(tblock);
	MailboxAppMessage(MAM_DISPLAY_OUTBOX_PANEL, MDPT_BY_TRANSPORT, mblock,
			  tblock, 0);
    } else {
	MemUnlock(tblock);
	MemFree(tblock);
    }
    MailboxFreeDriver(driver);
}

typedef void (*TransportRoutine)(MailboxTransport transport, word transOption,
				 const MailboxMediumDesc *unit);

static void EnumTransports(const MailboxMediumDesc *unit, TransportRoutine r)
{
    MailboxTransport transports[MAX_TRANSPORTS];
    word options[MAX_TRANSPORTS], n, i;

    n = MediaGetTransports(unit->MMD_medium, transports, options,
			   MAX_TRANSPORTS);
    for (i = 0; i < n; i++)
	r(transports[i], options[i], unit);
}

/* a medium unit is there: every transport of it may have messages */
void OutboxNotifyMediumAvailable(const MailboxMediumDesc *unit)
{
    EnumTransports(unit, ByMediumNotify);
}

/* a medium connected: transports that can use the connection */
void OutboxNotifyMediumConnected(const MailboxMediumDesc *unit)
{
    EnumTransports(unit, ByTransportNotify);
}

void OutboxNotifyMediumNotConnected(const MailboxMediumDesc *unit)
{
    EnumTransports(unit, ByMediumNotify);
}
