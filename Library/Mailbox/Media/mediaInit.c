/*
 * mediaInit.c -- after mediaInit.asm: the status map and the transport map
 * of the admin file.  The status map (an lmem block with one array of
 * MediaStatusElement) is made new in every session (the media are looked
 * at again); the transport map (two chunks: the array of media with their
 * transports, and the element array of transports) stays.
 */
#include "mailboxInt.h"

/* a new status map; an old one is thrown away */
static word MediaInitStatus(VMFileHandle file, word old)
{
    VMBlockHandle b;
    MemHandle mh;
    LMemBlockHeader *h;
    ChunkHandle ch;

    if (old)
	VMFree(file, old);
    b = VMAllocLMem(file, LMEM_TYPE_GENERAL, 0);
    VMModifyUserID(file, b, MBVMID_MEDIA_STATUS);
    h = VMLock(file, b, &mh);
    ch = ChunkArrayCreate(mh, 0, 0, 0);
    EC_ERROR_IF(ch != h->LMBH_offset, MEDIA_STATUS_MAP_NOT_FIRST_CHUNK);
    VMDirty(mh);
    VMUnlock(mh);
    return b;
}

static word MediaInitTransport(VMFileHandle file)
{
    VMBlockHandle b = VMAllocLMem(file, LMEM_TYPE_GENERAL,
				  sizeof(MediaTransportHeader));
    MemHandle mh;
    MediaTransportHeader *h;
    ChunkHandle ch;

    VMModifyUserID(file, b, MBVMID_MEDIA_TRANSPORT);
    h = VMLock(file, b, &mh);
    h->MTH_allCaps = 0;
    h->MTH_sendUpdate = FALSE;
    ch = ChunkArrayCreate(mh, 0, 0, 0);
    EC_ERROR_IF(ch != ((LMemBlockHeader *) h)->LMBH_offset,
		MEDIA_TRANSPORT_MEDIA_MAP_NOT_FIRST_CHUNK);
    ch = ElementArrayCreate(mh, sizeof(MediaTransportElement), 0, 0);
    EC_ERROR_IF(ch != ((LMemBlockHeader *) MemDeref(mh))->LMBH_offset + 2,
		MEDIA_TRANSPORT_MAP_NOT_SECOND_CHUNK);
    VMDirty(mh);
    VMUnlock(mh);
    return b;
}

/*
 * MediaInit: the status map (new) and the transport map (made if there is
 * none, else its arrays are repaired after a crash).  *mediaTrans is the
 * old transport map (0 if none) and the result's; the result is the
 * status map.
 */
word MediaInit(word *mediaTrans, word media)
{
    VMFileHandle file = MailboxGetAdminFile();
    word status = MediaInitStatus(file, media);

    if (!*mediaTrans)
	*mediaTrans = MediaInitTransport(file);
    else
	UtilFixTwoChunkArraysInBlock(file, *mediaTrans);
    return status;
}
