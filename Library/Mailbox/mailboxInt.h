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
#include <geosdriver.h>
#include <lmem.h>
#include <chunkarr.h>
#include <library.h>
#include <system.h>
#include <object.h>
#include <thread.h>
#include "mailboxTypes.h"
#include <dbase.h>
#include <hugearr.h>
#include <stddef.h>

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
extern void DMapFileChange(word changeType, DiskHandle disk, dword id);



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
/* ---------------------------------------------------------------------
 * Utils (Utils/): what the parts need first
 * ------------------------------------------------------------------- */

/* the directory of the admin file and the message bodies */
extern void MailboxChangeToMailboxDir(void);
extern void MailboxPushToMailboxDir(void);

/* ---------------------------------------------------------------------
 * Admin (Admin/): the administrative file
 * ------------------------------------------------------------------- */

#include <vm.h>

#define ADMIN_PROTO_MAJOR	1
#define ADMIN_PROTO_MINOR	0

/* the user IDs of the blocks of the admin file (for EC) */
enum {
    MBVMID_DRIVER_MAP = 1,
    MBVMID_MAP_BLOCK,
    MBVMID_MEDIA_STATUS,
    MBVMID_MEDIA_TRANSPORT,
    MBVMID_VM_STORE,
    MBVMID_OUTBOX_MEDIA,
    MBVMID_APP_TOKENS,
    MBVMID_OUTBOX_REASONS
};

/* the map block of the admin file: the handles of the other structures */
typedef struct {
    word	AMB_inbox;		/* queue handle for inbox */
    word	AMB_outbox;		/* queue handle for outbox */
    word	AMB_dataMap;		/* data driver map (in memory: new each
					 * session) */
    word	AMB_transMap;		/* transport driver map (idem) */
    word	AMB_media;		/* media status */
    word	AMB_mediaTrans;		/* media -> transport map */
    word	AMB_vmStore;		/* VM file record */
    word	AMB_nextTALID;		/* next transport address list ID */
    word	AMB_outboxMedia;	/* outbox medium/unit */
    word	AMB_appTokens;		/* inbox app token -> name */
    word	AMB_outboxReasons;	/* transmit failure reasons */
} AdminMapBlock;

#define TID_NUMBER		0x7fff	/* TalID: the number (bit 15: address
					 * index) */

/* the high byte of the reference count of a free element of an element array */
#define EA_FREE_ELEMENT	((sbyte) 0xff)

/* the names the library gives (UI/uiStrings.asm) */
#define MAILBOX_DIR_NAME		"MAILBOX"
#define MAILBOX_ADMIN_FILE_NAME		"Mbox Admin File"
#define MAILBOX_DATA_DRIVER_DIR		"MBDATA"
#define MAILBOX_TRANS_DRIVER_DIR	"MBTRANS"

#define ADMIN_FILE_UPDATE_DEFAULT_PERIOD	3
#define ADMIN_FILE_UPDATE_MIN_PERIOD		1
#define AUTO_DELIVERY_DEFAULT_TIMEOUT		30

/* the library's attach makes the semaphores of the wait for the file, its
 * detach frees them */
extern void AdminSemsInit(void);
extern void AdminSemsFree(void);
extern Boolean AdminInit(void);
extern void AdminExit(void);
extern VMFileHandle MailboxGetAdminFile(void);
/* the map block, locked (VMUnlock the handle); *dirty: VMDirty it */
extern AdminMapBlock *AdminLockMap(MemHandle *mh);
extern word AdminGetInbox(void);
extern word AdminGetOutbox(void);
extern DMapHandle AdminGetDataDriverMap(void);
extern DMapHandle AdminGetTransportDriverMap(void);
extern word AdminGetMediaStatusMap(void);
extern word AdminGetMediaTransportMap(void);
extern word AdminGetVMStore(void);
extern word AdminAllocTALID(void);
extern word AdminGetOutboxMedia(void);
extern word AdminGetAppTokens(void);
extern word AdminGetReasons(void);
extern word AdminGetAutoDeliveryTimeout(void);

/*
 * The parts that Admin starts and that are not ported yet (Admin/
 * adminInterim.c, "Port32: no X yet"): each returns what an empty
 * structure has, and goes when its layer comes.  VMStore's is replaced
 * first.
 */
extern word MediaInit(word *mediaTrans, word media);
extern word VMStoreInit(word vmStore);
extern word InboxCreate(word *appTokens);
extern word OutboxCreate(word *outboxMedia, word *outboxReasons);
extern void InboxInit(void);
extern void OutboxInit(void);
extern void AdminFixFile(void);

/* the protocols the drivers are asked for (mailbox.def, Internal/mbTrnsDr.h) */
#define MBDD_PROTO_MAJOR	(DRIVER_PROTO_MAJOR+1)
#define MBDD_PROTO_MINOR	(DRIVER_PROTO_MINOR+0)
#ifndef MBTD_PROTO_MAJOR
#define MBTD_PROTO_MAJOR	(DRIVER_PROTO_MAJOR+2)
#define MBTD_PROTO_MINOR	(DRIVER_PROTO_MINOR+0)
#endif

/* ---------------------------------------------------------------------
 * VMStore (VMStore/): the VM files that hold message bodies
 * ------------------------------------------------------------------- */

#define VMS_VM_HANDLE_SIZE	12	/* bytes of a VM block handle */
#define VMS_FIRST_HANDLE	32	/* start of the block table in the header */
#define VMS_ASSUMED_NUM_RES	50	/* blocks we assume for the other uses */
#define VMS_MAX_HEADER_SIZE	8192	/* biggest we'd like a header to get */
#define VMS_MAX_HANDLES \
    (((VMS_MAX_HEADER_SIZE - VMS_FIRST_HANDLE) / VMS_VM_HANDLE_SIZE) - \
     (VMS_ASSUMED_NUM_RES * 2) - 1)
#define VMS_DEFAULT_NUM_BLOCKS	64	/* blocks assumed when none is said */

#define MAILBOX_MESSAGES_NAME_TEMPLATE	"Messages \1"

extern void VMStoreExit(void);
extern VMFileHandle MailboxGetVMFile(word expectedNumBlocks, word *vmStatus);

/* Utils: the admin file onto the disk */
extern void UtilUpdateAdminFile(void);
typedef enum { UFDTF_SHORT_FORM, UFDTF_LONG_FORM, UFDTF_RETRY, UFDTF_SEND } UtilFormatDateTimeFormat;
extern char *UtilFormatDateTime(FileDateAndTime dt, UtilFormatDateTimeFormat fmt);

/* ---------------------------------------------------------------------
 * DBQ (DBQ/): queues of DB items in a VM file
 * ------------------------------------------------------------------- */

#define DBQ_NO_CLEANUP		0xffff
#define DBQ_NO_ADD_ROUTINE	0xffff
#define DBQ_MAGIC_NUMBER	0xadeb

/* the header of a queue: after the huge array's directory */
typedef struct GEOS_PACKED {
    HugeArrayDirectory	DBQH_meta;
    word		DBQH_itemSize;
    word		DBQH_cleanup;
    word		DBQH_addRoutine;
    word		DBQH_magic;
} DBQHeader;

/* the start of every item of a queue */
typedef struct {
    word	DBQD_refCount;
    word	DBQD_cleanup;	/* DBQ routine number, DBQ_NO_CLEANUP */
} DBQData;

/* the routines of a queue are named by numbers (they are stored in the VM
 * file; the asm used the library's entry numbers); the library registers
 * its routines under their numbers when it is attached */
typedef void (*DBQCleanupRoutine)(VMFileHandle file, DBGroupAndItem item);
typedef void (*DBQAddRoutine)(VMFileHandle file, VMBlockHandle queue,
			      DBGroupAndItem item);
extern void DBQRegisterRoutine(word number, void *routine);

/* TRUE to stop; cx/dx/bp/es of the asm are the enumData */
typedef Boolean (*DBQEnumCallback)(VMFileHandle file, DBGroupAndItem item,
				   void *enumData);

extern VMBlockHandle DBQCreate(VMFileHandle file, word itemSize, word cleanup,
			       word addRoutine);
