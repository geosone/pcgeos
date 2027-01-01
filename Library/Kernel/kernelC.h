/*
 * kernelC.h -- internal interfaces of the C kernel (Port32, phase P4).
 *
 * The C kernel replaces the asm kernel module by module; its files lie
 * next to the asm they replace (Library/Kernel/<Module>/<file>.c) and are
 * built by CMake only (the pmake build lists its asm sources in the
 * generated Makefile).  This header is what the C modules share; the
 * public API is CInclude (heap.h, ...).  Port32/PLAN.md P4.
 */
#ifndef KERNELC_H
#define KERNELC_H

#include <geos.h>
#include <heap.h>
#include <sem.h>
#include <thread.h>
#include <lmem.h>
#include <chunkarr.h>
#include <geode.h>
#include <library.h>
#include <resource.h>
#include <driver.h>
#include <timer.h>
#include <object.h>
#include <file.h>
#include <geosport.h>

/* ---------------------------------------------------------------------
 * Fatal errors.  The names are those of kernelErrors.def; the C kernel
 * reports them by name, so the values need not match the asm kernel.
 * ------------------------------------------------------------------- */
#define KERNEL_FATAL_ERRORS(X) \
    X(ILLEGAL_HANDLE) \
    X(HANDLE_TABLE_FULL) \
    X(TOO_MANY_LOCKS) \
    X(BAD_UNLOCK) \
    X(HANDLE_FREE) \
    X(NOT_MEM_HANDLE) \
    X(ALLOC_ZERO) \
    X(ALLOC_TOO_LARGE) \
    X(REALLOC_TOO_LARGE) \
    X(ALLOC_BAD_FLAGS) \
    X(MEM_GET_INFO_BAD_PARAMETER) \
    X(FREEING_FREE_HANDLE) \
    X(MEM_REFERENCE_COUNT_ILLEGAL_INITIAL_VALUE) \
    X(MEM_REFERENCE_COUNT_OVERFLOW) \
    X(MEM_REFERENCE_COUNT_UNDERFLOW) \
    X(CANNOT_CHANGE_OWNER) \
    X(HAF_NO_ERR_ALLOC_FAILED)	/* HAF_NO_ERR allocation failed */ \
    X(ILLEGAL_THREAD) \
    X(NOT_ALLOWED_TO_PSEM_IN_INTERRUPT_CODE) \
    X(NON_SEMAPHORE_PASSED_TO_SEM_ROUTINE) \
    X(THREAD_RELEASE_NOT_OWNER) \
    X(UNLOCK_MODULE_BY_WRONG_THREAD) \
    X(THREAD_GET_INFO_BAD_PARAMETER) \
    X(THREAD_CREATE_FAILED)	/* no memory for a thread */ \
    X(LMEM_CANNOT_ALLOCATE) \
    X(NOT_LMEM_HANDLE) \
    X(CORRUPTED_LMEM_BLOCK) \
    X(LMEM_HANDLE_BEFORE_HANDLE_TABLE) \
    X(LMEM_HANDLE_BEYOND_HANDLE_TABLE) \
    X(LMEM_CHUNK_HANDLE_AT_ODD_ADDRESS) \
    X(LMEM_BAD_INSERT_OFFSET) \
    X(LMEM_BAD_DELETE_OFFSET) \
    X(LMEM_BAD_DELETE_SIZE) \
    X(CHUNK_ARRAY_BAD_ELEMENT) \
    X(CHUNK_ARRAY_HEADER_SIZE_TOO_SMALL) \
    X(CANNOT_SORT_VARIABLE_SIZED_CHUNK_ARRAYS) \
    X(CANNOT_RESIZE_FIXED_SIZE_ELEMENT) \
    X(NULL_ELEMENT_PASSED_TO_CHUNK_ARRAY_ROUTINE) \
    X(BAD_TIMER_TYPE) \
    X(NOT_AN_EVENT_HANDLE) \
    X(NOT_A_QUEUE_HANDLE) \
    X(OUT_OF_HANDLES) \
    X(QUEUE_FLUSH_TOO_LARGE) \
    X(NO_THREAD_FOR_DESTINATION) \
    X(NO_QUEUE_FOR_DESTINATION) \
    X(ILLEGAL_DESTINATION) \
    X(MF_CUSTOM_NOT_SUPPORTED) \
    X(CANNOT_HAVE_BOTH_MF_FORCE_QUEUE_AND_MF_CALL) \
    X(VARIANT_SUPERCLASS_NOT_RESOLVED) \
    X(OBJ_BAD_MASTER_PARTS) \
    X(NOT_AN_OBJECT) \
    X(NOT_OBJECT_BLOCK) \
    X(NESTED_FREE_OBJ_BLOCK) \
    X(OVS_SIZE_OF_VAR_DATA_ENTRIES_GREATER_THAN_VAR_DATA_AREA) \
    X(OVS_BAD_MSG_META_INITIALIZE_VAR_DATA_HANDLER) \
    X(BAD_RELOCATION_TYPE) \
    X(ILLEGAL_VARDATA_RELOCATION_OFFSET) \
    X(ERROR_RETURNED_BY_RELOCATION_HANDLER) \
    X(CANNOT_RELOCATE) \
    X(CANNOT_UNRELOCATE) \
    X(ADD_CHILD_OF_OBJ_ALREADY_IN_COMPOSITE) \
    X(BAD_OBJ_COMP_CALL_TYPE) \
    X(GCN_LIST_ERROR) \
    X(BAD_DETACH_MSG) \
    X(OBJ_SHUTDOWN_OR_DETACH_WHILE_OTHER_STILL_ACTIVE) \
    X(OBJ_DETACH_NOT_STARTED) \
    X(GEODE_NOT_LOADED)		/* not the handle of a loaded geode */ \
    X(GEODE_FREE_LIBRARY_NOT_LIBRARY) \
    X(GEODE_FREE_DRIVER_NOT_DRIVER) \
    X(GEODE_GET_DEF_DRIVER_BAD_TYPE) \
    X(GEODE_SET_DEF_DRIVER_BAD_TYPE) \
    X(DIVIDE_BY_ZERO)		/* raise(SIGFPE) of libgcc */ \
    X(OBJ_DUPLICATE_NOT_A_RESOURCE)	/* no module data for the block */ \
    X(OBJ_DUPLICATE_BLOCK_REQUIRES_AN_OBJECT_BLOCK) \
    X(FILE_ERROR_NOT_EXPECTED)	/* noErrorFlag given, yet it failed */ \
    X(FILE_POP_DIR_WITHOUT_PUSH) \
    X(FILE_PATH_ALLOC_FAILED) \
    X(VM_BAD_FILE_HANDLE)		/* not a VMFileHandle */ \
    X(VM_BAD_BLOCK_HANDLE)		/* not a used VM block */ \
    X(VM_BLOCK_HAS_NO_DATA)		/* VMLock of a block without data */ \
    X(VM_NOT_A_VM_BLOCK)		/* memory handle not of a VM file */ \
    X(VM_HEADER_FULL)		/* the block table cannot grow */ \
    X(VM_ALLOC_FAILED)		/* no memory for a block */ \
    X(CANNOT_ALLOCATE_CORRECT_CHUNK_HANDLE)	/* LMemAllocAt: handle taken */ \
    X(OBJ_LOAD_ERROR)		/* a state file that cannot be used */ \
    X(INIT_FILE_ERROR)		/* no memory for the init file */ \
    X(CANNOT_LOAD_UI)		/* [ui] generic and ui.geo do not load */ \
    X(CANNOT_LOAD_KEYBOARD_DRIVER)	/* [keyboard] driver, kbd.geo */ \
    X(CANNOT_START_INPUT_MANAGER)	/* no thread for it */ \
    X(BAD_SHUTDOWN_TYPE)		/* SysShutdown: no such type */ \
    X(GRAPHICS_BAD_BITMAP_FORMAT)	/* GrCreateBitmap: not drawable */ \
    X(GRAPHICS_GR_INIT_FONTS_ERROR)	/* the font info block's chunks */ \
    X(C_FATAL_ERROR)		/* CFatalError of a geode (code logged) */ \
    X(EC_BAD_HANDLE)		/* ECCheck*Handle: not of that type */ \
    X(OBJ_FLUSH_INPUT_QUEUE_BAD_NEXT_STOP) \
    X(DISABLE_APO_COUNT_OVERFLOW)	/* SysDisableAPO/SysEnableAPO */ \
    X(LOCAL_BAD_STRING)	/* Local/localStrings.c: no such string */ \
    X(DB_LOCK_FAILED)	/* DBase: a group or item block not readable */ \
    X(DB_BAD_ITEM)	/* DBase: no such item in the group (EC) */ \
    X(UPGRADING_SHARED_LOCK_WITHOUT_HAVING_LOCKED_IT_SHARED) \
    X(DOWNGRADING_EXCL_LOCK_WITHOUT_HAVING_LOCKED_IT_EXCL) \
    X(THREAD_PRIVATE_DATA_NOT_ALLOCATED) \
    X(THREAD_PRIVATE_DATA_OWNED_BY_SOMEONE_ELSE) \
    X(BAD_EXIT_FLAGS) \
    X(SYS_GET_INFO_BAD_PARAMETER) \
    X(NOT_VALID_MEMBER_OF_ENUMERATED_TYPE)	/* SysSubsystemType (EC) */ \
    X(ILLEGAL_RESOURCE)	/* GeodeGetGeodeResourceHandle (EC) */ \
    X(ILLEGAL_RESERVATION)	/* GeodeRequestSpace, GeodeReturnSpace */ \
    X(CANNOT_DISCARD_DUPLICATED_BLOCK) /* MSG_PROCESS_OBJ_BLOCK_DISCARD */ \
    X(CANNOT_DISCARD_NON_OBJ_BLOCK) \
    X(CANNOT_DISCARD_BLOCK_THAT_IS_IN_USE) \
    X(CANNOT_DISCARD_ALLOCATED_OBJ_BLOCK) \
    X(LMEM_INVALID_BLOCK_SIZE)	/* ECLMemValidateHeap (EC) */ \
    X(LMEM_CHUNK_SIZE_LESS_THAN_FOUR) \
    X(LMEM_HEAP_SIZES_DONT_ADD_UP) \
    X(LMEM_FREE_SPACE_EXCEEDS_BLOCK_SIZE) \
    X(LMEM_FREE_LIST_NOT_SORTED) \
    X(LMEM_SUM_OF_FREE_CHUNKS_EXCEEDS_LMBH_totalFree) \
    X(LMEM_FREE_SPACE_DOESNT_ADD_UP) \
    X(LMEM_TWO_HANDLES_WITH_THE_SAME_ADDRESS) \
    X(LMEM_ADDR_BEFORE_HEAP_START) \
    X(LMEM_ADDR_AFTER_HEAP_END) \
    X(LMEM_ADDR_NOT_WORD_ALIGNED) \
    X(LMEM_FREE_CHUNK_SIZE_NOT_MULTIPLE_OF_FOUR) \
    X(LMEM_BAD_FLAGS) \
    X(BAD_CLASS)			/* an object's class (EC) */ \
    X(CORRUPT_CHUNK_ARRAY)		/* ECCheckChunkArray (EC) */ \
    X(OBJECT_NOT_IN_LMEM_BLOCK)	/* ECCheckLMemObject (EC) */ \
    X(OBJECT_NOT_IN_OBJECT_BLOCK) \
    X(OBJECT_CHUNK_EMPTY) \
    X(OBJECT_CHUNK_HANDLE_FREE) \
    X(PROCESS_HANDLE_NOT_ALLOWED) \
    X(HANDLE_OF_BLOCK_NOT_STORED_IN_DS_0) \
    X(ILLEGAL_SEGMENT_VALUE)	/* ObjUnRelocateEntryPoint: no entry (EC) */

