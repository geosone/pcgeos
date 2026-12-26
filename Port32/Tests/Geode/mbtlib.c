/*
 * mbtlib.c -- the entry of the stand-in for the Mailbox library geode
 * (mbtlib.gp): the admin file is opened when the library is attached and
 * closed when it goes; the things the process of the real library gives
 * (Main/mainProcess.goc) are made here with no process.
 */
#include <geos.h>
#include <geode.h>
#include <ec.h>
#include "mailboxInt.h"

int MbtLibDummy;

Boolean _pascal MbtLibEntry(LibraryCallType ty, GeodeHandle client)
{
    (void) client;
    if (ty == LCT_ATTACH) {
	AdminSemsInit();
	MainThreadsInit();
	if (AdminInit())
	    return TRUE;
    } else if (ty == LCT_DETACH) {
	VMStoreExit();
	AdminExit();
	MainThreadsExit();
	AdminSemsFree();
    }
    return FALSE;
}

GeodeHandle MainOwner(void)
{
    return GeodeGetCodeProcessHandle();
}

void MainQueueNotify(Boolean medium, const void *params, word size)
{
    (void) medium; (void) params; (void) size;
}

void MainQueueSendAvailable(const SendMsgAvailableNotifParams *p)
{
    (void) p;
}

MemHandle InboxLocateServer(const GeodeToken *token)
{
    (void) token;
    return 0;
}

/* (no application object in this harness) */
void MainTellApp(Boolean haveClients)
{
    (void) haveClients;
}