extern DBGroupAndItem DBQAlloc(VMFileHandle file, VMBlockHandle queue);
extern void DBQAdd(VMFileHandle file, VMBlockHandle queue, DBGroupAndItem item);
extern Boolean DBQRemove(VMFileHandle file, VMBlockHandle queue,
			 DBGroupAndItem item);
extern void DBQFree(VMFileHandle file, DBGroupAndItem item);
extern DBGroupAndItem DBQGetItem(VMFileHandle file, VMBlockHandle queue,
				 dword index);
extern DBGroupAndItem DBQGetItemNoRef(VMFileHandle file, VMBlockHandle queue,
				      dword index);
extern Boolean DBQEnum(VMFileHandle file, VMBlockHandle queue,
		       DBQEnumCallback callback, void *enumData);
extern VMBlockHandle DBQMatch(VMFileHandle file, VMBlockHandle queue,
			      const void *buf, word size, word offset);
extern void DBQDestroy(VMFileHandle file, VMBlockHandle queue);
extern void DBQAddRef(VMFileHandle file, DBGroupAndItem item);
extern void DBQDelRef(VMFileHandle file, DBGroupAndItem item);
extern dword DBQGetCount(VMFileHandle file, VMBlockHandle queue);
extern Boolean DBQCheckMember(VMFileHandle file, VMBlockHandle queue,
			      DBGroupAndItem item);
extern Boolean DBQGetIndex(VMFileHandle file, VMBlockHandle queue,
			   DBGroupAndItem item, dword *index);
extern Boolean DBQCheckIsDBQ(VMFileHandle file, VMBlockHandle block);

#if ERROR_CHECK
extern void DBQCheckQueue(VMFileHandle file, VMBlockHandle queue);
extern void DBQCheckGroupAndItem(VMFileHandle file, DBGroupAndItem item);
#endif

/* ---------------------------------------------------------------------
 * Utils (Utils/)
 * ------------------------------------------------------------------- */

/* the capability of a data driver: it has a custom error string */
#define MBDC_CUSTOM_ERROR_STRING	0x0001
/* the data driver's function number (mbDataDr.def: the 15th after
 * DR_UNSUSPEND's successor, two apart); returns the string in DR_farPtr */
#define DR_MBDD_FIRST			8
#define DR_MBDD_GET_CUSTOM_ERROR_STRING	(DR_MBDD_FIRST + 2 * 14)


extern dword MailboxMakeToken(word id, word manuf);
extern Boolean MailboxLoadTransportDriverByToken(dword token,
				GeodeLoadError *error, GeodeHandle *driver);
extern Boolean MailboxLoadDataDriverByToken(dword token,
				GeodeLoadError *error, GeodeHandle *driver);
extern FileDateAndTime UtilGetFutureFileDateTime(word minutes, word hours);
extern const char *UtilLocateFilenameInPathname(const char *path, word *size);
extern ChunkHandle UtilCopyChunkWithHeader(MemHandle dest, optr source,
					   word header);
extern ChunkHandle UtilCopyChunk(MemHandle dest, optr source);
extern void UtilFixChunkArray(optr array);
extern void UtilFixOneChunkArrayInBlock(VMFileHandle file, VMBlockHandle block);
extern void UtilFixTwoChunkArraysInBlock(VMFileHandle file,
					 VMBlockHandle block);
extern void UtilFixHugeArray(VMFileHandle file, VMBlockHandle array);
extern void UtilNewDataDriver(const char *name, dword token, DMapHandle map);

/* ---------------------------------------------------------------------
 * Message (Message/): the messages in the inbox and the outbox
 * ------------------------------------------------------------------- */

/* the flags of MMD_flags: the external MailboxMessageFlags in the low byte */
#define MIMF_BODY_STOLEN		0x8000
#define MIMF_DELIVERED			0x4000
#define MIMF_NOTIFIED			0x2000
#define MIMF_NOTIFIED_TRANS_WIN_OPEN	0x1000
#define MIMF_NOTIFIED_TRANS_WIN_CLOSE	0x0800
#define MIMF_APPLICATION_NOTIFIED	0x0400
#define MIMF_EXTERNAL			0x00ff

#define TID_ADDR_INDEX			0x8000
#define MITA_NIL			0xffff

/*
 * A message: a DB item of the admin file.  The item is a chunk of an lmem
 * block; the lptrs are chunks of that block (the subject, the body
 * reference, the address array).  The layout is the asm's (16-bit lptrs,
 * packed).
 */
typedef struct GEOS_PACKED {
    DBQData	MMD_dbqData;
    word	MMD_subject;
    word	MMD_bodyStorageId;
    word	MMD_bodyStorageManuf;
    word	MMD_bodyFormatId;
    word	MMD_bodyFormatManuf;
    word	MMD_bodyRef;
    byte	MMD_destAppChars[4];
    word	MMD_destAppManuf;
    word	MMD_flags;
    word	MMD_transportId;
    word	MMD_transportManuf;
    word	MMD_transOption;
    word	MMD_transAddrs;
    dword	MMD_transData;
    dword	MMD_transWinOpen;
    dword	MMD_transWinClose;
    dword	MMD_registered;
} MailboxMessageDesc;

/* one address of a message in the MMD_transAddrs array */
typedef struct GEOS_PACKED {
    word	MITA_addrList;
    word	MITA_reason;
    word	MITA_next;
    byte	MITA_flags;		/* MTF_STATE (3 bits), MTF_DUP, MTF_TRIES */
    word	MITA_medium;
    word	MITA_opaqueLen;
    /* MITA_opaqueLen bytes follow, then the null-terminated user text */
} MailboxInternalTransAddr;

#define MAS_SENT	0
#define MAS_EXISTS	1
#define MAS_QUEUED	2
#define MAS_PREPARING	3
#define MAS_READY	4
#define MAS_SENDING	5
/* MITA_flags: the state in bits 5-7 (a MailboxTransFlags record), the
 * duplicate bit 4, the tries 0-3 */
#define MTF_STATE_SHIFT	5
#define MTF_STATE_MASK	0xe0
#define MTF_DUP_BIT	0x10
#define MTF_TRIES_MASK	0x0f
#define MTF_INFINITY	15
#define MTF_STATE(a)	((byte) ((a)->MITA_flags >> MTF_STATE_SHIFT))
#define MTF_SET_STATE(a, s) \
    ((a)->MITA_flags = (byte) (((a)->MITA_flags & ~MTF_STATE_MASK) | \
			       ((s) << MTF_STATE_SHIFT)))
#define MITA_OPAQUE(a)	((byte *) (a) + sizeof(MailboxInternalTransAddr))

/* the data drivers: the info table after the DMapDriverInfo, the functions */
typedef struct {
    DriverInfoStruct	MBDDI_common;
    dword		MBDDI_storage;
    word		MBDDI_capabilities;
    word		MBDDI_mboxRefSize;
    word		MBDDI_appRefSize;
} MBDDInfo;

#define DR_MBDD_STORE_BODY			(DR_MBDD_FIRST + 2 * 0)
#define DR_MBDD_READ_INITIALIZE			(DR_MBDD_FIRST + 2 * 1)
#define DR_MBDD_READ_NEXT_BLOCK			(DR_MBDD_FIRST + 2 * 2)
#define DR_MBDD_READ_COMPLETE			(DR_MBDD_FIRST + 2 * 3)
#define DR_MBDD_WRITE_INITIALIZE		(DR_MBDD_FIRST + 2 * 4)
#define DR_MBDD_WRITE_NEXT_BLOCK		(DR_MBDD_FIRST + 2 * 5)
#define DR_MBDD_WRITE_COMPLETE			(DR_MBDD_FIRST + 2 * 6)
#define DR_MBDD_DELETE_BODY			(DR_MBDD_FIRST + 2 * 7)
#define DR_MBDD_GET_BODY			(DR_MBDD_FIRST + 2 * 8)
#define DR_MBDD_STEAL_BODY			(DR_MBDD_FIRST + 2 * 9)
#define DR_MBDD_DONE_WITH_BODY			(DR_MBDD_FIRST + 2 * 10)
#define DR_MBDD_BODY_SIZE			(DR_MBDD_FIRST + 2 * 11)
#define DR_MBDD_WRITE_CANCEL			(DR_MBDD_FIRST + 2 * 12)
#define DR_MBDD_DONE_WITH_BODY_AND_DELETE	(DR_MBDD_FIRST + 2 * 13)
#define DR_MBDD_CHECK_INTEGRITY			(DR_MBDD_FIRST + 2 * 15)

