/*
 * utilsCode.c -- after utilsCode.asm: the parts of the utilities that need
 * no UI and no application object: the admin file's update, the file time
 * some minutes and hours ahead, the filename of a pathname, chunk copies,
 * the repair of chunk arrays after a crash, the data drivers' custom error
 * strings.  Not here (they need the UI or the application object): the
 * monikers, the marker replacement and the date text (the UI's resource
 * strings), the dialogs and the messages to the application object
 * (Main, UI).
 */
#include "mailboxInt.h"
#include <string.h>
#include <timedate.h>
#include <localize.h>
#include <geosdriver.h>

/*
 * UtilUpdateAdminFile: the admin file onto the disk.  A block that was
 * locked cannot be updated (VM_UPDATE_BLOCK_WAS_LOCKED); the application
 * object then tries again urgently.
 */
void UtilUpdateAdminFile(void)
{
    word r = VMUpdate(MailboxGetAdminFile());

    EC_WARNING_IF(r && r != VM_UPDATE_BLOCK_WAS_LOCKED,
		  ADMIN_FILE_CANT_BE_UPDATED);
    if (r == VM_UPDATE_BLOCK_WAS_LOCKED)
	MailboxAppMessage(MAM_UPDATE_ADMIN_FILE_URGENT, 0, 0, 0, MAPP_FORCE_QUEUE);
}

/*
 * UtilGetFutureFileDateTime: now plus some minutes and hours (< 60, and
 * so few that no more than one month ends) as a FileDateAndTime (the time
 * in the high word).
 */
FileDateAndTime UtilGetFutureFileDateTime(word minutes, word hours)
{
    TimerDateAndTime now;
    word year, month, day, hour, minute;

    EC_ERROR_IF(minutes >= 60 || hours > 254 - 23 - 1,
		ADMIN_FILE_CANT_BE_UPDATED);
    TimerGetDateAndTime(&now);
    year = now.TDAT_year;
    month = now.TDAT_month;
    day = now.TDAT_day;
    minute = now.TDAT_minutes + minutes;
    hour = now.TDAT_hours + hours;
    if (minute >= 60) {
	minute -= 60;
	hour++;
    }
    while (hour >= 24) {
	hour -= 24;
	day++;
    }
    if (day > LocalCalcDaysInMonth(year, month)) {
	day -= LocalCalcDaysInMonth(year, month);
	if (++month > 12) {
	    month = 1;
	    year++;
	}
    }
    return ((dword) ((hour << FT_HOUR_OFFSET) | (minute << FT_MINUTE_OFFSET) |
		     (now.TDAT_seconds / 2)) << 16) |
	   (((year - 1980) << FD_YEAR_OFFSET) | (month << FD_MONTH_OFFSET) |
	    day);
}

/*
 * UtilLocateFilenameInPathname: the file name at the end of a path; its
 * size with the null.
 */
const char *UtilLocateFilenameInPathname(const char *path, word *size)
{
    const char *p = strrchr(path, '\\');
    const char *slash = strrchr(path, '/');

    if (slash > p)
	p = slash;
    p = p ? p + 1 : path;
    if (size)
	*size = (word) (strlen(p) + 1);
    return p;
}

/*
 * UtilCopyChunkWithHeader: the chunk of another (or the same) block into
 * a block, with room for `header' bytes before the copy; the new chunk.
 */
ChunkHandle UtilCopyChunkWithHeader(MemHandle dest, optr source, word header)
{
    word size = LMemGetChunkSize(source);
    ChunkHandle ch = LMemAlloc(dest, (word) (size + header));
    char *d = LMemDerefHandles(dest, ch);

    memmove(d + header, LMemDeref(source), size);
    if (header)
	memset(d, 0, header);
    return ch;
}

ChunkHandle UtilCopyChunk(MemHandle dest, optr source)
{
    return UtilCopyChunkWithHeader(dest, source, 0);
}

/*
 * UtilFixChunkArray and the others: after a crash the arrays of the
 * admin file may say an enumeration is on; the offset is cleared.
 */
void UtilFixChunkArray(optr array)
{
    ChunkArrayHeader *h = LMemDeref(array);

    h->CAH_curOffset = 0;
}