#define KFE_ENUM(name) name,
typedef enum {
    KFE_NONE = 0,
    KERNEL_FATAL_ERRORS(KFE_ENUM)
    KFE_COUNT
} KernelFatalError;
#undef KFE_ENUM

/* The name of a fatal error ("ILLEGAL_HANDLE"). */
const char *KernelFatalErrorName(KernelFatalError code);

/* Stop GEOS with a fatal error.  Tests may set kernelFatalHook to catch
 * it (the hook must not return, e.g. longjmp); otherwise the error is
 * logged and the process ends. */
typedef void KernelFatalHook(KernelFatalError code);
extern KernelFatalHook *kernelFatalHook;
/* answers SysNotify instead of the default (0: the default) */
typedef word KernelSysNotifyHook(word flags, const char *string1,
				 const char *string2);
extern KernelSysNotifyHook *kernelSysNotifyHook;
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noreturn))
#endif
void KernelFatal(KernelFatalError code);

/* error checking (DO_ERROR_CHECKING): checks that cost time */
#if ERROR_CHECK
#define EC_CHECK(cond, code)	do { if (!(cond)) KernelFatal(code); } while (0)
#else
#define EC_CHECK(cond, code)	((void) 0)
#endif

/* ---------------------------------------------------------------------
 * The current geode: owner of new blocks where the current thread has
 * none (before there are threads); the kernel itself (or a test) sets it.
 * ------------------------------------------------------------------- */
extern GeodeHandle kernelCurrentGeode;
/* heapHigh.c: the current thread's process, else kernelCurrentGeode */
GeodeHandle KernelOwnerNow(void);

/* ---------------------------------------------------------------------
 * Handle table (Heap/heapHandle.c, after heapHandle.asm).
 *
 * A Handle is 32 bits (Port32/ABI.md section 2): the index of the entry
 * times 16, so handles keep the alignment they had as offsets into the
 * 16-bit handle table and 0 stays the null handle.  Entries never move.
 * ------------------------------------------------------------------- */
#define HANDLE_GRANULE		16

/* Types: memory handles are HT_MEM; the others keep the signatures of
 * heapInt.def. */
enum {
    HT_FREE		= 0,
    HT_MEM		= 1,
    SIG_RESERVATION	= 0xf2,
    SIG_QUEUE		= 0xf4,
    SIG_TIMER		= 0xf6,
    SIG_EVENT_DATA	= 0xf7,
    SIG_EVENT_STACK	= 0xf8,
    SIG_EVENT_REG	= 0xf9,
    SIG_SAVED_BLOCK	= 0xfa,
    SIG_SEMAPHORE	= 0xfb,
    SIG_VM		= 0xfc,
    SIG_FILE		= 0xfd,
    SIG_THREAD		= 0xfe
};

/* A semaphore (Semaphore of semInt.def): value and the queue of the
 * threads waiting on it (thread handles, best priority first). */
typedef struct {
    sword	S_value;
    Handle	S_queue;
} KSem;

typedef struct {
    byte	HE_type;	/* HT_* / SIG_* */
    byte	HE_flags;	/* memory: HeapFlags; semaphore: HSF_* */
    byte	HE_lockCount;	/* memory */
    byte	HE_allocFlags;	/* memory: HAF_UI, READ_ONLY, OBJECT_RESOURCE,
				 * CODE, CONFORMING as given */
    Handle	HE_owner;	/* geode */
    Handle	HE_next;	/* free list */
    word	HE_size;	/* memory: size in bytes */
    word	HE_nesting;	/* MemThreadGrab, thread lock: nesting */
    dword	HE_otherInfo;	/* memory: HM_otherInfo (reference count,
				 * exec thread, grabbing thread);
				 * thread lock: owner */
    KSem	HE_sem;		/* memory: HandleP/V; semaphore */
    void	*HE_addr;	/* memory: the data, NULL if discarded;
				 * thread: its KThread */
} HandleEntry;

/* HE_flags of a SIG_SEMAPHORE handle */
#define HSF_THREAD_LOCK	0x01	/* ThreadAllocThreadLock */

/* Allocate a handle of the given type, owned by `owner'; the entry is
 * cleared.  0 if the table is full (HANDLE_TABLE_FULL is the caller's
 * business). */
Handle HandleAlloc(byte type, GeodeHandle owner);
void   HandleFree(Handle h);
/* The entry of a handle in use; fatal ILLEGAL_HANDLE / HANDLE_FREE. */
HandleEntry *HandleEntryOf(Handle h);
HandleEntry *HandleEntryPeek(Handle h);	/* NULL if not a live handle */
/* CMessageDispatchP without the preemption point in front */
void *CMessageDispatchLow(EventHandle event, word flags, void *reply,
			 dword replySize);
/* The entry of a memory handle; fatal also with NOT_MEM_HANDLE. */
HandleEntry *MemEntryOf(Handle h);
/* Call fn for every handle in use (in handle order); stops when fn
 * returns non-zero and returns that value. */
int HandleEnum(int (*fn)(Handle h, HandleEntry *he, void *ctx), void *ctx);
/* handles in use (statistics, tests); in the table so far */
dword HandleCountUsed(void);
dword HandleCountTotal(void);
/* handles that can still be made (the asm's KLV_handleFreeCount), and a
 * limit on the handles in use to simulate a table that is nearly full
 * (0: none); MF_CAN_DISCARD_IF_DESPERATE looks at the count */
dword HandleCountFree(void);
void HandleSetLimit(dword limit);

/* ---------------------------------------------------------------------
 * Threads (Thread/threadThread.c, threadSem.c; after threadThread.asm,
 * threadSem.asm).  Port32/ABI.md section 9.
 * ------------------------------------------------------------------- */