/*
 * DR_MBDD_STORE_BODY (DR_farPtr = MBDDBodyRefs): the driver stores the
 * body of appRef and makes the reference in the chunk MBDDBR_mboxRef (the
 * chunk of the message's block, MBDDBR_mboxRefLen bytes: it may resize it
 * with LMemReAlloc); error: carry, DR_ax = MailboxError.
 * DR_MBDD_GET_BODY / DR_MBDD_STEAL_BODY: MBDDBR_mboxPtr is the reference,
 * the driver fills appRef (appRefLen bytes at most; set to the real size).
 * DR_MBDD_DELETE_BODY, DR_MBDD_CHECK_INTEGRITY: DR_farPtr = the reference,
 * DR_cx = its size.  DR_MBDD_DONE_WITH_BODY: DR_farPtr = the app-ref.
 */
typedef struct {
    void		*MBDDBR_appRef;
    word		MBDDBR_appRefLen;
    optr		MBDDBR_mboxRef;
    void		*MBDDBR_mboxPtr;
    word		MBDDBR_mboxRefLen;
    MailboxMessageFlags	MBDDBR_flags;
} MBDDBodyRefs;

/* the transport drivers: the info table, the functions it is asked here */
typedef struct {
    DriverInfoStruct	MBTDI_common;
    dword		MBTDI_transport;
    word		MBTDI_capabilities;
    word		MBTDI_maxAddressSize;
} MBTDInfoC;

#define DR_MBTD_FIRST			8
#define DR_MBTD_GET_ADDRESS_CONTROLLER	DR_MBTD_FIRST
#define DR_MBTD_CHOOSE_FORMAT		20
#define DR_MBTD_DELETE			32
#define DR_MBTD_RETRIEVE_MESSAGES	34
#define MBTC_MESSAGE_RETRIEVE		0x4000
#define MBTC_CAN_RESTORE_TRANSACTION	0x0010

/* the numbers of the DBQ routines of the message queues */
#define MBDBQR_MESSAGE_CLEANUP		1
#define MESSAGE_ADDR_NO_ELEMENT		0xffff

extern void MessageRegisterDBQRoutines(void);
extern VMBlockHandle MessageCreateQueue(word addRoutine);
extern void MessageCleanup(VMFileHandle file, DBGroupAndItem item);
extern MailboxMessageDesc *MessageLock(MailboxMessage msg, optr *ref);
#define MessageDesc(ref)	((MailboxMessageDesc *) LMemDeref(ref))
#define MessageChunk(ref, lptr)	LMemDeref(ConstructOptr(OptrToHandle(ref), lptr))
extern void MessageDirty(optr ref);
extern void MessageUnlock(optr ref);
extern Boolean MessageCheckIfValid(MailboxMessage msg);
extern Boolean MessageCheckBodyIntegrity(MailboxMessage msg);
extern MailboxError MessageLoadDataDriver(MailboxStorage storage,
		GeodeHandle *driver, word *mboxRefSize, word *appRefSize);
typedef Boolean MessageAddrCallback(MailboxInternalTransAddr *addr,
				    optr addrArray, optr msg, void *data);
extern Boolean MessageAddrEnum(MailboxMessage msg, MessageAddrCallback *cb,
			       void *data);
extern Boolean MessageStoreAddress(optr msg, const MailboxTransAddr *addr,
				   word medium);
extern MailboxError MailboxGetTransOption(MailboxMessage msg,
					  MailboxTransportOption *option);
extern void MessageStoreFree(MailboxMessage msg);
extern void MUCleanupDeleteBody(optr msg);

/* what the layers above (Inbox, Outbox, Main) give; interim for now */
extern MailboxError InboxStoreAddresses(optr msg, const MailboxTransAddr *a,
					word num, word option);
extern MailboxError OutboxStoreAddresses(optr msg, const MailboxTransAddr *a,
					 word num, word option);
extern void OutboxCleanupAddresses(optr msg, optr addrArray);
/* the application object: one way for every message to it (flags:
 * MAPP_FORCE_QUEUE, MAPP_CALL; the result of a call is its first return
 * value) */
#define MAPP_FORCE_QUEUE	1
#define MAPP_CALL		2
extern dword MailboxAppMessage(word message, dword cx, dword dx, dword bp,
			       word flags);
static inline void UtilForceQueueMailboxApp(word message, MailboxMessage msg)
{
    MailboxAppMessage(message, msg >> 16, msg & 0xffff, 0, MAPP_FORCE_QUEUE);
}

/* ---------------------------------------------------------------------
 * Media (Media/): which media (cable, modem, network ...) exist and are
 * connected, and which transports work with them
 * ------------------------------------------------------------------- */

/* a medium unit as a block: the medium, the unit, its type */
typedef struct {
    MediumType		MMD_medium;
    word		MMD_unitSize;
    MediumUnitType	MMD_unitType;
    byte		MMD_unit[1];	/* MMD_unitSize bytes */
} MailboxMediumDesc;

/* the criteria by application (MDPT_BY_APP_TOKEN) */
typedef struct {
    GeodeToken	MDBAD_token;
} MailboxDisplayByAppData;

/* who a medium is connected to: the transport, the option, the address */
typedef struct {
    MailboxTransport	MDBTD_transport;
    word		MDBTD_transOption;
    MediumType		MDBTD_medium;
    word		MDBTD_addrSize;
    byte		MDBTD_addr[1];
} MailboxDisplayByTransportData;

typedef struct {
    MailboxTransport	MDBMD_transport;
    word		MDBMD_transOption;
    MailboxMediumDesc	MDBMD_medium;
} MailboxDisplayByMediumData;

/* the status of a medium unit in the status map (an array of these) */
#define MSF_AVAILABLE		0x80
#define MSF_CONNECTED		0x40
#define MSF_CONNECT_COUNT	0x07

typedef struct GEOS_PACKED {
    word	MSE_mediumId;
    word	MSE_mediumManuf;
    word	MSE_addrs;		/* chunk of the first MediaConnectedData */
    byte	MSE_flags;
    word	MSE_reason;		/* chunk of the reason text */
    byte	MSE_unitType;
    /* the unit data follow */
} MediaStatusElement;
#define MSE_UNIT_DATA(e)	((byte *) (e) + sizeof(MediaStatusElement))

typedef struct GEOS_PACKED {
    word	MCD_next;
    byte	MCD_data[1];		/* a MailboxDisplayByTransportData */
} MediaConnectedData;

/* the transport map: the media each transport works with (kept for the UI) */
typedef struct GEOS_PACKED {
    LMemBlockHeader	MTH_meta;
    byte		MTH_sendUpdate;
    word		MTH_allCaps;
} MediaTransportHeader;
typedef struct GEOS_PACKED {
    RefElementHeader	MTE_meta;
    word		MTE_transportId;
    word		MTE_transportManuf;
    word		MTE_transOption;
    word		MTE_formats;
} MediaTransportElement;

extern word MediaInit(word *mediaTrans, word media);
extern void MediaNotifyMediumAvailable(MediumType medium, dword unitNum,
				       MediumUnitType unitType);
extern void MediaNotifyMediumNotAvailable(MediumType medium, dword unitNum,
					  MediumUnitType unitType);
extern void MediaNotifyMediumConnected(MediumType medium, dword unitNum,
				       MediumUnitType unitType);
extern void MediaNotifyMediumNotConnected(MediumType medium, dword unitNum,
					  MediumUnitType unitType);
extern Boolean MediaCheckMediumAvailableByPtr(const MailboxMediumDesc *m);
extern void MediaRecordConnectionAddress(
		const MailboxDisplayByMediumData *medium,
		const MailboxDisplayByTransportData *transport);
extern Boolean MediaCheckConnectable(const MailboxMediumDesc *medium,
				     MailboxTransport transport,
				     word transOption, const void *addr,
				     word addrSize);
extern ChunkHandle MediaGetReason(const MailboxMediumDesc *medium,
				  MemHandle lmemBlock);
