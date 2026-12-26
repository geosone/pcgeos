/*
 * test_mbvmstore.c -- the VM store of the Mailbox library
 * (Library/Mailbox/VMStore, Port32/ABI.md 13ga): the files that hold
 * message bodies.  A file with room is handed out and shared, one without
 * room (the blocks the caller expects) makes a new file with the next
 * number; the file's name; the last user closes the file, and a file that
 * holds nothing is deleted with its element (its number is used again);
 * a file with data stays and is opened again by its name, also in the next
 * session (AdminExit, AdminInit); a name the store does not know; the exit
 * with a file in use.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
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

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    VMFileHandle f1, f2, f3, f4;
    word st;
    char name[FILE_LONGNAME_BUFFER_SIZE], pd[300];
    VMBlockHandle b;
    word i;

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
    strcat(top, "MBVMSTORETOP");
    ghal_fs_mkdir(top);
    for (i = 0; i < 4; i++) {
	char rel[80];

	sprintf(rel, "PRIVDATA/MAILBOX/Messages %d", i);
	Path(pd, rel);
	remove(pd);
    }
    Path(pd, "PRIVDATA/MAILBOX/Mbox Admin File");
    remove(pd);
    Path(pd, "PRIVDATA");
    ghal_fs_mkdir(pd);
    Path(pd, "geos.ini");
    remove(pd);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    AdminSemsInit();
    CHECK(!AdminInit());

    /* a file for 10 blocks: Messages 0; the next one shares it */
    f1 = MailboxGetVMFile(10, &st);
    CHECK(f1 != 0);
    MailboxGetVMFileName(f1, (FileLongName *) name);
    CHECK(!strcmp(name, "Messages 0"));
    CHECK(Exists("PRIVDATA/MAILBOX/Messages 0"));
    f2 = MailboxGetVMFile(0, &st);		/* 0: the default, 64 */
    CHECK(f2 == f1);

    /* data in it: ten blocks */
    for (i = 0; i < 10; i++)
	b = VMAlloc(f1, 100, 0);
    (void) b;

    /* a file for 600 blocks does not fit in the first: Messages 1 */
    f3 = MailboxGetVMFile(600, &st);
    CHECK(f3 != 0 && f3 != f1);
    MailboxGetVMFileName(f3, (FileLongName *) name);
    CHECK(!strcmp(name, "Messages 1"));

    /* nothing in the second: its last user deletes it, the number is free */
    MailboxDoneWithVMFile(f3);
    CHECK(!Exists("PRIVDATA/MAILBOX/Messages 1"));
    f4 = MailboxGetVMFile(600, &st);
    CHECK(f4 != 0);
    MailboxGetVMFileName(f4, (FileLongName *) name);
    CHECK(!strcmp(name, "Messages 1"));		/* the number again */
    MailboxDoneWithVMFile(f4);

    /* the first is used by two: the first done keeps it open */
    MailboxDoneWithVMFile(f2);
    MailboxGetVMFileName(f1, (FileLongName *) name);
    CHECK(!strcmp(name, "Messages 0"));
    MailboxDoneWithVMFile(f1);			/* the last: closed, has data */
    CHECK(Exists("PRIVDATA/MAILBOX/Messages 0"));

    /* opened again by its name */
    f1 = MailboxOpenVMFile((FileLongName *) "Messages 0", &st);
    CHECK(f1 != 0);
    f2 = MailboxOpenVMFile((FileLongName *) "Messages 0", &st);	/* shared, counted */
    CHECK(f2 == f1);
    CHECK(MailboxOpenVMFile((FileLongName *) "Messages 9", &st) == 0 && st == VM_FILE_NOT_FOUND);
    MailboxDoneWithVMFile(f2);
    MailboxDoneWithVMFile(f1);

    /* the next session: the store knows the file, nothing is open */
    AdminExit();
    CHECK(!AdminInit());
    f1 = MailboxOpenVMFile((FileLongName *) "Messages 0", &st);
    CHECK(f1 != 0);

    /* the exit with the file in use closes it */
    VMStoreExit();
    AdminExit();

    AdminSemsFree();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