typedef struct ghal_ctx ghal_ctx;

enum { TS_READY, TS_RUNNING, TS_BLOCKED, TS_DEAD };

/* words of thread-private data (ThreadPrivAlloc); DOS16 had the rest
 * of a 64-byte ThreadPrivateData */
#define THREAD_PRIV_WORDS	16

typedef struct {
    ghal_ctx	*T_ctx;
    Handle	T_nextQ;	/* next on the run queue or a semaphore */
    KSem	*T_waitSem;	/* semaphore waited on (TS_BLOCKED) */
    dword	T_deadline;	/* ThreadPTimedSem: tick it times out at, 0 */
    byte	T_state;	/* TS_* */
    byte	T_basePriority;
    byte	T_curPriority;
    byte	T_cpuUsage;
    byte	T_timedOut;
    word	(*T_start)(word valuePassed);
    word	T_startValue;
    word	T_exitCode;
    Handle	T_eventQueue;
    ClassStruct	*T_class;	/* ThreadAttachToQueue: for messages to
				 * the thread, its queue or its process */
    MemHandle	T_dynamicObjBlock;	/* ObjInstantiateForThread */
    struct DispatchRec *T_dispatching;	/* CMessageDispatchP */
    word	T_error;	/* ThreadGetError (TPD_error) */
    struct KPath *T_path;	/* current path, then FilePushDir's */
    struct KLink *T_link;	/* the link a file system driver met */
    void	*T_fileEnum;	/* the FileEnum running (FileEnumWildcard) */
    word	T_fileReloc;	/* relocating an object block for a file
				 * (objectReloc.c) */
    MemHandle	T_fsNotifyBatch;	/* FileBatchChangeNotifications */
    word	T_priv[THREAD_PRIV_WORDS];	/* ThreadPrivAlloc's words */
} KThread;

/* Thread/threadPrivate.c: the private words of every thread
 * (ThreadPrivAlloc, TPD_heap); a geode's go when it exits */
void ThreadPrivExit(GeodeHandle gh);

/* the running thread (0 before KernelThreadInit; Thread/threadVariable.c) */
extern ThreadHandle currentThread;

/* Make the caller (the program's own context) the first GEOS thread. */
ThreadHandle KernelThreadInit(ThreadPriority priority);
KThread *ThreadOf(ThreadHandle th);	/* fatal ILLEGAL_THREAD */

/* the running thread; makes the caller the first thread (priority
 * standard) if there is none yet */
ThreadHandle KernelThisThread(void);

/* Semaphore primitives (threadSem.c).  timeout in ticks: 0 does not
 * block, KSEM_FOREVER waits for good. */
#define KSEM_FOREVER	0xffffffffu
void  KSemInit(KSem *s, sword value);
SemaphoreError KSemP(KSem *s, dword timeout);
void  KSemV(KSem *s);
/* (for drivers too, exported: CInclude/Internal/semInt.h) */
void  KSemAdd(KSem *s, sword n);
void  KSemVAll(KSem *s);
/* scheduler side (threadThread.c), inside ghal_crit: block the running
 * thread on s->S_queue (returns non-zero if it timed out); wake the best
 * thread of s->S_queue */
int   ThreadBlockOn(KSem *s, dword timeout);
void  ThreadWakeOne(KSem *s);
/* let other threads of the same priority run */
void  KernelYield(void);
/* Set from interrupt code when another thread should run (time slice
 * over, a better thread woke up); KernelPreemptPoint, called at kernel
 * entry points, switches then.  Port32/GHAL-Concept.md 4.1. */
extern volatile int kernelReschedulePending;
void  KernelPreemptPoint(void);
void *CObjMessageLow(word flags, optr dest, Message message,
		     const void *params, dword paramSize,
		     void *reply, dword replySize);
/* from the timer interrupt (Timer/timerInt.c), inside ghal_crit: CPU
 * usage and time slice of the running thread, timeouts; every second:
 * halve the CPU usage of all threads */
void  ThreadTick(void);
void  ThreadDecay(void);
/* the scheduler's counts of the last second into a SysStats
 * (SysStatistics; sysstats.h has no struct tag) */
void  KernelGetStatistics(void *sysStats);
/* ticks (1/60 s) since the start, from the GHAL clock */
dword KernelTicks(void);
/* DR_POWER_IDLE of the default power driver: ghal_idle's hook
 * (ghal_idle_set_hook), set by the boot with the driver */
void  KernelPowerIdle(void);

/* ---------------------------------------------------------------------
 * Timer (Timer/timerList.c, timerInt.c).  Port32/ABI.md section 11.
 * ------------------------------------------------------------------- */
#define TIMER_INTERRUPT_RATE	60	/* ticks per second */
#define TIME_SLICE		6	/* ticks (INTERRUPT_RATE / 10) */

/* Start the timer interrupt (GHAL_IRQ_TICK at 60 Hz). */
void KernelTimerInit(void);
void KernelTimerExit(void);
/* runs the timers that are due; from the timer interrupt */
void TimerCheckList(dword now);
/* real-time timers due at `now' (KernelRealTimeNow), inside ghal_crit */
void CheckRealTimeTimers(dword now);
/* Timer/timerMisc.c: the GEOS date and time (the host's clock and the
 * offset TimerSetDateAndTime set); from the interrupt, the minute as a
 * real-time timer has it (TimerCompressedDate << 16 | hours << 8 |
 * minutes), 0 before the time was read once */
struct ghal_datetime;
/* Timer/timerMisc.c: GEOS is the user's session on the host ([system]
 * hostRole = session) and manages it through GAPI, e.g. its clock.
 * FALSE for a guest (the default) and until the boot: tests and programs
 * without a boot never change the host. */
extern Boolean kernelHostSession;
void KernelGetDateTime(struct ghal_datetime *dt);
dword KernelRealTimeNow(dword tick);
/* frees what interrupt code could not (deferred); not from interrupts */
void TimerReap(void);
/* a geode that goes: ends its timers (timerList.c) */
void TimerKillOwned(GeodeHandle owner);
/* Event timers send a message; the message system sets this.  Until it
 * does, events are counted in kernelTimerEventsDropped. */
extern void (*kernelTimerEventHook)(optr dest, Message msg, dword tick,
				    word id);
extern dword kernelTimerEventsDropped;

/* ---------------------------------------------------------------------
 * Events, queues and messages (Geodes/geodesEvent.c, Object/
 * objectClass.c).  Port32/ABI.md section 12.
 * ------------------------------------------------------------------- */
/* an event (SIG_EVENT handles point to it; the asm's HandleEvent) */
#define EVENT_INLINE	32		/* parameter bytes kept in the event */
typedef struct KEvent {
    struct KEvent *E_free;		/* reserve list */
    optr	E_dest;
    Message	E_msg;
    word	E_flags;		/* MessageFlags it was sent with */
    dword	E_size;			/* of the parameters */
    void	*E_params;		/* E_inline or allocated */
    void	*E_reply;		/* call: the caller's reply buffer */
    dword	E_replySize;
    KSem	*E_done;		/* call: V when dispatched */
    union {
	byte	b[EVENT_INLINE];
	dword	align[EVENT_INLINE / 4];
	void	*p;
    } E_inline;
} KEvent;
/* geodesEvent.c: the event of a handle (lmemGCNList.c compares them) */
KEvent *EventOf(EventHandle ev);

/* MetaClass and ProcessClass messages the kernel handles or sends
 * (MetaMessages in metaC.goh, ProcessMessages in processC.goh; the
 * ctest kernel.obj compares them with goc's numbers) */