extern Boolean MailboxCheckMediumAvailable(MediumType mediumType, word unitNum,
					   MediumUnitType unitType);
extern Boolean MailboxCheckMediumConnected(MediumType mediumType, word unitNum,
					   MediumUnitType unitType);
extern word MailboxGetFirstMediumUnit(MediumType mediumType,
				      MediumUnitType *unitType);

/* what the layers above give (Outbox, Main, the transport map): interim */
extern void MediaTransportNewMedium(MediumType medium);
extern void OutboxNotifyMediumAvailable(const MailboxMediumDesc *unit);
extern void OutboxNotifyMediumConnected(const MailboxMediumDesc *unit);
/* The file change callbacks (Utils/utilsCode.c): registered by the parts that
 * want to know (a new driver, a new application); the application object
 * (UI/uiApplication.goc) calls them for every change of the GCN list
 * GCNSLT_FILE_SYSTEM, a batch item by item (the asm: MSG_MA_REGISTER_FILE_CHANGE
 * and MANotifyFileChange).  changeType is a FileChangeNotificationType
 * (never FCNT_BATCH), id the ID of the affected file or the directory it is
 * in, for FCNT_ADD_SP_DIRECTORY disk is the standard path. */
typedef void (*UtilFileChangeFn)(word changeType, DiskHandle disk, dword id);
extern void UtilRegisterFileChangeCallback(UtilFileChangeFn fn);
extern void UtilNotifyFileChange(word changeType, DiskHandle disk, dword id);
/* the FileChangeNotificationType values the parts use (gcnlist.goh; that file
 * is not a C header) */
#define MB_FCNT_CREATE			0
#define MB_FCNT_ADD_SP_DIRECTORY	9

extern void OutboxNotifyMediumNotConnected(const MailboxMediumDesc *unit);
static inline void UtilSendToMailboxApp(word message)
{
    MailboxAppMessage(message, 0, 0, 0, 0);
}

/* the EC errors and warnings of the library's parts */
enum {
    MAILBOX_ERROR_BASE = 0x7200,
    INVALID_DMAP_HANDLE,
    DMAP_TOO_MANY_MAPS,
    DMAP_UNLOAD_NOT_LOADED,
    MAILBOX_OUT_OF_MEMORY,
    CANNOT_REGISTER_ERROR_FOR_UNKNOWN_DRIVER,
    COULD_NOT_LOAD_DRIVER_FROM_XIP_IMAGE,
    UNABLE_TO_CREATE_MAILBOX_DIRECTORY,
    ADMIN_FILE_NOT_OPEN_YET,
    ADMIN_MAP_BLOCK_NOT_VALID,
    UNABLE_TO_SET_ADMIN_FILE_PROTOCOL,
    MAILBOX_CANNOT_OPEN_ADMIN_FILE,
    MAILBOX_CANNOT_OPEN_OR_DELETE_ADMIN_FILE,
    ADMIN_FILE_HAS_NO_PROTOCOL,
    ADMIN_FILE_HAS_LATER_MAJOR_PROTOCOL,
    ADMIN_FILE_HAS_LATER_MINOR_PROTOCOL,
    VM_STORE_MAP_NOT_FIRST_CHUNK,
    VM_STORE_HANDLE_INVALID,
    ASKED_FOR_NAME_OF_VM_FILE_NOT_OPENED_BY_US,
    DONE_WITH_VM_FILE_NOT_OPENED_BY_US,
    OPEN_VM_FILE_NOT_OPENED_BY_US,
    UNABLE_TO_OPEN_EXISTING_VMSTORE_FILE,
    UNABLE_TO_CREATE_VMSTORE_FILE,
    UNABLE_TO_DELETE_EXISTING_BAD_VMSTORE_FILE,
    UNABLE_TO_DELETE_EMPTY_VMSTORE_FILE,
    MISSING_CALL_TO_MailboxDoneWithVMFile,
    ADMIN_FILE_CANT_BE_UPDATED,
    DBQ_REF_COUNT_OVERFLOW,
    DBQ_REF_COUNT_UNDERFLOW,
    INVALID_DBQ_HANDLE,
    NOT_A_DBQ,
    COMPARISON_OFFSET_BEYOND_BOUNDS_OF_ITEM,
    ITEM_TOO_SMALL_FOR_COMPLETE_COMPARISON,
    DBQ_ROUTINE_NOT_REGISTERED,
    UNABLE_TO_LOAD_DATA_DRIVER,
    INVALID_START_TIME,
    INVALID_END_TIME,
    INVALID_MESSAGE_FLAGS,
    INVALID_MESSAGE_PRIORITY,
    INVALID_DELIVERY_VERB,
    MESSAGE_SUBJECT_TOO_LONG,
    MAILBOX_MESSAGE_BLOCK_NOT_VM,
    MAILBOX_NULL_BODY_REF,
    MEDIA_STATUS_MAP_NOT_FIRST_CHUNK,
    MEDIA_STATUS_MAP_INVALID,
    MEDIA_TRANSPORT_MEDIA_MAP_NOT_FIRST_CHUNK,
    MEDIA_TRANSPORT_MAP_NOT_SECOND_CHUNK,
    MUT_ANY_NOT_ALLOWED_WHEN_NOTIFYING_ABOUT_MEDIA_STATUS,
    UNKNOWN_MEDIUM_UNIT_TYPE,
    INCONSISTENT_UNIT_TYPES_FOR_MEDIUM,
    CONNECT_COUNT_OVERFLOW,
    UNABLE_TO_ALLOCATE_UNIT_DATA_BLOCK,
    ATTEMPTING_TO_RECORD_ADDRESS_FOR_NON_EXISTENT_UNIT,
    RECORDING_ADDRESS_FOR_NON_CONNECTED_UNIT,
    MESN_MEDIUM_CONNECTED_RECEIVED_WHEN_MEDIUM_NOT_AVAILABLE,
    MESN_MEDIUM_NOT_CONNECTED_RECEIVED_WHEN_MEDIUM_NOT_YET_CONNECTED_OR_AVAILABLE,
    CURRENT_THREAD_HAS_NO_THREAD_DATA,
    MULTIPLE_ACK_ODS_FOR_THREAD,
    PROGRESS_SETUP_FOR_INVALID_TRANSPORT_MEDIUM_COMBO,
    DIALOG_NOT_FOUND,
    ADDRESS_CONTROL_REF_COUNT_ZERO,
    VALID_STATE_FLAG_NEITHER_TRUE_NOR_FALSE,
    HOW_CAN_MEDIA_TRANSPORT_BE_INVALID,
    MESSAGE_LIST_SUBCLASS_MUST_INTERCEPT_THIS,
    MESSAGE_LIST_HAS_NO_ARRAY,
    TITLE_STRING_MUST_BE_PROVIDED_BY_SUBCLASS,
    UNKNOWN_CONTROL_PANEL_SUBCLASS,
    DUPLICATE_SET_MESSAGE,
    THREAD_DATA_TOO_SMALL,
    MAILBOX_CLIENT_THREADS_UNDERFLOW,
    UNKNOWN_MAILBOX_NOTIFICATION,
    UNKNOWN_MEDIUM_NOTIFICATION,
    MAILBOX_ADMIN_FILE_NOT_OPENED,
    INBOX_APP_TOKEN_MAP_NOT_FIRST_CHUNK,
    INBOX_APP_NAME_ARRAY_NOT_SECOND_CHUNK,
    OUTBOX_MEDIUM_TRANSPORT_MAP_NOT_FIRST_CHUNK,
    OUTBOX_MEDIUM_UNIT_ARRAY_NOT_SECOND_CHUNK,
    OUTBOX_REASON_MAP_NOT_FIRST_CHUNK,
    OUTBOX_REASON_MAP_INVALID,
    OUTBOX_MEDIA_MAP_INVALID,
    OUTBOX_INVALID_REASON_TOKEN,
    INVALID_OUTBOX_MEDIUM_TOKEN,
    MEDIUM_AND_TRANSPORT_NOT_IN_OMTP_ARRAY,
    ADDRESSES_USE_DIFFERENT_MEDIUM,
    NO_MESSAGE_ADDRESS_MARKED_WITH_GIVEN_ID,
    NEW_ADDRESS_IS_ALREADY_MARKED,
    INVALID_DUPLICATE_ADDR_LIST,
    CANNOT_CHANGE_SIGNIFICANT_ADDRESS_BYTES,
    DS_DI_NOT_DATA_FOR_CURRENT_THREAD,
    MUST_HAVE_AT_LEAST_ONE_MARKED_ADDRESS,
    ALL_ADDRESSES_MUST_BE_FOR_SAME_TRANSPORT_AND_MEDIUM,
    INVALID_ADDRESS_NUMBER,
    OVERWRITING_EXISTING_ADDRESS_MARK,
    ALL_DUPLICATES_NOT_MARKED_THE_SAME,
    TRANSMIT_THREAD_DATA_HAS_VANISHED,
    SENDABLE_MESSAGE_REMAINS_ON_QUEUE,
    TRANSMIT_THREAD_STARTED_WITH_NOTHING_TO_DO,
    NO_MESSAGES_LEFT_TO_SEND,
    FIRST_MESSAGE_HAS_NO_XMIT_ADDR,
    MESSAGE_NOT_READY_FOR_SENDING,
    DUP_ADDRESS_SENT_BEFORE_ORIGINAL,
    WHY_IS_ADDR_LIST_NON_ZERO_WHEN_ADDRESS_HAS_BEEN_SENT,
    MEDIA_TRANSPORT_MAP_INVALID,
    FAILED_TO_GET_FORMATS_FROM_PICKY_DRIVER,
    I_DONT_KNOW_WHAT_THE_CURRENT_PAGE_IS,
    UNKNOWN_SOURCE_FOR_TRANSPORT_SELECTED,
    INVALID_TRANSPORT_SELECTED,
    NO_DATA_TYPES_SET_FOR_SEND_CONTROL,
    REQUEST_FOR_INVALID_CONTENTS_MONIKER,
    INVALID_CONTENTS_INDEX_SET,
    INVALID_TRANSACTION_HANDLE,
    INVALID_MSC_CONTEXT,
    MESSAGE_TO_REPLY_TO_DOESNT_HAVE_EXACTLY_ONE_ADDR,
    HOW_CAN_TRANSPORT_DRIVER_BE_INVALID,
    UNABLE_TO_LOAD_TRANSPORT_DRIVER_WHEN_ADDING_MEDIUM,
    ASKED_FOR_FORMATS_OF_UNKNOWN_TRANSPORT
};

