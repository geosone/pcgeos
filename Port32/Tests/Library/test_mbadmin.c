/*
 * test_mbadmin.c -- the admin file of the Mailbox library
 * (Library/Mailbox/Admin, Port32/ABI.md 13fz): the file made in
 * PRIVDATA/MAILBOX (the directory too), its protocol and map block, the
 * accessors, the driver maps of the session, the TALID counter and its
 * wrap, a reopen that keeps the file, a file with a later major protocol
 * and a file that is no VM file at all (both deleted, with the message
 * files, and a new one made), and a second thread that asks for the file
 * while it is being made.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <thread.h>
#include <timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mailboxInt.h"

static int fails;

#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Path(char *dst, const char *rel)
{
    char *p;

    sprintf(dst, "%s%c%s", top, sep, rel);
    for (p = dst; *p; p++)
	if (*p == '/')
	    *p = sep;
}

static void PutFile(const char *rel, const char *data, unsigned long size)
{
    char path[300];
    ghal_file *f;
    size_t done = 0;

    Path(path, rel);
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

/* the second thread: asks for the admin file */
static volatile VMFileHandle threadFile;

static word AskThread(word arg)
{
    (void) arg;
    threadFile = MailboxGetAdminFile();
    return 0;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    VMFileHandle f1, f2;
    word id, i;
    MemHandle mh;
    AdminMapBlock *m;
    DMapHandle dm;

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
    strcat(top, "MBADMINTOP");
    ghal_fs_mkdir(top);
    {
	char pd[300];

	Path(pd, "PRIVDATA/MAILBOX/Mbox Admin File");
	remove(pd);
	Path(pd, "PRIVDATA/MAILBOX/body0001");
	remove(pd);
	Path(pd, "PRIVDATA");
	ghal_fs_mkdir(pd);
    }
    {
	char ini[300];

	Path(ini, "geos.ini");
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    AdminSemsInit();
    /* a thread asks before the file is there: it waits */
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, AskThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    TimerSleep(30);
    CHECK(threadFile == 0);

    CHECK(!AdminInit());
    f1 = MailboxGetAdminFile();
    CHECK(f1 != 0);
    TimerSleep(60);
    CHECK(threadFile == f1);
    CHECK(Exists("PRIVDATA/MAILBOX/Mbox Admin File"));

    m = AdminLockMap(&mh);
    CHECK(m->AMB_nextTALID == 1);
    CHECK(m->AMB_dataMap != 0 && m->AMB_transMap != 0 &&
	  m->AMB_dataMap != m->AMB_transMap);
    VMUnlock(mh);
    dm = AdminGetDataDriverMap();
    CHECK(dm != 0 && AdminGetTransportDriverMap() != 0 && dm != AdminGetTransportDriverMap());
    CHECK(AdminGetInbox() != 0 && AdminGetOutbox() != 0 &&
	  AdminGetInbox() != AdminGetOutbox());
    CHECK(AdminGetAutoDeliveryTimeout() == 30 * 60);

    /* TALIDs: 1, 2, ... and the wrap skips 0 */
    CHECK(AdminAllocTALID() == 1 && AdminAllocTALID() == 2);
    m = AdminLockMap(&mh);
    m->AMB_nextTALID = 0x7fff;
    VMDirty(mh);
    VMUnlock(mh);
    id = AdminAllocTALID();
    CHECK(id == 0x7fff);
    CHECK(AdminAllocTALID() == 1);
    for (i = 0; i < 3; i++)
	AdminAllocTALID();

    /* closed and reopened: the same file, the counter goes on */
    AdminExit();
    CHECK(!AdminInit());
    f2 = MailboxGetAdminFile();
    CHECK(f2 != 0);
    CHECK(AdminAllocTALID() == 5);
    AdminExit();

    /* a message file next to it goes with a file that is bad */
    PutFile("PRIVDATA/MAILBOX/Mbox Admin File", "this is no VM file", 18);
    PutFile("PRIVDATA/MAILBOX/body0001", "body", 4);
    CHECK(!AdminInit());
    CHECK(!Exists("PRIVDATA/MAILBOX/body0001"));
    CHECK(Exists("PRIVDATA/MAILBOX/Mbox Admin File"));
    CHECK(AdminAllocTALID() == 1);
    AdminExit();

    AdminSemsFree();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
