/*
 * utilsGlobal.c -- after utilsGlobal.asm: the directory of the library files,
 * the loading of the drivers of the maps.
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

/* the token of a storage or a transport: manufacturer, then id */
dword MailboxMakeToken(word id, word manuf)
{
    return ((dword) manuf << 16) | id;
}

/* MailboxLoadTransportDriver (utilsGlobal.asm): TRUE and *error if not */
Boolean MailboxLoadTransportDriverByToken(dword token, GeodeLoadError *error,
					  GeodeHandle *driver)
{
    return DMapLoad(AdminGetTransportDriverMap(), token, error, driver);
}

Boolean MailboxLoadDataDriverByToken(dword token, GeodeLoadError *error,
				     GeodeHandle *driver)
{
    return DMapLoad(AdminGetDataDriverMap(), token, error, driver);
}

/*
 * MailboxFreeDriver: the driver of the map of its type goes once for
 * every load (its token is in its info table, after the DriverInfoStruct).
 */
void MailboxFreeDriver(GeodeHandle driver)
{
    DMapDriverInfo *info = (DMapDriverInfo *) GeodeInfoDriver(driver);
    DMapHandle map;

    if (info->DMDI_common.DIS_driverType == DRIVER_TYPE_MAILBOX_TRANSPORT)
	map = AdminGetTransportDriverMap();
    else {
	EC_ERROR_IF(info->DMDI_common.DIS_driverType !=
		    DRIVER_TYPE_MAILBOX_DATA, ADMIN_MAP_BLOCK_NOT_VALID);
	map = AdminGetDataDriverMap();
    }
    DMapUnload(map, info->DMDI_token);
}