/* ---------------------------------------------------------------------
 * Main (mainThread.c, mainLibrary.c, mainNotify.c, mainProcess.goc):
 * the transmit and receive threads, the library entry, the notifications
 * from the system and the process class.
 * ------------------------------------------------------------------- */

/* mailboxMain.def: MainThreadData */
typedef enum {
    MTT_TRANSMIT,
    MTT_RECEIVE
} MainThreadType;

typedef struct {
    optr		AD_OD;
    Message		AD_message;
} MailboxActionDescriptor;

/* the data of a thread; an Inbox or Outbox thread data starts with this */
typedef struct {
    ThreadHandle		MTD_thread;
    word			MTD_gen;
    MailboxTransport		MTD_transport;
    MailboxTransportOption	MTD_transOption;
    optr			MTD_progress;	/* persistent progress box */
    word			*MTD_cancelFlag;
    MailboxActionDescriptor	MTD_cancelAction;
    optr			MTD_ackOD;
    word			MTD_ackID;
    MainThreadType		MTD_type;
} MainThreadData;

extern void MainThreadsInit(void);
extern void MainThreadsExit(void);
/* the table is locked from MainThreadLock (and by the Find, Enum calls)
 * to MainThreadUnlock; Create and Destroy want it locked */
extern void MainThreadLock(void);
extern void MainThreadUnlock(void);
extern MainThreadData *MainThreadCreate(ThreadHandle thread,
					MainThreadType type, word size);
/* the Find and Enum calls leave the table locked, found or not */
extern MainThreadData *MainThreadFindByHandle(ThreadHandle thread);
extern MainThreadData *MainThreadFindCurrentThread(void);
/* frees the data and unlocks; the acknowledge to send comes back */
extern void MainThreadDestroy(MainThreadData *d, word *ackID, optr *ackOD);
extern Boolean MainThreadEnum(Boolean (*callback)(MainThreadData *d, void *data),
			   void *data);
extern void MainThreadCancel(MainThreadData *d, word value, word ackID,
			     optr ackOD);
extern Boolean MainThreadCheckForThreads(void);

/* mainLibrary.c: the count of the threads of the clients */
extern word mainClientThreads;
extern Boolean MainClientThreadEvent(LibraryCallType ty, GeodeHandle client);
extern Boolean MainLibraryEntry(LibraryCallType ty, GeodeHandle client,
				Boolean ownProcess);
/* MSG_MA_HAVE_CLIENTS_AGAIN, MSG_MA_CLIENTS_ALL_GONE to the application
 * (MAM_HAVE_CLIENTS_AGAIN, MAM_CLIENTS_ALL_GONE) */
extern void MainTellApp(Boolean haveClients);

/* mainNotify.c: what the process does with a notification */
typedef struct {
    word		MNP_notification;
    MediumType		MNP_medium;
    dword		MNP_unit;	/* or the handle of its block */
    byte		MNP_unitType;
} MediumNotifyParams;

/* MSG_MP_SEND_MESSAGE_AVAILABLE_NOTIFICATION (the Inbox) */
typedef struct {
    GeodeToken		SMANP_destApp;
    MailboxMessage	SMANP_message;
    Boolean		SMANP_ifLoaded;
} SendMsgAvailableNotifParams;

typedef struct {
    word		MBNP_notification;
    dword		MBNP_ax;
    dword		MBNP_bx;
    dword		MBNP_cx;
    dword		MBNP_dx;
} MailboxNotifyParams;

extern void MainMailboxNotify(SysSubsystemType subsys,
			      SysNotificationType notif,
			      dword w1, dword w2, dword w3, dword w4);
extern void MainMediumNotify(SysSubsystemType subsys,
			     SysNotificationType notif,
			     dword w1, dword w2, dword w3, dword w4);
extern void MainMailboxNotifyDispatch(const MailboxNotifyParams *p);
extern void MainMediumNotifyDispatch(const MediumNotifyParams *p);
/* mainProcess.goc: queue the parameters to the process thread */
extern void MainQueueNotify(Boolean medium, const void *params, word size);

/* the Inbox's reactions (Port32: no Inbox yet) */
extern void InboxNotifyAppLoaded(dword ax, dword bx, dword cx, dword dx);
extern void InboxNotifyAppNotLoaded(dword ax, dword bx, dword cx, dword dx);
extern void InboxNotifyNewForegroundApp(dword ax, dword bx, dword cx,
					dword dx);
extern void InboxNotifyNewIACPBinding(dword ax, dword bx, dword cx, dword dx);
extern void InboxNotifyRemoveIACPBinding(dword ax, dword bx, dword cx,
					 dword dx);
/* the Outbox: a thread that is cancelled (Port32: no Outbox yet) */
extern void OutboxThreadCancel(MainThreadData *d);
/* the progress box of a thread (UI layer; Port32: no UI yet) */
extern void MainProgressBoxRemove(optr progress);
extern optr MailboxAppObject(void);

/* ---------------------------------------------------------------------
 * Inbox (Inbox/inbox*.c): the messages that arrive, the applications they
 * are for (the token array of the admin file), the threads that fetch
 * messages from a transport.
 * ------------------------------------------------------------------- */

/* the messages the Inbox sends to the application object (their numbers
 * are the UI layer's: MailboxAppMessage maps them to MSG_MA_*) */
typedef enum {
    MAM_NONE = 0,
    MAM_START_INBOX_CHECK_TIMER,	/* cx = seconds between checks */
    MAM_STOP_INBOX_CHECK_TIMER,
    MAM_START_NEXT_EVENT_TIMER,
    MAM_BOX_CHANGED,			/* cx:dx = message, bp = type/address */
    MAM_DISPLAY_INBOX_PANEL,		/* cx = MDPT_*, dx = block */
    MAM_MESSAGE_NOTIFICATION_DONE,	/* cx:dx = message */
    MAM_MESSAGE_NOTIFICATION_NOT_HANDLED,
    MAM_REBUILD_INBOX_APP_LIST
} MailboxAppMsg;
/* mailboxUI.def: MAChangeType and MABoxChange (the type in bits 13-15, the
 * outbox bit 12, the address number in 0-11) */
