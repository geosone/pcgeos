/*
 * messageInfo.c -- after messageInfo.asm: what an application or a
 * transport driver can ask of a message (the public mailbox.goh functions
 * with a MailboxMessage).  MailboxError is the result, ME_INVALID_MESSAGE
 * if the message is not (any more).
 */
#include "mailboxInt.h"
#include <string.h>
#include <geosdriver.h>

/* the size of the chunk after an lptr of the message */
static word ChunkSizeOf(optr ref, word lptr)
{
    return LMemGetChunkSize(ConstructOptr(OptrToHandle(ref), lptr));
}

MailboxError MailboxGetBodyMboxRefBlock(MailboxMessage msg,
					MemHandle *mboxRefHandle)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    word size;
    MemHandle mh;
    void *p;

    if (!d)
	return ME_INVALID_MESSAGE;
    if (!d->MMD_bodyRef) {
	MessageUnlock(ref);
	return ME_MESSAGE_BODY_INVALID;
    }
    size = ChunkSizeOf(ref, d->MMD_bodyRef);
    mh = MemAlloc(size ? size : 1, HF_SWAPABLE, HAF_STANDARD);
    if (!mh) {
	MessageUnlock(ref);
	return ME_NOT_ENOUGH_MEMORY;
    }
    p = MemLock(mh);
    memcpy(p, MessageChunk(ref, d->MMD_bodyRef), size);
    MemUnlock(mh);
    *mboxRefHandle = mh;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxGetStorageType(MailboxMessage msg, MailboxStorage *storage)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    storage->MS_id = d->MMD_bodyStorageId;
    storage->MS_manuf = d->MMD_bodyStorageManuf;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxGetBodyFormat(MailboxMessage msg,
				  MailboxDataFormat *dataFormat)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    dataFormat->MDF_id = d->MMD_bodyFormatId;
    dataFormat->MDF_manuf = d->MMD_bodyFormatManuf;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxGetMessageFlags(MailboxMessage msg,
				    MailboxMessageFlags *flags)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    *flags = d->MMD_flags & MIMF_EXTERNAL;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxGetDestApp(MailboxMessage msg, GeodeToken *tokenBuf)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    memcpy(tokenBuf->GT_chars, d->MMD_destAppChars, 4);
    tokenBuf->GT_manufID = d->MMD_destAppManuf;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxGetStartBound(MailboxMessage msg, FileDateAndTime *dt)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    *dt = d->MMD_transWinOpen;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxGetEndBound(MailboxMessage msg, FileDateAndTime *dt)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    *dt = d->MMD_transWinClose;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxGetTransData(MailboxMessage msg, dword *transData)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    *transData = d->MMD_transData;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxSetTransData(MailboxMessage msg, dword transData)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    d->MMD_transData = transData;
    MessageDirty(ref);
    MessageUnlock(ref);
    UtilUpdateAdminFile();
    return ME_SUCCESS;
}

MailboxError MailboxGetTransport(MailboxMessage msg,
				 MailboxTransport *transport)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    transport->MT_id = d->MMD_transportId;
    transport->MT_manuf = d->MMD_transportManuf;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

MailboxError MailboxGetTransOption(MailboxMessage msg,
				   MailboxTransportOption *option)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    *option = d->MMD_transOption;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