#define KMSG_META_NULL				0
#define KMSG_META_INITIALIZE			1
#define KMSG_META_DUMMY				3
#define KMSG_META_ACK				9
#define KMSG_META_GET_CLASS			13
#define KMSG_META_IS_OBJECT_IN_CLASS		14
#define KMSG_META_BLOCK_FREE			15
#define KMSG_META_OBJ_FREE			16
#define KMSG_META_FINAL_OBJ_FREE		17
#define KMSG_META_DEC_BLOCK_REF_COUNT		18
#define KMSG_META_RESOLVE_VARIANT_SUPERCLASS	19
#define KMSG_META_RELOCATE			20
#define KMSG_META_UNRELOCATE			21
#define KMSG_META_SET_FLAGS			23
#define KMSG_META_GET_FLAGS			24
#define KMSG_META_DISPATCH_EVENT		28
#define KMSG_META_SEND_CLASSED_EVENT		29
#define KMSG_META_GET_OPTR			30
#define KMSG_META_GET_TARGET_AT_TARGET_LEVEL	31
#define KMSG_META_ADD_VAR_DATA			32
#define KMSG_META_DELETE_VAR_DATA		33
#define KMSG_META_INITIALIZE_VAR_DATA		34
#define KMSG_META_GET_VAR_DATA			46
#define KMSG_META_NOTIFY_OBJ_BLOCK_INTERACTIBLE	47
#define KMSG_META_NOTIFY_OBJ_BLOCK_NOT_INTERACTIBLE 48
#define KMSG_META_SET_OBJ_BLOCK_OUTPUT		53
#define KMSG_META_GET_OBJ_BLOCK_OUTPUT		56
#define KMSG_META_NOTIFY			35
#define KMSG_META_NOTIFY_WITH_DATA_BLOCK	36
#define KMSG_META_INVAL_BOUNDS			79
#define KMSG_META_GCN_LIST_ADD			37
#define KMSG_META_GCN_LIST_REMOVE		38
#define KMSG_META_GCN_LIST_SEND			39
#define KMSG_META_GCN_LIST_DESTROY		40
#define KMSG_META_GCN_LIST_FIND_ITEM		60
#define KMSG_META_TRANSPARENT_DETACH		61
#define KMSG_META_ATTACH			5
#define KMSG_META_DETACH			6
#define KMSG_META_DETACH_COMPLETE		7
#define KMSG_META_APP_SHUTDOWN			10
#define KMSG_META_SHUTDOWN_COMPLETE		11
#define KMSG_META_SHUTDOWN_ACK			12
#define KMSG_META_VM_FILE_DIRTY			25
#define KMSG_META_QUIT				26
#define KMSG_META_VM_FILE_AUTO_SAVE		64
#define KMSG_META_QUIT_ACK			27
#define KMSG_META_FINISH_QUIT			52
#define KMSG_META_OBJ_FLUSH_INPUT_QUEUE		49
#define KMSG_META_WIN_DEC_REF_COUNT		50
/* MetaWindowMessages the window system sends (winC.goh) */
#define KMSG_META_EXPOSED			69
#define KMSG_META_WIN_UPDATE_COMPLETE		71
#define KMSG_META_WIN_CHANGE			73
#define KMSG_META_IMPLIED_WIN_CHANGE		74
#define KMSG_META_RAW_UNIV_ENTER		75
#define KMSG_META_RAW_UNIV_LEAVE		76
/* MetaClass variable data (metaC.goh) */
#define KVD_TEMP_META_GCN			0	/* the first */
#define KVD_TEMP_META_QUIT_LIST			4
#define KVD_DETACH_DATA				8
#define KMSG_PROCESS_NOTIFY_PROCESS_EXIT	8192
#define KMSG_PROCESS_NOTIFY_THREAD_EXIT	8193
#define KMSG_PROCESS_CREATE_UI_THREAD		8195
#define KMSG_PROCESS_CREATE_EVENT_THREAD	8196
#define KMSG_PROCESS_INSTANTIATE		8197
#define KMSG_PROCESS_EXIT			8198
#define KMSG_PROCESS_STARTUP_UI_THREAD		8199
#define KMSG_PROCESS_FINAL_BLOCK_FREE		8204
#define KMSG_PROCESS_CALL_ROUTINE		8205
#define KMSG_PROCESS_CREATE_EVENT_THREAD_WITH_OWNER 8206
#define KMSG_PROCESS_OBJ_BLOCK_DISCARD		8207
#define KMSG_PROCESS_INSTANTIATE_FOR_THREAD	8208

/* Win/winNotification.c: the pointer moved to x, y on the root window
 * tree, in the save under areas su (the input manager) */
void WinMovePtr(word su, Handle tree, sword x, sword y);
/* the pointer's output, the system input object (wPtrOutputOD) */
optr WinPtrOutputOD(void);

/* Object/objectMeta.c: msg to dest once the input queues are flushed
 * for block (ObjStartQueueFlushCommon) */
void ObjStartQueueFlush(optr dest, Message msg, const void *params,
			word size, MemHandle block);
/* the process owning a block, if it runs a thread; 0 otherwise */
GeodeHandle ObjOwnerProcess(MemHandle block);

/* event reserve for interrupt code, event timers through messages */
void KernelEventInit(void);
/* events interrupt code could not send (no reserve left) */
extern dword kernelEventsDropped;
extern dword kernelMessagesDiscarded;
/* the parameter structure of an event */
const void *KernelEventParams(EventHandle event, dword *size);
/* call the method of `dest' (run by the current thread) */
void KernelDeliver(optr dest, Message msg, const void *params, void *reply);
/* the thread a queue's messages go to (ThreadAttachToQueue) */
void KQueueAttach(QueueHandle qh, ThreadHandle th);
/* a thread that ends in a handler: free the events it is dispatching and
 * wake their callers (ThreadDestroy) */
void KernelDispatchAbandon(KThread *t);
void KQueueDetach(QueueHandle qh);

/* ---------------------------------------------------------------------
 * The object system (Object/, Port32/ABI.md section 13).
 * ------------------------------------------------------------------- */
extern ClassStruct MetaClass, ProcessClass;	/* objectMeta.c, objectProcess.c */
#define OBJ_ALIGN(n)	(((n) + 7u) & ~7u)	/* parts, variable data */
#define OBJ_VARIANT_SUPER ((ClassStruct *) 1)	/* GOCR_VARIANT_SUPERCLASS */

/* the class of the object (chunk locked) */
#define ObjClassOf(o)	(*(ClassStruct **) LMemDeref(o))
/* the superclass a variant master class `cls' has for this object (asks
 * the object if it is not known yet; objectClass.c) */
ClassStruct *ObjResolveVariant(optr o, ClassStruct *cls);
/* the next class up from `cls' for object `o' (0: none): variant
 * superclasses come from the object, unresolved ones give 0 */
ClassStruct *ObjSuperOf(optr o, ClassStruct *cls);
/* where an object's variable data lies in its chunk, from the chunk
 * start (objectVarData.c) */
void ObjVarDataArea(optr o, word *start, word *end);
/* the relocation method of a class (Class_relocMethod, made by goc for
 * "@method XClass, _reloc", whose prototype has a word message): TRUE on
 * error */
typedef Boolean ObjRelocMethod(void *pself, optr oself, word message,
			       word vmRelocType, word frame);
/* Relocate an object block: the output, and every object through its
 * classes' relocation tables and methods (objectReloc.c).  Unrelocate
 * does the reverse.  The handles come from the resources of the block's
 * owner (GeodeResourceHandle). */
void ObjRelocateObjBlock(MemHandle mh, word vmRelocType);
/* for a state file: every reference, whatever the type (objectFile.c) */
void ObjRelocateForFile(MemHandle mh, word vmRelocType, Boolean unreloc);
/* the state file (objectFile.c): TRUE if the file does not fit the
 * process; *extra gets the block of ObjSaveExtraStateBlock */
Boolean ObjAssocVMFile(VMFileHandle file, MemHandle *extra);
void ObjDisassocVMFile(void);
void ObjCloseVMFile(void);
void ObjSaveExtraStateBlock(MemHandle mh);
VMFileHandle ObjStateFile(GeodeHandle gh);
word ObjSavedBlockUserID(MemHandle mh);
/* objectDup.c: put a block on its owner's saved-block list with VM ID
 * `id' (0: a new one: a VM block of the state file, or an odd number) */
void ObjAddToSavedList(MemHandle mh, word id);
/* the optrs in the non-object chunks of a resource block built from `r'
 * (GocChunk shadows) */
void ObjRelocateResourceChunks(MemHandle mh, const GocResource *r);
void ObjUnRelocateObjBlock(MemHandle mh, word vmRelocType);

/* ---------------------------------------------------------------------
 * Composites and links (Object/objectComposite.c, objectLinkable.c),
 * as in metaC.goh.  A link (LinkPart) holds the next sibling, or the
 * parent with LP_IS_PARENT set in the chunk for the last child; a
 * composite (CompPart) holds its first child.  The offsets are those of
 * the C API: the master offset (0: none), and the offsets of the
 * CompPart and LinkPart in that master part.
 * ------------------------------------------------------------------- */
#define LP_IS_PARENT	1
typedef WordFlags CompChildFlags;
#define CCF_MARK_DIRTY	0x8000
#define CCF_REFERENCE	0x7fff
#define CCO_FIRST	0x0000
#define CCO_LAST	0x7FFF
typedef enum {
    OCCT_SAVE_PARAMS_TEST_ABORT = 0,
    OCCT_SAVE_PARAMS_DONT_TEST_ABORT = 2,
    OCCT_DONT_SAVE_PARAMS_TEST_ABORT = 4,
    OCCT_DONT_SAVE_PARAMS_DONT_TEST_ABORT = 6,
    OCCT_ABORT_AFTER_FIRST = 8,
    OCCT_COUNT_CHILDREN = 10
} ObjCompCallType;
typedef Boolean ObjCompCallback(optr parent, optr child, void *cbData);