#define MACT_REMOVED		0
#define MACT_EXISTS		1
#define MACT_QUEUED		2
#define MACT_PREPARING		3
#define MACT_READY		4
#define MACT_SENDING		5
#define MABC_OUTBOX		0x1000
#define MABC_ALL		0x0fff
#define MABC_MAKE(type, outbox, addr) \
    ((word) (((type) << 13) | ((outbox) ? MABC_OUTBOX : 0) | ((addr) & 0x0fff)))

/* (iacp.goh, a goh) */
#ifndef IACPSM_USER_INTERACTIBLE
#define IACPSM_USER_INTERACTIBLE	2
#define IACPSF_MAILBOX_DONT_NOTIFY_USER	0x40
#endif
#define IAF_DONT_QUERY_IF_FOREGROUND		0x80
#define IAF_IS_ALIAS				0x40
#define IAF_DONT_TRY_TO_LOCATE_SERVER_AGAIN	0x20
#define IAD_UNKNOWN				0xffff
#define INBOX_CHECK_DEFAULT_PERIOD		10
#define INBOX_CHECK_MIN_PERIOD			1
#define INBOX_RETRIEVE_STACK_SIZE		1024

/* an element of the token array (first chunk of the token block; the
 * second is the name array of the applications) */
typedef struct GEOS_PACKED {
    RefElementHeader	IAD_meta;
    byte		IAD_flags;
    GeodeToken		IAD_token;
    word		IAD_nameRef;	/* the name, or the real token if an alias */
} InboxAppData;

/* a thread that receives (the Main data and what it fetches for) */
typedef struct {
    MainThreadData	ITD_meta;
    MediumType		ITD_medium;
} InboxThreadData;

extern word InboxCreate(word *appTokens);
extern void InboxInit(void);
extern void InboxExit(void);
extern void InboxFix(void);
extern void InboxMessageAdded(VMFileHandle file, VMBlockHandle queue,
			      DBGroupAndItem item);
extern void InboxRetargetMessage(MailboxMessage msg, const GeodeToken *app);
extern void IRMessageRemoved(MailboxMessage msg);
extern void IRNotifyDestApp(MailboxMessage msg);
extern GeodeToken inboxFocusApp;
extern word inboxNumFirstClassMessages;

extern word IATGetAppsWithMessages(GeodeToken *tokens, word max);
extern Boolean MessageGetBodySize(MailboxMessage msg, dword *size, Boolean *invalid);
extern Boolean IATFindTokenInArray(const GeodeToken *token, word *element);
extern word IATEnsureTokenExists(const GeodeToken *token);
extern Boolean IATGetAppName(const GeodeToken *token, char *name, word size);
extern Boolean IATUpdateTokenInArray(word element);
extern void IATRebuildDirTree(StandardPath sp);
extern void IATMarkAllRescan(void);
/* Inbox: a change of the file system (Utils registry, below) */
extern void InboxNotifyFileChange(word changeType, DiskHandle disk, dword id);
extern void IRSendRebuild(void);		/* the list of the UI layer */
extern word IATAddReference(const GeodeToken *token, byte *flags, word *element,
			     Boolean *newOne);
extern Boolean IATResolveAlias(word element, GeodeToken *real);
extern Boolean IATReleaseReference(word element);
/* mainProcess.goc: MSG_MP_SEND_MESSAGE_AVAILABLE_NOTIFICATION, queued */
extern void MainQueueSendAvailable(const SendMsgAvailableNotifParams *p);
#define MBDBQR_INBOX_ADD	2

extern void MailboxRetrieveMessages(MailboxTransport transport,
				    MediumType medium, word transOption);
extern void MailboxUnregisterReceiptThread(void);
/* mainProcess.goc: the geode that owns the threads */
extern GeodeHandle MainOwner(void);
extern MemHandle InboxLocateServer(const GeodeToken *token);
extern void MainProgressBoxSetup(optr box, ThreadHandle thread, word gen);

/* ---------------------------------------------------------------------
 * Outbox (Outbox/outbox*.c): the messages to send; which medium and
 * transport each address needs (the outbox media array), why a message
 * waits (the reasons), the threads that transmit.
 * ------------------------------------------------------------------- */

#define MBTC_REPORTS_PROGRESS		0x8000
#define MBTC_PREPARATION_NEEDS_FEEDBACK	0x2000
#define MBTC_CAN_SEND_QUICK_MESSAGE	0x1000
#define MBTC_CAN_SEND_FILE		0x0800
#define MBTC_CAN_SEND_CLIPBOARD		0x0400
#define MBTC_SINGLE_MESSAGE		0x0100
#define MBTC_PICKY			0x0080
#define MBTC_CAN_PREPARE_WHILE_CONNECTED 0x0040

#define DR_MBTD_CHECK_MEDIUM			22
#define DR_MBTD_GET_MAX_ADDRESS_SIZE		24
#define DR_MBTD_CHECK_MEDIUM_CONNECTION		26
#define DR_MBTD_GET_ADDRESS_MEDIUM		28
#define DR_MBTD_GET_MEDIUM_PARAMS		30

/* MBTDMediumMapArgs (DR_farPtr): DR_MBTD_GET_ADDRESS_MEDIUM gets the
 * address and the option, gives the medium and the unit (a MUT_INT value
 * or the handle of a block the caller frees); the carry is set if the
 * address is invalid */
typedef struct {
    MediumType		MBTDMMA_medium;
    dword		MBTDMMA_unit;
    MediumUnitType	MBTDMMA_unitType;
    word		MBTDMMA_transOption;
    word		MBTDMMA_transAddrLen;
    void		*MBTDMMA_transAddr;
} MBTDMediumMapArgs;


/* the messages to the application object (appended to MailboxAppMsg:
 * MAM_* in the Inbox section is the first part of the numbers) */
enum {
    MAM_REBUILD_OUTBOX_TRANSPORT_LIST = 100,
    MAM_OUTBOX_CONFIRMATION,		/* cx:dx = message, bp = addr list */
    MAM_OUTBOX_SENDABLE_CONFIRMATION,
    MAM_DISPLAY_OUTBOX_PANEL,		/* cx = MDPT_*, dx = block */
    MAM_NOTIFY_UNSENDABLE,		/* cx:dx = message (the receiver frees its
				 * reference), bp = talID << 16 | MBS_* */
    MAM_NEW_TRANSPORT,			/* the lists of the transports are out of date */
    MAM_MESSAGE_RETRIEVAL_POSSIBLE,	/* the inbox panel can fetch now */
    MAM_NEW_POOF_MESSAGE_POSSIBLE,	/* the outbox panel can send quick messages */
    MAM_RECALC_NEXT_EVENT_TIMER,
    MAM_START_ADMIN_FILE_UPDATE_TIMER,	/* cx = ticks between updates */
    MAM_STOP_ADMIN_FILE_UPDATE_TIMER,
    MAM_UPDATE_ADMIN_FILE_URGENT,	/* the retry of a failed update */
    MAM_INBOX_NOTIFY_TRANS_WIN_CLOSE,	/* cx:dx = message (a reference of it) */
    MAM_OUTBOX_NOTIFY_TRANS_WIN_OPEN,	/* cx:dx = message, bp = talID */
    MAM_OUTBOX_NOTIFY_TRANS_WIN_CLOSE,
    MAM_DISMISS_CONFIRM_BOXES,		/* cx:dx = message */
    MAM_HAVE_CLIENTS_AGAIN,		/* a client thread is there (detaching: wait) */
    MAM_CLIENTS_ALL_GONE
};
#define MDPT_BY_MEDIUM		0
#define MDPT_BY_TRANSPORT	1
#define MDPT_ALL		2	/* no criteria: all messages of the queue */
#define MDPT_BY_APP_TOKEN	3

/* the lists of messages that the panels show (UI/uiMessageList.goc): one
 * element for each message and address */