/* the first chunk of a block (a VM block that is an lmem block) */
void UtilFixOneChunkArrayInBlock(VMFileHandle file, VMBlockHandle block)
{
    MemHandle mh;
    LMemBlockHeader *h = VMLock(file, block, &mh);

    UtilFixChunkArray(ConstructOptr(mh, h->LMBH_offset));
    VMDirty(mh);
    VMUnlock(mh);
}

/* the first two chunks of a block */
void UtilFixTwoChunkArraysInBlock(VMFileHandle file, VMBlockHandle block)
{
    MemHandle mh;
    LMemBlockHeader *h = VMLock(file, block, &mh);

    UtilFixChunkArray(ConstructOptr(mh, h->LMBH_offset));
    UtilFixChunkArray(ConstructOptr(mh, h->LMBH_offset + 2));
    VMDirty(mh);
    VMUnlock(mh);
}

/* the directory of a huge array and each of its data blocks */
void UtilFixHugeArray(VMFileHandle file, VMBlockHandle array)
{
    HugeArrayDirectory *dir;
    MemHandle mh;
    dword cur = 0;

    HugeArrayLockDir(file, array, (void **) &dir);
    UtilFixChunkArray(ConstructOptr(MemPtrToHandle(dir), dir->HAD_dir));
    HugeArrayUnlockDir(dir);
    for (;;) {
	void *elem;
	word size;
	dword r = HugeArrayLock(file, array, cur, &elem, &size);
	word count = HAL_COUNT(r);

	if (!count)
	    break;
	/* the data block's chunk array (HUGE_ARRAY_DATA_CHUNK) */
	mh = MemPtrToHandle(elem);
	UtilFixChunkArray(ConstructOptr(mh, ((LMemBlockHeader *) MemDeref(mh))->LMBH_offset));
	HugeArrayDirty(elem);
	HugeArrayUnlock(elem);
	cur += count;
    }
    EC(ECCheckHugeArray(file, array);)
}

/*
 * UtilNewDataDriver: the init routine of the data driver map.  A driver
 * that can give a custom error string (MBDC_CUSTOM_ERROR_STRING) is asked
 * for it, and the map keeps it for the day the driver cannot be found.
 */
void UtilNewDataDriver(const char *name, dword token, DMapHandle map)
{
    word attrs;
    GeodeLoadError err;
    GeodeHandle gh;
    DriverRegs regs;
    DMapDriverInfo *info;

    (void) name;
    if (DMapGetAttributes(map, token, &attrs) ||
	!(attrs & MBDC_CUSTOM_ERROR_STRING))
	return;
    if (DMapLoad(map, token, &err, &gh))
	return;
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    memset(&regs, 0, sizeof(regs));
    if (!DriverCall(&info->DMDI_common, DR_MBDD_GET_CUSTOM_ERROR_STRING, &regs) &&
	regs.DR_farPtr)
	DMapStoreErrorMsg(map, token, regs.DR_farPtr);
    DMapUnload(map, token);
}

/*
 * UtilRegisterFileChangeCallback / UtilNotifyFileChange: the callbacks
 * for the changes of the file system.  The asm kept them in a chunk array
 * of the application object, registered again every session; here a table
 * of the library (the same routine twice is called once: the asm's second
 * registration of the driver maps' callback made the callback run twice for
 * nothing).
 */
#define UTIL_MAX_FILE_CHANGE_CALLBACKS	8
static UtilFileChangeFn fileChangeCallbacks[UTIL_MAX_FILE_CHANGE_CALLBACKS];

void UtilRegisterFileChangeCallback(UtilFileChangeFn fn)
{
    word i;

    for (i = 0; i < UTIL_MAX_FILE_CHANGE_CALLBACKS; i++)
	if (fileChangeCallbacks[i] == fn)
	    return;
    for (i = 0; i < UTIL_MAX_FILE_CHANGE_CALLBACKS; i++)
	if (!fileChangeCallbacks[i]) {
	    fileChangeCallbacks[i] = fn;
	    return;
	}
    EC_ERROR(MAILBOX_OUT_OF_MEMORY);
}

void UtilNotifyFileChange(word changeType, DiskHandle disk, dword id)
{
    word i;

    for (i = 0; i < UTIL_MAX_FILE_CHANGE_CALLBACKS; i++)
	if (fileChangeCallbacks[i])
	    fileChangeCallbacks[i](changeType, disk, id);
}