optr ObjLinkFindParent(optr obj, word masterOffset, word linkOffset);
word ObjCompFindChildByOptr(optr obj, optr childToFind, word masterOffset,
			    word compOffset, word linkOffset);
optr ObjCompFindChildByNumber(optr obj, word childToFind, word masterOffset,
			      word compOffset, word linkOffset);
void ObjCompAddChild(optr obj, optr objToAdd, word flags, word masterOffset,
		     word compOffset, word linkOffset);
void ObjCompRemoveChild(optr obj, optr objToRemove, word flags,
			word masterOffset, word compOffset, word linkOffset);
void ObjCompMoveChild(optr obj, optr objToMove, word flags,
		      word masterOffset, word compOffset, word linkOffset);
Boolean ObjCompProcessChildren(optr obj, optr firstChild,
			       ObjCompCallType stdCallback, void *cbData,
			       word masterOffset, word compOffset,
			       word linkOffset, ObjCompCallback *callback);

/* ---------------------------------------------------------------------
 * General change notification lists (LMem/lmemGCNList.c), as in
 * metaC.goh and gcnlist.goh (Port32 layout: Port32/ABI.md section 13).
 * ------------------------------------------------------------------- */
typedef struct {
    word	GCNLT_manuf;
    word	GCNLT_type;
} GCNListType;
#define GCNLTF_SAVE_TO_STATE	0x0001
typedef struct {
    optr	GCNLE_item;
} GCNListElement;
typedef struct {
    ChunkArrayHeader	GCNLH_meta;
    EventHandle		GCNLH_statusEvent;
    MemHandle		GCNLH_statusData;
    word		GCNLH_statusCount;
    word		GCNLH_reserved[3];	/* elements aligned to 8 */
} GCNListHeader;
typedef struct {
    GCNListType		GCNLOLE_ID;
    ChunkHandle		GCNLOLE_list;
} GCNListOfListsElement;
typedef struct {
    ChunkArrayHeader	GCNLOL_meta;
} GCNListOfListsHeader;
typedef ByteFlags TempMetaGCNFlags;
#define TMGCNF_RELOCATED	0x80
typedef struct {
    ChunkHandle		TMGCND_listOfLists;
    TempMetaGCNFlags	TMGCND_flags;
} TempMetaGCNData;
typedef WordFlags GCNListSendFlags;
#define GCNLSF_SET_STATUS			0x8000
#define GCNLSF_IGNORE_IF_STATUS_TRANSITIONING	0x4000
#define GCNLSF_FORCE_QUEUE			0x2000

/* file change notification (gcnlist.goh) */
typedef enum {
    FCNT_CREATE, FCNT_RENAME, FCNT_OPEN, FCNT_DELETE, FCNT_CONTENTS,
    FCNT_ATTRIBUTES, FCNT_DISK_FORMAT, FCNT_CLOSE, FCNT_BATCH
} FileChangeNotificationType;
/* (gcnlist.def: FileAddStandardPathDirectory and FileDeleteStandardPathDirectory
 * send them; FCND_disk is the StandardPath, no ID; the libraries that take
 * them define the numbers themselves) */
#ifndef FCNT_ADD_SP_DIRECTORY
#define FCNT_ADD_SP_DIRECTORY		9
#endif
#ifndef FCNT_DELETE_SP_DIRECTORY
#define FCNT_DELETE_SP_DIRECTORY	10
#endif
typedef struct {
    DiskHandle		FCND_disk;
    FileID		FCND_id;
    FileLongName	FCND_name;
} FileChangeNotificationData;
typedef struct {
    FileChangeNotificationType	FCBNI_type;
    DiskHandle			FCBNI_disk;
    FileID			FCBNI_id;
    FileLongName		FCBNI_name;	/* create and rename only */
} FileChangeBatchNotificationItem;
typedef struct {
    word			FCBND_end;
    FileChangeBatchNotificationItem FCBND_notifications[1];
} FileChangeBatchNotificationData;

/* the system lists (a kernel block) */
Boolean GCNListAdd(optr OD, ManufacturerID manufID, word listType);
Boolean GCNListRemove(optr OD, ManufacturerID manufID, word listType);
word GCNListSend(ManufacturerID manufID, word listType, EventHandle event,
		 MemHandle dataBlock, GCNListSendFlags flags);
void GCNListClearList(ManufacturerID manufID, word listType);
/* the block of the system lists locked (MemPLock; MemUnlockV it) and
 * one of its lists, or 0 (FindGCNList) */
MemHandle GCNListLockSystemBlock(void);
optr GCNListFindSystemList(MemHandle mh, ManufacturerID manufID,
			   word listType, Boolean create);
/* system lists the kernel uses (gcnlist.goh) */
#define KGCNSLT_TRANSPARENT_DETACH			20
#define KGCNSLT_TRANSPARENT_DETACH_DA			22
#define KGCNSLT_TRANSPARENT_DETACH_IN_PROGRESS		26
#define KGCNSLT_TRANSPARENT_DETACH_FULL_SCREEN_EXCL	28
/* lists in a block: a list of lists */
ChunkHandle GCNListCreateBlock(MemHandle mh);
Boolean GCNListAddToBlock(optr OD, ManufacturerID manufID, word listType,
			  MemHandle mh, ChunkHandle listOfLists);
Boolean GCNListRemoveFromBlock(optr OD, ManufacturerID manufID,
			       word listType, MemHandle mh,
			       ChunkHandle listOfLists);
word GCNListSendToBlock(ManufacturerID manufID, word listType,
			EventHandle event, MemHandle dataBlock, MemHandle mh,
			ChunkHandle listOfLists, GCNListSendFlags flags);
ChunkHandle GCNListFindListInBlock(ManufacturerID manufID, word listType,
				   MemHandle mh, ChunkHandle listOfLists,
				   Boolean createIfNotFound);
void GCNListDestroyBlock(MemHandle mh, ChunkHandle listOfLists);
void GCNListRelocateBlock(MemHandle mh, ChunkHandle listOfLists,
			  MemHandle relocBlock);
Boolean GCNListUnRelocateBlock(MemHandle mh, ChunkHandle listOfLists,
			       MemHandle relocBlock);
/* one list */
ChunkHandle GCNListCreateList(MemHandle mh);
Boolean GCNListAddToList(optr OD, optr list);
Boolean GCNListRemoveFromList(optr OD, optr list);
void GCNListSendToList(optr list, EventHandle event, MemHandle dataBlock,
		       GCNListSendFlags flags);
Boolean GCNListFindItemInList(optr OD, optr list);
void GCNListDestroyList(optr list);
void GCNListRelocateList(optr list, MemHandle relocBlock);
void GCNListUnRelocateList(optr list, MemHandle relocBlock);
/* is `newEv' (with data block `newData') the same status as `oldEv'
 * (with `oldData')?  Then it need not be sent again (geodesEvent.c) */
Boolean CompareStatusEvents(EventHandle newEv, MemHandle newData,
			EventHandle oldEv, MemHandle oldData);

/* ---------------------------------------------------------------------
 * Detach and quit (Object/objectShutdown.c), as in metaC.goh.
 * ------------------------------------------------------------------- */
typedef struct {
    word	DDE_ackCount;
    word	DDE_callerID;
    optr	DDE_ackOD;
    word	DDE_completeMsg;
} DetachDataEntry;
#define MGCNLT_ACTIVE_LIST	0x0000		/* geoworks.h */

void ObjInitDetach(Message msg, optr obj, word callerID, optr ackOD);
void ObjIncDetach(optr obj);
void ObjEnableDetach(optr obj);
/* the MetaClass methods (objectShutdown.c) */
GocMethodThunk MetaAck, MetaDetach, MetaDetachComplete, MetaAppShutdown,
	       MetaShutdownComplete, MetaQuit, MetaQuitAck, MetaFinishQuit;

/* ---------------------------------------------------------------------
 * Geode resources (Geodes/geodesResource.c).  GeodeLoad registers the
 * handles of a geode it loads; tests that build resources without a
 * geode module register theirs.
 * ------------------------------------------------------------------- */
/* handles[0] is the geode's process (core block), as in
 * __goc_resource_handles; the table must stay valid (NULL: forget) */
void GeodeSetResourceHandles(GeodeHandle gh, const Handle *handles,
			     word count);
/* the handle of resource `res' of a geode (GOCR_PROCESS_RES: the
 * process); 0 if the geode or resource is not known */
Handle GeodeResourceHandle(GeodeHandle gh, word res);
/* the resource number of `h' in a geode, or -1 */
sdword GeodeHandleToResource(GeodeHandle gh, Handle h);
word GeodeResourceCount(GeodeHandle gh);	/* entries, process included */
/* the ui-object resources run by `from' to `to'; how many
 * (geodesResource.c) */
word GeodeSubstituteUIThread(GeodeHandle gh, ThreadHandle from,
			     ThreadHandle to);

