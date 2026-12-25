/*
 * mailboxInt.h -- the Mailbox library in C (Port32/ABI.md 13fy ...): what
 * the parts share.  The asm parts pass registers and keep their tables in
 * VM blocks of the admin file; here the tables of the layers that need no
 * file (the driver maps) are in memory, and the handles are small numbers.
 * One C file for each asm file, in the directory of the part.
 */
#ifndef MAILBOXINT_H
#define MAILBOXINT_H

#include <geos.h>
#include <ec.h>
#include <heap.h>
#include <sem.h>
#include <file.h>
#include <fileEnum.h>
#include <geode.h>
#include <driver.h>
#include <lmem.h>
#include <chunkarr.h>

/* ---------------------------------------------------------------------
 * DMap (DMap/): the map of 32-bit tokens to drivers
 * ------------------------------------------------------------------- */

typedef word DMapHandle;		/* 0: none */

/* DMapFlags */
#define DMAPF_AUTO_DETECT	0x01	/* look for new drivers when the map is
					 * initialised and when the directory
					 * changes */

/*
 * A driver that is added to the map: name, token (the MailboxStorage or
 * MailboxTransport as a dword: the id in the low word, the manufacturer in
 * the high one) and the map.  The current directory is the driver's.
 */
typedef void DMapInitRoutine(const char *name, dword token, DMapHandle map);

/*
 * The routine of DMapRegisterLoadCallback: `driver' is the handle of the
 * driver that was loaded.  TRUE: call again at the next load.
 */
typedef Boolean DMapLoadCallback(word cx, word dx, GeodeHandle driver);

/* The word after the 32-bit token in the DriverTable of a mailbox driver. */
typedef struct {
    DriverInfoStruct	DMDI_common;
    dword		DMDI_token;
    word		DMDI_attrs;
} DMapDriverInfo;

/*
 * The question "make the driver available and try again?" of a driver
 * that cannot be found and has a custom message (DMapStoreErrorMsg).  The
 * library's UI sets it (a standard dialog: the user answers yes or no);
 * none: no.
 */
typedef Boolean DMapErrorQuery(const char *message);
extern DMapErrorQuery *dmapErrorQuery;

extern DMapHandle DMapAlloc(const GeodeToken *token, const char *subdir,
			    word protoMajor, word protoMinor,
			    DMapInitRoutine *init, byte flags);
extern void DMapInit(DMapHandle map);
extern Boolean DMapCheckExists(DMapHandle map, dword token);
extern Boolean DMapLoad(DMapHandle map, dword token, GeodeLoadError *error,
			GeodeHandle *driver);
extern Boolean DMapGetAttributes(DMapHandle map, dword token, word *attrs);
extern GeodeHandle DMapGetDriverHandle(DMapHandle map, dword token);
extern Boolean DMapUnload(DMapHandle map, dword token);
extern ChunkHandle DMapGetAllTokens(MemHandle block, DMapHandle map);
extern void DMapRegisterLoadCallback(DMapHandle map, dword token,
				     DMapLoadCallback *callback, word cx,
				     word dx);
extern void DMapStoreErrorMsg(DMapHandle map, dword token,
			      const char *message);
extern void DMapMarkDirChanged(DMapHandle map);
/* the file change notification for the map's directory (Utils) */
extern void DMapFileChange(word changeType, word disk, dword id);



/* ---------------------------------------------------------------------
 * Memory: a block of the heap that stays locked (the parts are compiled
 * into tests that do not have the C library's allocator): the block's
 * handle is kept before the data.
 * ------------------------------------------------------------------- */
#define MB_ALLOC_HEADER	16

static inline void *MBAlloc(word size)
{
    MemHandle mh = MemAlloc(size + MB_ALLOC_HEADER,
			    HF_SWAPABLE | HF_SHARABLE,
			    HAF_ZERO_INIT | HAF_LOCK);
    byte *p;

    if (!mh)
	return NULL;
    p = MemDeref(mh);
    *(MemHandle *) p = mh;
    return p + MB_ALLOC_HEADER;
}

static inline void *MBRealloc(void *data, word size)
{
    MemHandle mh;
    byte *p;

    if (!data)
	return MBAlloc(size);
    mh = *(MemHandle *) ((byte *) data - MB_ALLOC_HEADER);
    if (!MemReAlloc(mh, size + MB_ALLOC_HEADER, HAF_ZERO_INIT))
	return NULL;
    p = MemDeref(mh);
    return p + MB_ALLOC_HEADER;
}

static inline void MBFree(void *data)
{
    if (data)
	MemFree(*(MemHandle *) ((byte *) data - MB_ALLOC_HEADER));
}
/* the EC errors and warnings of the library's parts */
enum {
    MAILBOX_ERROR_BASE = 0x7200,
    INVALID_DMAP_HANDLE,
    DMAP_TOO_MANY_MAPS,
    DMAP_UNLOAD_NOT_LOADED,
    MAILBOX_OUT_OF_MEMORY,
    CANNOT_REGISTER_ERROR_FOR_UNKNOWN_DRIVER,
    COULD_NOT_LOAD_DRIVER_FROM_XIP_IMAGE
};

#endif
