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

/*
 * UtilUpdateAdminFile: the admin file onto the disk.  A block that was
 * locked cannot be updated (VM_UPDATE_BLOCK_WAS_LOCKED); the asm then had
 * the application object try again urgently; that retry is the Main
 * layer's (Port32: no Main yet), the next update does it.
 */
void UtilUpdateAdminFile(void)
{
    word r = VMUpdate(MailboxGetAdminFile());

    EC_WARNING_IF(r && r != VM_UPDATE_BLOCK_WAS_LOCKED,
		  ADMIN_FILE_CANT_BE_UPDATED);
}