/*
 * Unrelocated references in object blocks written to files (VM files,
 * state; objectReloc.c, ABI.md section 13d): GOCR_UNRELOCATED, a source
 * and an index.  KUR_RESOURCE is what goc -cg writes (a resource number
 * of the owner, GOCR_PROCESS_RES the process).
 */
#define KUR_SHIFT		28
#define KUR_INDEX_MASK		0x0fffffffu
#define KUR_MAKE(src, idx)	(GOCR_UNRELOCATED | ((dword) (src) << KUR_SHIFT) \
				 | (dword) (idx))
#define KUR_SOURCE(v)		((word) (((v) >> KUR_SHIFT) & 7))
#define KUR_INDEX(v)		((dword) (v) & KUR_INDEX_MASK)
enum {
    KUR_RESOURCE,	/* resource number of the owner */
    KUR_SAVED,		/* a saved block: its VM ID (ORS_VM_HANDLE) */
    KUR_VM,		/* a block of the same VM file: its VM block handle
			 * (ORS_NON_STATE_VM) */
    KUR_UNKNOWN,	/* any other block: handle >> 4 (ORS_UNKNOWN_BLOCK) */
    KUR_ENTRY_OWNER,	/* exported entry of the owner */
    KUR_ENTRY_LIBRARY,	/* library << 16 | its entry (ORS_LIBRARY) */
    KUR_ENTRY_KERNEL	/* entry of the kernel (ORS_KERNEL) */
};
/* geodesLoad.c: an exported entry of `owner', its libraries or the
 * kernel as KUR_ENTRY_* (FALSE if it is none), and back (NULL) */
Boolean GeodeEntryToReloc(GeodeHandle owner, const void *addr, dword *code);
GeodeHandle GeodeEntryLibrary(GeodeHandle owner, word index);
int GeodeEntryLibraryIndex(GeodeHandle owner, GeodeHandle lib);
const void *GeodeRelocToEntry(GeodeHandle owner, dword code);

/* ---------------------------------------------------------------------
 * Geodes (Geodes/geodesLoad.c, geodesLibrary.c, geodesAccess.c; after
 * geodesLoad.asm, geodesLibrary.asm, geodesAccess.asm).  Port32/ABI.md
 * section 7.
 *
 * The core block of a geode is a fixed block that owns itself; its
 * handle is the geode handle, and its HM_otherInfo the first thread of
 * a process.  The GEOS data of the module (__geos_module) stays in the
 * module; the core block holds what the kernel keeps per geode.
 * ------------------------------------------------------------------- */
struct ghal_module;

/* no error (GeodeLoadError has no such value; GeodeLoad sets *err only
 * meaningfully when it fails) */
#define GLE_OK	GLE_LAST_GEODE_LOAD_ERROR

typedef Boolean GeodeLibraryEntry(LibraryCallType ty, GeodeHandle client);

typedef struct {
    GeodeHandle		GC_handle;
    GeodeHandle		GC_next;	/* the list of loaded geodes */
    struct ghal_module	*GC_module;
    const void		*GC_info;	/* the GeosModuleInfo (geosmod.h) */
    char		GC_name[GEODE_NAME_SIZE + GEODE_NAME_EXT_SIZE];
    GeodeAttrs		GC_attrs;	/* with GA_*_INITIALIZED */
    word		GC_refCount;
    word		GC_threadCount;
    Boolean		GC_freePending;	/* freed by its own last thread's exit */
    Boolean		GC_freeing;	/* GeodeFreeLow is under way: not found */
    Handle		GC_savedBlocks;	/* SIG_SAVED_BLOCK list (objectDup.c) */
    VMFileHandle	GC_vmHandle;	/* the state file (PH_vmHandle) */
    ThreadHandle	GC_uiThread;	/* runs the ui-object resources and
					 * VM_SAVED_UI blocks (PH_uiThread;
					 * 0: the process thread) */
    word		GC_uiData;	/* GeodeGet/SetUIData (PH_uiData) */
    word		GC_heapSpace;	/* the heap space of an application,
					 * K (GHV_heapSpace) */
    word		*GC_privData;	/* geode private data (geodesPriv.c) */
    word		GC_privWords;
    GeodeHandle		GC_parentProcess;	/* the process that loaded it
						 * (GH_parentProcess) */
    word		GC_libraryCount;
    GeodeHandle		GC_libraries[1];	/* GC_libraryCount of them
						 * (0: not loaded, noload) */
} GeodeCore;

/* The core block of a loaded geode, or NULL. */
GeodeCore *GeodeCoreOf(GeodeHandle gh);
/* geodesPriv.c: the geode's private data and slots go */
void GeodePrivExit(GeodeHandle gh);
/* GeodeLoad takes a geode from an image the program registered by name
 * (the file name; for a library its permanent name) before it looks for
 * the file.  The image must stay valid; a NULL image drops the name. */
void GeodeRegisterImage(const char *name, const void *image, dword size);
Boolean GeodeHasImage(const char *name);
/* the threads of a geode (threadThread.c): the last thread of a process
 * to exit frees it */
void GeodeAddThread(GeodeHandle gh);
void GeodeRemoveThread(GeodeHandle gh, word exitCode);
/* geodesLibrary.c: use a library by permanent name for a geode being
 * loaded (no LCT_NEW_CLIENT), and drop such a reference */
GeodeHandle GeodeUseLibraryLow(const char *pname, word protoMajor,
			       word protoMinor, GeodeLoadError *err);
void GeodeFreeLibraryLow(GeodeHandle gh);
Boolean GeodeNotifyLibraries(GeodeHandle gh, LibraryCallType ty);
/* geodesLibrary.c: GeodeUseLibrary/Driver(PermName): use a geode of type
 * `attr' by file name (loaded if need be) or by permanent name (loaded
 * already), check its protocol */
GeodeHandle GeodeUseCommon(const char *name, Boolean permName,
			   GeodeAttrs attr, word protoMajor, word protoMinor,
			   GeodeLoadError *err);
/* geodesDriver.c: DR_INIT for a driver being loaded (GLE_OK or the
 * error), DR_EXIT for one being freed, and DR_EXIT for the system
 * drivers */
GeodeLoadError GeodeInitDriver(GeodeHandle gh, dword appInfo);
void GeodeExitDriver(GeodeHandle gh);
void GeodeExitSystemDrivers(void);
/* geodesLoad.c: the loaded geodes; of them processes, libraries and
 * drivers (SysGetInfo) */
void GeodeCount(word *total, word *processes, word *libraries,
		word *drivers);
/* IM/imScreenSaver.c: the screen saver delay (SysGetInfo) */
word ImGetScreenSaverDelay(void);
/* geodesLoad.c: the lock of the geode list (reentrant) */
void GeodeLock(void);
void GeodeUnlock(void);

/* the heap space scheme (heapInit.c, geodesLoad.c): the heap's size
 * for applications in K, whether it is enforced ([heapspace]) */
extern sdword heapSize;
extern Boolean heapSpaceLimitsEnforced;
void InitHeapSize(void);
/* the start of an AppLaunchBlock (alb.goh), for the heap space check */
typedef struct {
    PathName		KALB_fileName;
    FileLongName	KALB_stateFile;
    DiskHandle		KALB_diskHandle;
    byte		KALB_savedDiskData[1];
    word		KALB_appMode;
    byte		KALB_launchFlags;
} KernelAppLaunchHead;
#define KALF_DESK_ACCESSORY	0x20	/* ALF_DESK_ACCESSORY (ui.goh) */
/* geodesLoad.c: find a loaded geode by the first `n' characters of its
 * permanent name and extension; the caller holds the geode lock */
GeodeHandle GeodeFindLow(const char *name, word n, GeodeAttrs attrMatch,
			 GeodeAttrs attrNoMatch);
/* geodesLoad.c: load a geode from its image or file (the geode lock
 * held) */
GeodeHandle GeodeLoadLow(const char *name, GeodeAttrs attrMatch,
			 GeodeAttrs attrNoMatch, word priority, dword appInfo,
			 GeodeLoadError *err);
/* geodesLoad.c: free a geode whose reference count or last thread is
 * gone */
void GeodeFreeLow(GeodeHandle gh);
/* ---------------------------------------------------------------------
 * Files (File/)
 * ------------------------------------------------------------------- */

#define HOST_PATH_SIZE	512	/* a path on the host */

#include <Internal/fsDriver.h>	/* drives, disks, file system drivers */

/* a current path: a standard path (or SP_TOP) and the directories below
 * it, separated by '\\' (filePath.c) */
typedef struct KPath {
    struct KPath *KP_next;	/* FilePushDir stack */
    DiskHandle	KP_disk;	/* a StandardPath (odd) or a disk */
    char	KP_tail[PATH_BUFFER_SIZE];	/* below it */
} KPath;

