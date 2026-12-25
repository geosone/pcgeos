/*
 * utilsGlobal.c -- after utilsGlobal.asm (what Admin needs first): the
 * directory of the library's files.  The rest of the Utils layer follows
 * when the parts that use it are there.
 */
#include "mailboxInt.h"

/*
 * MailboxChangeToMailboxDir: the library's spool directory (a directory
 * of SP_PRIVATE_DATA); it is created if it is not there.
 */
void MailboxChangeToMailboxDir(void)
{
    for (;;) {
	if (FileSetCurrentPath(SP_PRIVATE_DATA, MAILBOX_DIR_NAME))
	    return;
	FileSetStandardPath(SP_PRIVATE_DATA);
	if (FileCreateDir(MAILBOX_DIR_NAME))
	    EC_ERROR(UNABLE_TO_CREATE_MAILBOX_DIRECTORY);
    }
}

/* MailboxPushToMailboxDir: the thread's directory is saved first */
void MailboxPushToMailboxDir(void)
{
    FilePushDir();
    MailboxChangeToMailboxDir();
}