/* the subject: its size with the null, the pointer; locks the message */
static MailboxError SubjectCommon(MailboxMessage msg, optr *ref,
				  const char **subject, word *size)
{
    MailboxMessageDesc *d = MessageLock(msg, ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    *subject = MessageChunk(*ref, d->MMD_subject);
    *size = (word) (strlen(*subject) + 1);
    return ME_SUCCESS;
}

/* the subject copied into a new chunk of an lmem block */
MailboxError MailboxGetSubjectLMem(MailboxMessage msg, MemHandle lmemBlock,
				   ChunkHandle *subjectChunk)
{
    optr ref;
    const char *s;
    word size;
    MailboxError e = SubjectCommon(msg, &ref, &s, &size);
    ChunkHandle ch;

    if (e)
	return e;
    MessageUnlock(ref);			/* the block may be the message's own */
    ch = LMemAlloc(lmemBlock, size);
    if (!ch)
	return ME_NOT_ENOUGH_MEMORY;
    SubjectCommon(msg, &ref, &s, &size);
    memcpy(LMemDerefHandles(lmemBlock, ch), s, size);
    MessageUnlock(ref);
    *subjectChunk = ch;
    return ME_SUCCESS;
}

MailboxError MailboxGetSubjectBlock(MailboxMessage msg, MemHandle *subjHandle)
{
    optr ref;
    const char *s;
    word size;
    MailboxError e = SubjectCommon(msg, &ref, &s, &size);
    MemHandle mh;

    if (e)
	return e;
    mh = MemAlloc(size, HF_SWAPABLE, HAF_STANDARD);
    if (!mh) {
	MessageUnlock(ref);
	return ME_NOT_ENOUGH_MEMORY;
    }
    memcpy(MemLock(mh), s, size);
    MemUnlock(mh);
    *subjHandle = mh;
    MessageUnlock(ref);
    return ME_SUCCESS;
}

/*
 * MIGetStealBodyCommon: the data driver gives an app-ref for the body
 * (DR_MBDD_GET_BODY: the driver stays loaded until MailboxDoneWithBody;
 * DR_MBDD_STEAL_BODY: the body is the caller's, the message has none).
 * *appRefBufSize is the size of the buffer, then the size of the reference.
 */
static MailboxError GetStealBody(MailboxMessage msg, word function,
				 void *appRefBuf, word *appRefBufSize)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    GeodeHandle gh;
    word mboxSize, appSize;
    MBDDBodyRefs refs;
    DriverRegs regs;
    DMapDriverInfo *info;
    MailboxError e;
    Boolean failed;

    if (!d)
	return ME_INVALID_MESSAGE;
    if (!d->MMD_bodyRef) {
	MessageUnlock(ref);
	return ME_MESSAGE_BODY_INVALID;
    }
    e = MessageLoadDataDriver((MailboxStorage) { d->MMD_bodyStorageId,
						 d->MMD_bodyStorageManuf },
			      &gh, &mboxSize, &appSize);
    if (e) {
	MessageUnlock(ref);
	return e;
    }
    if (appSize > *appRefBufSize) {
	MailboxFreeDriver(gh);
	MessageUnlock(ref);
	return ME_APP_REF_BUF_TOO_SMALL;
    }
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = appRefBuf;
    refs.MBDDBR_appRefLen = *appRefBufSize;
    refs.MBDDBR_mboxPtr = MessageChunk(ref, d->MMD_bodyRef);
    refs.MBDDBR_mboxRefLen = ChunkSizeOf(ref, d->MMD_bodyRef);
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = &refs;
    failed = DriverCall(&info->DMDI_common, function, &regs);
    if (failed) {
	MailboxFreeDriver(gh);
	MessageUnlock(ref);
	return (MailboxError) regs.DR_ax;
    }
    if (function == DR_MBDD_STEAL_BODY) {
	word body;

	MailboxFreeDriver(gh);
	d = MessageDesc(ref);
	d->MMD_flags |= MIMF_BODY_STOLEN;
	body = d->MMD_bodyRef;
	d->MMD_bodyRef = 0;
	LMemFree(ConstructOptr(OptrToHandle(ref), body));
	MessageDirty(ref);
	MessageUnlock(ref);
	UtilUpdateAdminFile();
    } else
	MessageUnlock(ref);
    *appRefBufSize = refs.MBDDBR_appRefLen;
    return ME_SUCCESS;
}

MailboxError MailboxGetBodyRef(MailboxMessage msg, void *appRefBuf,
			       word *appRefBufSize)
{
    return GetStealBody(msg, DR_MBDD_GET_BODY, appRefBuf, appRefBufSize);
}

MailboxError MailboxStealBody(MailboxMessage msg, void *appRefBuf,
			      word *appRefBufSize)
{
    return GetStealBody(msg, DR_MBDD_STEAL_BODY, appRefBuf, appRefBufSize);
}

/* the driver is told the app-ref is not used any more, and let go */
void MailboxDoneWithBody(MailboxMessage msg, const void *appRef,
			 word appRefSize)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    dword token;
    GeodeHandle gh;
    DriverRegs regs;
    DMapDriverInfo *info;

    (void) appRefSize;
    if (!d)
	return;
    token = MailboxMakeToken(d->MMD_bodyStorageId, d->MMD_bodyStorageManuf);
    MessageUnlock(ref);
    gh = DMapGetDriverHandle(AdminGetDataDriverMap(), token);
    if (!gh)
	return;
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = (void *) appRef;
    DriverCall(&info->DMDI_common, DR_MBDD_DONE_WITH_BODY, &regs);
    DMapUnload(AdminGetDataDriverMap(), token);
}

/*
 * MessageGetBodySize: the size of the message's body (the data driver
 * tells); FALSE if it cannot be told, *invalid if the message is bad.
 */
Boolean MessageGetBodySize(MailboxMessage msg, dword *size, Boolean *invalid)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    GeodeHandle gh;
    word mboxSize, appSize;
    DriverRegs regs;
    DMapDriverInfo *info;
    Boolean failed;

    *invalid = FALSE;
    if (!d)
	return FALSE;
    if (!d->MMD_bodyRef ||
	MessageLoadDataDriver((MailboxStorage) { d->MMD_bodyStorageId,
						 d->MMD_bodyStorageManuf },
			      &gh, &mboxSize, &appSize)) {
	MessageUnlock(ref);
	return FALSE;
    }
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = MessageChunk(ref, d->MMD_bodyRef);
    failed = DriverCall(&info->DMDI_common, DR_MBDD_BODY_SIZE, &regs);
    MailboxFreeDriver(gh);
    MessageUnlock(ref);
    if (failed) {
	*invalid = TRUE;
	return FALSE;
    }
    if ((dword) regs.DR_ax == (dword) -1)
	return FALSE;
    *size = (dword) regs.DR_ax;
    return TRUE;
}