/* an open file; SIG_FILE handles point to it (HE_addr), several after
 * FileDuplicateHandle (fileOpenClose.c).  KF_file is what its file
 * system driver keeps (CInclude/Internal/fsDriver.h). */
typedef struct KFile {
    FSDFile	KF_file;
    word	KF_refs;
    Boolean	KF_written;	/* FCNT_CONTENTS when it is closed */
} KFile;

/* an open VM file; its SIG_VM handle (the VMFileHandle, owned by the
 * process that opened it) points to it, and owns the memory of its
 * blocks (VMem/) */
typedef struct KVMFile {
    struct KVMFile *VF_next;	/* all open VM files */
    Handle	VF_handle;	/* the SIG_VM handle */
    FileHandle	VF_file;
    byte	*VF_hdr;	/* the VM header as in the file */
    word	VF_hdrAlloc;	/* bytes allocated for VF_hdr */
    MemHandle	*VF_mem;	/* memory of each block table entry */
    byte	*VF_dirty;	/* each entry: written since the update */
    word	VF_refs;	/* VMOpen of an open file */
    Boolean	VF_readOnly;
    Boolean	VF_hdrDirty;
    FSDDisk	*VF_disk;	/* the file: its disk and FEA_FILE_ID */
    dword	VF_id;
    /* VMSetReloc: relocates blocks that are no object blocks */
    void	(*VF_reloc)(VMFileHandle file, VMBlockHandle block,
			    MemHandle mh, void *data, word type);
    ThreadHandle VF_execThread;	/* VMSetExecThread: runs object blocks */
    word	VF_updateCount;	/* VMFH_updateCounter as last seen */
    SemaphoreHandle VF_exclSem;	/* VMGrabExclusive (0 until used) */
    ThreadHandle VF_exclOwner;
    word	VF_exclCount;
    word	VF_exclOp;	/* the owner's VMOperation */
    word	VF_dirtyLimit;	/* VMSetDirtyLimit (not enforced) */
    Boolean	VF_noBackup;	/* VMUpdateNoBackup: written in place */
    /* IVMF_NOTIFY_OWNER_ON_DIRTY: a VMA_NOTIFY_DIRTY file that is clean
     * since its last update; the first change sends its owner
     * MSG_META_VM_FILE_DIRTY (VMNotifyDirty) */
    Boolean	VF_notifyDirty;
} KVMFile;

void VMFreeHandle(Handle vm);	/* vmemHigh.c: close for a freed geode */

void KernelSetError(word error);	/* threadThread.c: ThreadGetError */
/* filePath.c */
/* SP_TOP on the host: the drive of the GEOS top directory (HostFS) */
void FileSetTopHostPath(const char *hostPath);
DiskHandle FileTopDisk(void);
/* Initfile/initfileHigh.c: forget the init files read; the next init
 * file routine reads them again (after FileSetTopHostPath) */
void InitFileReset(void);
/* FSD/fsdInit.c: the primary file system driver ([system] primaryFSD
 * of the init file: the layout of HostFS names) */
void FSDLoadPrimary(void);
/* the disk of a GEOS path (relative to the current path, or to the
 * root of its disk if it starts with '\\', or "drive:") and the path on
 * it from its root, "\\" separated; NULL with the error set */
FSDDisk *FileResolve(const char *path, char *out, size_t size);
/* the same relative to the root of `disk' (0: FileResolve) */
FSDDisk *FileResolveOn(DiskHandle disk, const char *path, char *out,
		       size_t size);
#define FILE_DISK_PATH_SIZE	(PATH_BUFFER_SIZE + 2)
/* A path relative to a standard path has places: the directory below
 * the top, then those of [paths] (FileInitStdPaths).  FileResolve gives
 * place 0; FileResolvePlace place n (NULL with *end set when there are
 * no more).  FileOpOnPath calls op at each place until it returns other
 * than ERROR_FILE_NOT_FOUND or ERROR_PATH_NOT_FOUND, and returns that. */
typedef word FileOpFunc(FSDDisk *disk, const char *diskPath, void *data);
FSDDisk *FileResolvePlace(const char *path, word n, char *out, size_t size,
			  Boolean *end);
word FileOpOnPath(const char *path, FileOpFunc *op, void *data);

/* File/fileNotify.c: file change notification after an operation */
Boolean FSDGenerateNotify(FileChangeNotificationType type, DiskHandle disk,
			  FileID id, const char *name);
Boolean FSDCheckOpenCloseNotifyEnabled(void);
FileID FileIDOf(FSDDisk *d, const char *dp);
FileID FileIDOfOpen(FSDFile *f);
const char *FileNameOf(const char *dp);
void FileNotifyCreate(FSDDisk *d, const char *dp);
void FileNotify(FileChangeNotificationType type, FSDDisk *d, FileID id);
/* the first place of path (relative to the root of disk, 0: to the
 * current path) where it exists, else place 0 */
FSDDisk *FileLocate(DiskHandle disk, const char *path, char *out,
		    size_t size);
/* the same, with the DirPathInfo of where it is (FEA_PATH_INFO) */
FSDDisk *FileLocateInfo(DiskHandle disk, const char *path, char *out,
			size_t size, DirPathInfo *info);
/* FSPathLinkData: the target of the link a file system driver met
 * (FSDLinkEncountered), per thread */
typedef struct KLink {
    word	KL_diskSize;		/* 0: the path has the drive */
    Boolean	KL_tooLong;
    byte	KL_disk[FSD_SAVED_DISK_MAX];
    char	KL_path[FILE_DISK_PATH_SIZE];
} KLink;
/* fileUtils.c: its disk (restored; SP_TOP for a path with a drive name)
 * and path; 0 with the error set */
DiskHandle FileGetLinkDataCommon(char *path, size_t size);
/* the same, with a link at the end followed too */
FSDDisk *FileLocateTarget(DiskHandle disk, const char *path, char *out,
			  size_t size);
/* the directories of the standard paths from [paths] of the init files */
void FileInitStdPaths(void);
/* FileAddStandardPathDirectory / FileDeleteStandardPathDirectory (asm
 * only, no C prototype in file.h): a directory with a drive name as
 * the first place of sp after the one below the top, or no more */
word FileAddStandardPathDirectory(const char *path, StandardPath sp,
				  word flags);
word FileDeleteStandardPathDirectory(const char *path, StandardPath sp);
/* the directory name of a standard path and its parent (NULL,
 * SP_NOT_STANDARD_PATH if it is none) */
const char *FileStdPathName(StandardPath sp);
StandardPath FileStdPathParent(StandardPath sp);
void FileThreadInit(KThread *t, KThread *creator);
void FileThreadExit(KThread *t);
/* fileIO.c: FileDateAndTime of a time and back, and of now */
struct ghal_datetime;
FileDateAndTime FilePackDate(const struct ghal_datetime *dt);
void FileUnpackDate(FileDateAndTime fdat, struct ghal_datetime *dt);
FileDateAndTime FileNow(void);
/* fileOpenClose.c: close a file handle of a geode that is freed */
void FileFreeHandle(FileHandle fh);
KFile *FileOf(FileHandle fh);
/* the record locks of an open file freed (fileIO.c) */
void FileUnlockAll(KFile *kf);
/* FileCopyExtAttributes (fileIO.asm; no C binding): those of the open
 * file to the named one (fileEA.c) */
word FileCopyExtAttributes(FileHandle fh, const char *path);

/* geodesLoad.c: the module data of resource `res' of a geode and its
 * RESF_* flags; NULL if it has none (not a loaded geode, code) */
const GocResource *GeodeResourceImage(GeodeHandle gh, word res, word *resf);

/* A process thread (ProcCreate of geodesProcess.asm): it runs the events
 * of `qh' with `cls' for messages to the thread, its queue and its
 * process.  It is created stopped but attached to the queue, so events
 * reach it at once; KernelThreadRun starts it. */
ThreadHandle KernelEventThreadCreate(QueueHandle qh, ClassStruct *cls,
				     ThreadPriority priority, word stackSize,
				     GeodeHandle owner);
void KernelThreadRun(ThreadHandle th);

/* The input manager (IM/imInit.c): its thread, made stopped at the boot
 * before the drivers, and started once they are loaded. */
void KernelImInit(void);
/* Graphics/graphicsInit.c: the fonts (after the standard paths) */
void GrInitFonts(void);
void GrInitDefaultFont(void);
/* Graphics/graphicsFontDriver.c: [system] font */
void GrLoadFontDrivers(void);
void KernelImStart(void);
/* Local/localInit.c: the localization settings of geos.ini */
void LocalInit(void);

/* ---------------------------------------------------------------------
 * LMem (LMem/lmemCode.c, after lmemCode.asm).  Port32/ABI.md section 10.
 * ------------------------------------------------------------------- */