typedef struct {
    MailboxMessage	MLM_message;
    word		MLM_address;
    MailboxTransport	MLM_transport;
    word		MLM_medium;
    dword		MLM_registered;	/* a FileDateAndTime, the time high */
    byte		MLM_state;
    byte		MLM_priority;
} MLMessage;

/* the transport map of the outbox: the pairs there are messages for */


/* the outbox media array: the pairs of medium and transport the messages
 * need, and the units of the media (elements of the second array) */
typedef struct GEOS_PACKED {
    RefElementHeader	OMTP_meta;
    MediumType		OMTP_medium;
    word		OMTP_transportId;
    word		OMTP_transportManuf;
    word		OMTP_transOption;
} OutboxMTPair;

typedef struct {
    MainThreadData	OTD_meta;
    word		OTD_dbq;	/* the queue of messages being sent */
    word		OTD_medium;	/* the medium it uses (outbox media) */
    word		OTD_queuedID;	/* the TalID of the addresses queued */
    word		OTD_xmitID;	/* ... being sent */
    word		OTD_waiting;	/* blocked on OTD_mediaSem */
    SemaphoreHandle	OTD_mediaSem;
} OutboxThreadData;

#define OUTBOX_DEADLINE_EXTENSION	10

/* outboxMedia.c */
extern word OMRegister(MediumType medium, MediumUnitType unitType, dword unit,
		       MailboxTransport transport, word transOption);
extern void OMUnregister(MailboxTransport transport, word transOption,
			 word token);
extern MediumType OMGetMedium(word token);
/* the descriptor of the medium (the size is the real one); copied if it fits */
extern word OMGetMediumDesc(word token, MailboxMediumDesc *buf, word bufSize);
extern Boolean OMCompare(word token, const MailboxMediumDesc *medium);
extern Boolean OMCheckMediumAvailable(word token);
/* why the medium is not there (text to MBFree) */
extern char *ORGetMediumNotAvailReason(word medium);
extern Boolean OMCheckConnectable(word token, MailboxTransport transport,
				  word transOption, const void *addr,
				  word addrSize);
extern word OMGetSigAddrBytes(word token, MailboxTransport transport,
			      word transOption);
extern void OMSendRebuild(void);
extern void OutboxMediaInitRefCounts(void);
extern void OutboxMediaAddRefForMsg(MailboxMessage msg);
extern void OutboxMediaDecRefCounts(void);
/* the media a message has: take one reference less of each (a deleted
 * message) */
/* outboxReason.c (the text is copied) */
extern word ORStoreReason(const char *text);
extern char *OutboxGetReason(word token);	/* MBAlloc'ed text; MBFree it */
/* outboxInit.c */
extern void OutboxFix(void);
/* outboxRegister.c */
extern void OutboxMessageAdded(VMFileHandle file, VMBlockHandle queue,
			       DBGroupAndItem item);
extern void ORMarkAddresses(optr arr, word medium, word talID);
/* outboxUtils.c */
extern Boolean OUCompareAddresses(const MailboxInternalTransAddr *a,
				  const MailboxInternalTransAddr *b, word sigBytes);
extern Boolean OUFindNextAddr(MailboxMessage msg, word talID, word start,
			      word *found);
extern void OUUnmarkAddresses(MailboxMessage msg, word talID);
extern Boolean OUDeleteMessageIfNothingUnsent(MailboxMessage msg);
/* the addresses of the medium of the address (its index) are deleted */
extern void OUDeleteMessage(MailboxMessage msg, word addr);
/* outboxThread.c */
extern OutboxThreadData *OTCreateTransmitThread(word (*start)(word), word value);
extern OutboxThreadData *OTFindThread(MailboxTransport transport,
				      word transOption, word medium);
extern VMBlockHandle OTCreateQueue(void);
extern void OTExitThread(OutboxThreadData *d, word *ackID, optr *ackOD);
extern word *MailboxGetCancelFlag(void);
extern void MailboxSetCancelAction(optr dest, Message message);
extern void OTMaybeWakeup(OutboxThreadData *d);
/* the strings of the library (UI/uiStrings.asm; Port32: English only
 * until the strings come with the UI layer) */
typedef enum {
    MBS_SENT_UPON_REQUEST,
    MBS_MEDIUM_NOT_AVAILABLE,
    MBS_MEDIUM_BUSY,
    MBS_NOT_TIME_FOR_TRANSMISSION,
    MBS_CANNOT_LOAD_DRIVER,
    MBS_COULDNT_PREPARE,
    MBS_MESSAGE_UNSENDABLE,
    MBS_NOT_ENOUGH_DISK_SPACE,
    MBS_USER_CANCELED,
    MBS_CONNECTING,
    MBS_PREPARING,
    MBS_LOST_CONNECTION,
    MBS_TO_DESTINATION,
    MBS_TRANSPORT_SEPARATOR,
    MBS_NOW,
    MBS_ETERNITY,
    MBS_RETRY,
    MBS_SEND_AT,
    MBS_UPON_REQUEST,
    MBS_WAITING,
    MBS_SHORT_DATE_SEPARATOR,
    MBS_LONG_DATE_SEPARATOR,
    MBS_UNKNOWN_APP,
    MBS_SOMEONE_ELSE,
    MBS_PAGE_N,
    MBS_PAGE_N_OF_M,
    MBS_ONE_BYTE,
    MBS_BYTES,
    MBS_PROGRESS_TITLE,
    MBS_UNSENDABLE_TEXT,
    /* the verbs for a message of the Inbox (MMF_VERB: deliver, view, play,
     * accept, read, file): six in the active form, six in the passive */
    MBS_VERB_ACTIVE,
    MBS_VERB_PASSIVE = MBS_VERB_ACTIVE + 6,
    /* the priorities (MMP_*: emergency, urgent, first class, third class) */
    MBS_PRIORITY = MBS_VERB_PASSIVE + 6,
    MBS_UNAVAILABLE = MBS_PRIORITY + 4,
    MBS_MESSAGE_INVALID,
    MBS_NO_FORMAT_ACCEPTABLE,
    MBS_CANNOT_LOAD_TRANSPORT
} MailboxString;
extern const char *MailboxLocalString(MailboxString id);
/* the moniker of obj: the template chunk with the verb where \1 is */
extern void MailboxSetTemplateMoniker(optr obj, optr tmplChunk, const char *verb);
/* the criteria the system panel of the Outbox starts with (a block of
 * MailboxDisplayByMediumData for MDPT_BY_MEDIUM, the caller frees it) */
extern void OutboxGetDefaultSystemCriteria(word *type, MemHandle *block);
extern void InboxGetDefaultSystemCriteria(word *type, MemHandle *block);
extern void MailboxFreeDisplayPanelBlocks(word type, dword b1, dword b2);
/* the transport map (Media/mediaTransport.c) */
typedef struct {
    MediumType		MTP_medium;
    MailboxTransport	MTP_transport;
    word		MTP_transOption;
} MediaTransportPair;
extern word MediaGetAllTransports(MediaTransportPair *list, word max);
/* the pairs of medium and transport the messages of the outbox need */
extern word OMGetAllMediaTransportPairs(MediaTransportPair *list, word max);
extern word MediaGetAllTransportCapabilities(void);
extern Boolean MediaCheckSupportedFormat(MailboxTransport transport,
					 word option,
					 const MailboxDataFormat *possible);
extern char *MediaGetTransportString(MediumType medium, MailboxTransport transport,
				    word transOption);
extern char *MediaGetTransportVerb(MediumType medium, MailboxTransport transport,
				   word transOption);
extern char *MediaGetTransportAbbrev(MediumType medium,
				     MailboxTransport transport, word transOption);
/* the init routine of the transport driver map; the process thread asks
 * the driver about the media (MSG_MP_NEW_TRANSPORT) */
extern void MediaNewTransport(const char *name, dword token, DMapHandle map);
extern void MediaTransportNewTransport(dword token);
extern void MediaQueueNewTransport(dword token);
extern void MediaEnsureTransportInfo(MailboxTransport transport,
				     word transOption, MediumType medium);
extern word MediaGetTransportSigAddrBytes(MediumType medium,
					  MailboxTransport transport,
					  word transOption);
extern word MediaGetTransports(MediumType medium, MailboxTransport *list,
			       word *options, word max);

/* ---------------------------------------------------------------------
 * Outbox transmit (Outbox/outboxTransmitQ.c, outboxTransmit.c): the queue
 * of a transmit thread and the thread itself.  The messages of a thread
 * are those in its queue (OTD_dbq); an address of one is marked with
 * OTD_queuedID while it waits, with the thread's OTD_xmitID (the TalID the
 * thread takes at its start) while it is in the batch being sent.
 * ------------------------------------------------------------------- */

/* the transport driver functions the thread calls (mbTrnsDr.def; the
 * messages are DR_cx, the address number DR_ax, the connection DR_si;
 * the reason an error gives is a text in DR_farPtr, copied; carry set
 * is an error) */
#define DR_MBTD_PREPARE_FOR_TRANSPORT	10
#define DR_MBTD_DONE_WITH_TRANSPORT	12
#define DR_MBTD_CONNECT			14
#define DR_MBTD_TRANSMIT_MESSAGE	16
#define DR_MBTD_END_CONNECT		18
/* DR_cx = the number of failures; gives the minutes in the low byte of
 * DR_cx, the hours in the next */
#define DR_MBTD_ESC_GET_DEADLINE_EXTENSION	0x8102
#define DR_MBTD_GET_TRANSPORT_OPTIONS_INFO	36
/* DR_farPtr = a buffer of MailboxDataFormat, DR_ax = how many fit; gives the
 * number the driver has in DR_ax (no buffer: only that) */
#define DR_MBTD_ESC_GET_FORMATS		0x8101
#define DR_MBTD_ESC_FIRST_TIME_LOADED	0x8103

/* DR_MBTD_GET_MEDIUM_PARAMS: DR_farPtr = this, DR_ax the option; the texts
 * stay the driver's (copied at once); the monikers are the UI layer's */
typedef struct {
    MediumType	MBTDGMPA_medium;
    const char	*MBTDGMPA_verb;
    const char	*MBTDGMPA_abbrev;
    word	MBTDGMPA_significantAddrBytes;
    const char	*MBTDGMPA_moniker;	/* the text of the Send menu entry and the title of
				 * the progress box; NULL: the verb */
} MBTDGetMediumParamsArgs;
#define MBTD_ALL_BYTES_SIGNIFICANT	0xffff

/* MBTDPrepareError */
#define MBTDPE_OK		0
#define MBTDPE_UNSENDABLE	1
#define MBTDPE_TRY_LATER	2
#define MBTDPE_USER_CANCELED	3

/* MailboxCancelAction (the goh's enum; the cancel flag of a thread) */
#define MBX_CANCEL_NONE		0
#define MBX_CANCEL_MESSAGE	1
#define MBX_CANCEL_CONNECT	2
#define MBX_CANCEL_ALL		3

#define MAX_TEMPORARY_ERRORS	10

/* OTQ: the queue (outboxTransmitQ.c) */
extern void OTQBoxChanged(MailboxMessage msg, word type, word address);
/* a is later than b (FileDateAndTime: the date in the low word first) */
extern Boolean OutboxFileDateTimeAfter(dword a, dword b);
extern MailboxError OutboxTransmitMessage(MailboxMessage msg, word talID);
extern MailboxError OutboxSendMessage(MailboxMessage msg);
extern MailboxError OutboxTransmitMessageQueue(word talID, VMBlockHandle queue);
extern void OutboxCleanupFailedTransmitQueue(word talID, VMBlockHandle queue);
/* the first message in the queue that has an address marked with `talID':
 * its transport, option and medium (FALSE if none; a message without such
 * an address is taken off the queue first (`dequeue': OTrDequeue) */
extern Boolean OTQGetFirstTransport(VMFileHandle file, VMBlockHandle queue,
				    word talID, Boolean dequeue,
				    MailboxTransport *transport, word *option,
				    word *medium);
/* the addresses marked `oldID' (or the one with TID_ADDR_INDEX and the
 * ones that follow it) are marked `newID' and get the state of the box
 * change type (MACT_*); the application object is told */
extern void OTQChangeAddressMarks(MailboxMessage msg, word oldID, word newID,
				  word type);
/* outboxTransmit.c: the thread's main; the message is taken off the queue
 * of the thread (and its transport driver told if it can be loaded) */
extern word OTrMain(word value);
extern void OTrDequeue(VMFileHandle file, VMBlockHandle queue,
		       MailboxMessage msg);
extern word MailboxGetRemainingMessages(void);
extern dword MailboxGetRemainingDestinations(MailboxMessage msg);

/* the progress box of a transmit thread (UI/uiProgress; Port32: interim,
 * no box).  The box adds a reference of its own to a message it keeps. */
typedef struct {
    ThreadHandle	OPA_thread;
    word		OPA_gen;
    Boolean		OPA_showProgress;
    MailboxTransport	OPA_transport;
    word		OPA_transOption;
    MediumType		OPA_medium;
} OutboxProgressArgs;
typedef enum {
    OPM_SET_ERROR,		/* bp = the reason's token */
    OPM_SET_MESSAGE,		/* msg, bp = address number */
    OPM_SET_PREPARING_MESSAGE,
    OPM_SET_CONNECTING
} OutboxProgressMsg;
extern optr OutboxProgressCreate(void);
extern void OutboxProgressSetup(optr box, const OutboxProgressArgs *args);
extern void OutboxProgressSend(optr box, OutboxProgressMsg what,
			       MailboxMessage msg, word bp);
/* the questions of the user after a cancel and a lost connection (the
 * dialogs of the UI layer); TRUE for yes.  Interim: OutboxUserAnswer */
extern Boolean OutboxQueryCancelMessage(MailboxMessage msg, word talID);
extern Boolean OutboxQueryLostConnection(MailboxMessage msg, word address);


/* the transmission windows (Inbox/inboxTransWin.c, Outbox/outboxTransWin.c):
 * DBQEnum callbacks the application object's next-event timer runs for
 * every message of the boxes; enumData is a MailboxEventData */
#ifndef MAILBOX_EVENT_DATA
#define MAILBOX_EVENT_DATA
typedef struct {
    dword	MED_currentTime;	/* FileDateAndTime: the time in the high word */
    dword	MED_nextEventTime;	/* the earliest event not yet due */
} MailboxEventData;
#endif
extern Boolean InboxDoEvent(VMFileHandle file, DBGroupAndItem item, void *data);
extern Boolean OutboxDoEvent(VMFileHandle file, DBGroupAndItem item, void *data);
/* the interim behaviour of a message to the application object that has
 * no object to go to (tests below the UI layer; UI/uiInterim.c) */
extern dword MailboxAppMessageNoApp(word message, dword cx, dword dx, dword bp,
				    word flags);

/* UI/uiApplication.goc: the process opens and closes the application object */
extern void MailboxAppStart(void);
extern void MailboxAppAdminReady(void);
extern void MailboxAppStop(void);

/* Message/messageMoniker.goc: the picture of a message (MessageMonikerFlags of
 * the asm: the record is in the 11 high bits of the word) */
#define MMF_ALL_VIEW		0x8000
#define MMF_INCLUDE_DUPS	0x4000
#define MMF_CONNECTING		0x2000
#define MMF_PREPARING		0x1000
#define MMF_LOST_CONNECTION	0x0800
typedef struct {
    MemHandle	MM_block;	/* the gstring is the chunk MM_chunk of it */
    ChunkHandle	MM_chunk;
    word	MM_width, MM_height;
} MessageMoniker;
extern void MessageCreateMoniker(MailboxMessage msg, word talID, word flags,
				 MessageMoniker *m);
extern void MessageMonikerFree(MessageMoniker *m);
extern void MessageEnsureSizes(word *lineWidth, word *lineHeight);

/* the GCN lists (of the application object's manufacturer) the panels are on */
#define MGCNLT_OUTBOX_CHANGE		0x7e01
#define MGCNLT_INBOX_CHANGE		0x7e02
#define MGCNLT_NEW_TRANSPORT		0x7e03
#define MGCNLT_ADDRESS_CONTROLS		0x7e04

#endif /* MAILBOXINT_H */