/* Check the structure of an LMem block (fatal CORRUPTED_LMEM_BLOCK). */
void LMemValidate(MemHandle mh);
/* Build the LMem block of a resource made by goc -cg (header, handle
 * table, chunks in handle order).  Optrs in it stay unrelocated. */
/* ElementArrayAddElement with the size of a variable-sized element
 * (lmemElementArray.c) */
word ElementArrayAddElementSized(optr arr, void *element, word size,
				 dword callbackData,
				 Boolean (*callback)(void *elementToAdd,
						     void *elementFromArray,
						     dword valueForCallback));
/* LMem blocks in files in the DOS16 layout (VM files): the size of the
 * image (0: too large), the image, and a block owned by `owner' from an
 * image (0 if it is not a valid LMem block); gapLen bytes at gapAt of
 * the header are not in the file (0: none) */
ChunkHandle LMemAllocAt(MemHandle mh, ChunkHandle ch, word chunkSize);
/* chunk handles in the file are this much lower than in memory (the
 * Port32 LMemBlockHeader is larger than the 16 bytes of DOS16) */
#define LMEM_DOS16_DELTA	((word) (sizeof(LMemBlockHeader) - 16))
word LMemDOS16Size(MemHandle mh, word gapLen);
word LMemToDOS16(MemHandle mh, byte *out, word gapAt, word gapLen);
/* Heap/heapCompress.c: one LZG stream, at most cap bytes written; the
 * bytes of the source in *used (may be NULL); the bytes it holds */
dword LZGUncompressBounded(byte *dst, dword cap, const byte *src,
			   dword *used);
MemHandle LMemFromDOS16(const byte *img, word size, Handle owner,
			word gapAt, word gapLen);
/* an LMem block of a DOS16 VM file that lacks VMBF_LMEM (the element
 * blocks of transfer items) */
Boolean LMemIsDOS16VMImage(const byte *img, word size);
Boolean LMemReloadResourceBlock(MemHandle mh, const GocResource *r);
Boolean GeodeReloadResource(MemHandle mh);
MemHandle LMemCreateResourceBlock(const GocResource *r, GeodeHandle owner,
				  HeapFlags hf, HeapAllocFlags haf);

/* ---------------------------------------------------------------------
 * The database manager on VM files (DBase/, VMem/vmemHigh.c)
 * ------------------------------------------------------------------- */
VMBlockHandle VMGetDBMap(VMFileHandle file);
void VMSetDBMap(VMFileHandle file, VMBlockHandle block);
/* VMBF_UNGROUPED_AVAIL: an ungroup group with room again, and finding
 * one (the flag is cleared; 0 if none) */
void VMMarkUngroupAvail(VMFileHandle file, VMBlockHandle block);
VMBlockHandle VMFindAvailUngroup(VMFileHandle file);
/* DBCheckDBFile: whether the DB blocks of a file just opened are sane */
Boolean DBCheckDBFile(VMFileHandle file);

/* ---------------------------------------------------------------------
 * Starting the kernel (Boot/bootInit.c)
 * ------------------------------------------------------------------- */

/* InitGeos: the first thread, the top directory (a host path), the
 * primary file system driver and its drives, [paths], the UI, and the
 * process the command tail names (after its "/" switches).  Returns that
 * process, or 0 (with its error, GLE_OK if the tail names none). */
GeodeHandle KernelBoot(const char *topHostPath, const char *cmdTail,
		       GeodeLoadError *err);
/* wait until no process is left or GEOS has ended; the exit flags */
word KernelRun(void);
/* the UI library (BootLoadUI, also for the tests of the UI process), or
 * 0; set while BootLoadUI loads it; the thread that booted */
extern GeodeHandle kernelUIHandle;
extern Boolean kernelLoadingUI;
void BootLoadUI(void);
extern ThreadHandle kernelBootThread;

/* The command tail (Sys/sysInit.c), set first by KernelBoot: the
 * switches of the loader and the kernel.  SysCheckArg: is "/<arg>"
 * there, exactly (SysCheckArg of sysInit.asm, case counts);
 * SysFindArgPrefix: the rest of the first switch "/<prefix>..." (the
 * prefix's letters in either case, as the loader's scans), up to a
 * blank or the end, in buf; FALSE if there is none.  SysInitArgs: the
 * flags of /s, /r and /log in sysConfig (InitSys). */
void SysSetCommandTail(const char *tail);
Boolean SysCheckArg(const char *arg);
Boolean SysFindArgPrefix(const char *prefix, word nth, char *buf,
			 word size);
void SysInitArgs(void);

/* Ending GEOS (Boot/bootBoot.c, Sys/sysMisc.c): EndGeos with KEF_* and
 * a reason (or NULL); it returns only on the boot thread */
#define KEF_DIRTY	0x0001	/* not a clean exit */
#define KEF_RESET	0x0002	/* the machine should reboot */
#define KEF_POWER_OFF	0x0004	/* it may be switched off */
extern word kernelExitFlags;
extern byte exitFlags;		/* Boot/bootVariable.c: SysSetExitFlags */
void EndGeos(word flags, const char *reason);
Boolean KernelEnded(void);
const char *KernelExitMessage(void);	/* "" if none */
/* in the top while GEOS runs (sysSemaphoreFile); SysGetConfig's flags */
#define KERNEL_ACTIVE_FILE	"GEOS_ACT.IVE"
extern ByteFlags sysConfig;	/* Sys/sysVariable.c: SysConfigFlags */

/* bootInit.c and bootInitfile.c */
GeodeHandle BootLoadDriver(const char *name, StandardPath sp,
	word major, word minor);
void BootLoadKeyboardDriver(void);
/* [system] penBased, inkTimeout, penWidth, autoCursorCentering
 * (bootInitfile.c, the variables in bootVariable.c) */
void BootLoadPenDefaults(void);
extern Boolean penBoolean;
extern word penTimeout;
extern word inkDefaultWidthAndHeight;
extern byte autoCenterBoolean;

/* fileEA.c and fileFile.c */
word FileEADone(word e);
Boolean FileDiskAttr(FSDDisk *d, DirPathInfo info, FileExtendedAttribute attr,
	void **bufferP, word *sizeP, FileExtAttrDesc *rest,
	MemHandle *mhP, word *e);

/* filePath.c and fileUtils.c */
KPath *FileCurPath(void);
word FileOpOnPlacesN(DiskHandle base, const char *tail, const char *path,
	FileOpFunc *op, void *data, word depth);

/* geodesDriver.c and geodesAccess.c */
DriverInfoStruct *GeodeDriverTable(GeodeHandle gh);

/* objectClass.c and objectUtils.c */
ClassStruct *ObjClassOfObj(optr o);
int ObjCallClassLow(ClassStruct *cls, optr oself, int isObj, Message msg,
	const void *params, void *reply);

/* objectFile.c and objectDup.c */
GeodeHandle ObjCurProcess(void);

/* FSD/fsdVariable.c: for fileNotify.c and fsdFile.c */
extern word openCloseNotificationCount;
void FSDSendNotify(FileChangeNotificationType type, MemHandle block);
MemHandle FSDNewBatch(void);

/* heapErrorCheck.c and fileEC.c */
void ECCheckHandleType(Handle h, byte type, Boolean nullOk);
void ECCheckReservationHandle(ReservationHandle h);

/*
 * A place in the child list: the object whose field holds it (the
 * composite, or the previous child) and the offset of that field.
 */
typedef struct {
    optr	owner;
    word	offset;
} ObjCompPlace;

/* objectComposite.c and objectC.c */
int ObjIsParentLink(optr link);
optr ObjPlaceGet(const ObjCompPlace *pl, word masterOffset);
ObjCompPlace ObjFindLocation(optr comp, word n, word masterOffset,
	word compOffset, word linkOffset);
Boolean ObjCompFindChildLow(optr comp, optr child, word masterOffset,
	word compOffset, word linkOffset, ObjCompPlace *pl,
	word *pos);

/* objectDup.c and geodesResource.c */
const GocResource *GeodeResourceOf(MemHandle mh, word *resf);
void GeodeDupFlags(word resf, HeapFlags *hf, HeapAllocFlags *haf);

/* the LMem files (lmemCode.c, lmemChunkArray.c, lmemElementArray.c) and
 * lmemC.c */
byte *LMemBlockOf(MemHandle mh);
word *LMemEntryOf(byte *b, ChunkHandle ch);
word LMemDataOf(byte *b, ChunkHandle ch);
ChunkArrayHeader *LMemCArrayHdr(optr arr);
ElementArrayHeader *LMemEArrayHdr(optr arr);

/* Geodes/geodesUtils.c: the drivers' DR_EXIT at the end (bootBoot.c) */
void RemoveGeodes(void);

#endif /* KERNELC_H */
