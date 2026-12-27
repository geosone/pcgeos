/*
 * ghal.h -- GEOS Hardware Abstraction Layer, C interface (draft, API 1).
 *
 * The only place where the 32/64-bit GEOS kernel touches its host.  Each
 * host (dos32, linux, win32/win64, later gonware) implements this file in
 * Ghal/<Backend>/.  Design: Port32/GHAL-Concept.md, sections 4 and
 * 4.6; the asm side for the 16-bit kernel is Include/Internal/ghal.def.
 *
 * Conventions:
 *   - Functions that can fail return ghal_status (GHAL_OK == 0) or NULL.
 *   - Nothing here is GEOS-specific beyond the needs of the kernel; the
 *     kernel builds handles, threads and the heap on top of it.
 *   - A backend may return GHAL_ERR_UNSUPPORTED for what its host cannot
 *     offer (e.g. ghal_irq sources other than GHAL_IRQ_TICK).
 */
#ifndef GHAL_H
#define GHAL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GHAL_API_VERSION 1

typedef enum ghal_status {
    GHAL_OK = 0,
    GHAL_ERR_NOMEM,         /* out of memory */
    GHAL_ERR_INVAL,         /* bad argument */
    GHAL_ERR_UNSUPPORTED,   /* not available on this host */
    GHAL_ERR_HOST,          /* host call failed for another reason */
    GHAL_ERR_FORMAT,        /* not a module of this host's format */
    GHAL_ERR_UNRESOLVED,    /* a module imports a name nobody provides */
    GHAL_ERR_NOTFOUND,      /* no such file or directory */
    GHAL_ERR_EXISTS,        /* it exists already */
    GHAL_ERR_ACCESS,        /* access denied, read-only, in use */
    GHAL_ERR_NOSPACE,       /* the disk is full */
    GHAL_ERR_NOTEMPTY,      /* directory not empty */
    GHAL_ERR_ISDIR,         /* a directory where a file was expected */
    GHAL_ERR_NOTDIR,        /* a file where a directory was expected */
    GHAL_ERR_END            /* no more entries (ghal_fs_readdir) */
} ghal_status;

/* ---------------------------------------------------------------------
 * ghal_mem -- memory blocks for the kernel heap
 *
 * One host allocation per heap block (as GPMI_CALL_ALLOCATE_BLOCK in the
 * pm16 kernel).  A block never moves unless ghal_mem_resize moves it, so a
 * locked GEOS block is a plain pointer.
 *
 * Code needs GHAL_MEM_PAGED: such blocks are page aligned and are the only
 * ones ghal_mem_protect accepts.  Plain blocks are cheaper (no page
 * rounding) and always readable and writable; they are aligned like malloc
 * (16 on 64-bit hosts, 8 on armhf; at least double aligned).
 * ------------------------------------------------------------------- */

enum {
    GHAL_PROT_NONE = 0,
    GHAL_PROT_R    = 1,
    GHAL_PROT_W    = 2,
    GHAL_PROT_X    = 4,
    GHAL_PROT_RW   = GHAL_PROT_R | GHAL_PROT_W,
    GHAL_PROT_RX   = GHAL_PROT_R | GHAL_PROT_X
};

enum {
    GHAL_MEM_ZERO  = 1,     /* clear the block */
    GHAL_MEM_PAGED = 2      /* page aligned; may be passed to ghal_mem_protect */
};

typedef struct ghal_mem_info {
    uint64_t total;         /* memory GEOS may use, bytes (0 = unknown) */
    uint64_t available;     /* currently available, bytes (0 = unknown) */
    uint32_t page_size;     /* host page size */
} ghal_mem_info;

/* Allocate size bytes (size > 0), readable and writable.  NULL on failure. */
void       *ghal_mem_alloc(size_t size, unsigned flags);
/* Change the size; may move the block.  NULL on failure (block unchanged).
 * A paged block stays paged and becomes GHAL_PROT_RW. */
void       *ghal_mem_resize(void *block, size_t size);
/* Release a block from ghal_mem_alloc/ghal_mem_resize.  NULL is ignored. */
void        ghal_mem_free(void *block);
/* Size passed to the last alloc/resize (for error checking). */
size_t      ghal_mem_size(const void *block);
/* Set the protection of a whole paged block (e.g. GHAL_PROT_RX for code
 * after relocation, GPMI_CALL_CONVERT_TO_CODE_BLOCK). */
ghal_status ghal_mem_protect(void *block, unsigned prot);
/* The same for the pages [offset, offset + len) of a paged block; offset
 * must be a multiple of the page size, len is rounded up. */
ghal_status ghal_mem_protect_range(void *block, size_t offset, size_t len,
                                   unsigned prot);
ghal_status ghal_mem_get_info(ghal_mem_info *info);

/* ---------------------------------------------------------------------
 * ghal_time -- clocks.  The tick source for the scheduler is part of
 * ghal_irq (an event source), not of this group.
 * ------------------------------------------------------------------- */

typedef struct ghal_datetime {
    uint16_t year;          /* e.g. 2026 */
    uint8_t  month;         /* 1..12 */
    uint8_t  day;           /* 1..31 */
    uint8_t  hour, minute, second;
    uint8_t  weekday;       /* 0 = Sunday */
} ghal_datetime;

/* Monotonic time in nanoseconds since an arbitrary start. */
uint64_t    ghal_time_monotonic_ns(void);
/* Local wall clock time (DOS: int 21h/2Ah,2Ch or the RTC). */
ghal_status ghal_time_get_local(ghal_datetime *dt);

/* ---------------------------------------------------------------------
 * ghal_crit -- critical sections; replaces INT_OFF/INT_ON.
 *
 * Nestable.  Excludes the interrupt context (ghal_irq handlers) and, on
 * hosts with threads, every other GEOS thread.  dos32: cli/sti with a
 * nesting count.
 * ------------------------------------------------------------------- */

void        ghal_crit_enter(void);
void        ghal_crit_leave(void);

/* ---------------------------------------------------------------------
 * ghal_ctx -- execution contexts for GEOS threads (GHAL-Concept.md 4.1).
 *
 * The GEOS scheduler stays in the kernel; the GHAL only runs contexts.
 * Exactly one context runs at a time: ghal_ctx_switch stops the caller
 * and runs the target.  dos32: own stacks and a context switch.  Hosts
 * with threads: one host thread per context, handed a baton.
 *
 * ghal_ctx_switch may be called inside ghal_crit.  The nesting of
 * ghal_crit belongs to the context: the target continues with the depth
 * it had when it switched away (a new context starts with depth 0), the
 * caller gets its own back when it runs again.
 * ------------------------------------------------------------------- */

typedef struct ghal_ctx ghal_ctx;
typedef void (*ghal_ctx_entry)(void *arg);

/* The running context.  The first call makes one for the program's own
 * thread.  Not from a ghal_irq handler. */
ghal_ctx   *ghal_ctx_self(void);
/* A new context that starts in fn(arg) when it is first switched to.
 * fn must not return; it ends with ghal_ctx_exit.  stack_size 0: the
 * default (64K at least). */
ghal_status ghal_ctx_create(ghal_ctx_entry fn, void *arg, size_t stack_size,
                            ghal_ctx **out);
/* Stop the caller and run `to' (not the caller).  Returns when another
 * context switches back. */
void        ghal_ctx_switch(ghal_ctx *to);
/* End the calling context and run `to'.  Another context releases the
 * ended one with ghal_ctx_destroy. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noreturn))
#endif
void        ghal_ctx_exit(ghal_ctx *to);
/* Release a context that has ended or never ran (not the running one). */
void        ghal_ctx_destroy(ghal_ctx *c);

/* Called inside ghal_crit when no GEOS thread can run: wait for the next
 * asynchronous event (a ghal_irq handler) with the critical section
 * released, return inside it.  May return early. */
void        ghal_idle(void);
/* A routine ghal_idle calls first, with the critical section released
 * and interrupts on (NULL: none): the kernel's call of the power
 * driver's DR_POWER_IDLE, which may halt the CPU until the next
 * interrupt (dos32: hltpwr, APM's CPU idle), as the asm kernel's Idle
 * did.  It returns after an interrupt at the latest. */
void        ghal_idle_set_hook(void (*hook)(void));

/* ---------------------------------------------------------------------
 * ghal_hostlock -- serialize calls into non-reentrant host services;
 * replaces SysLockBIOS/SysUnlockBIOS.  Nestable.
 * ------------------------------------------------------------------- */

void        ghal_hostlock_enter(void);
void        ghal_hostlock_leave(void);

/* ---------------------------------------------------------------------
 * ghal_irq -- asynchronous event sources.
 *
 * dos32: hardware IRQ vectors.  Other hosts: a host thread or the event
 * loop calls the handler between ghal_irq_enter/ghal_irq_exit, serialized
 * against ghal_crit like a real interrupt.  SysCatchInterrupt and
 * SysCatchDeviceInterrupt are built on this.
 * ------------------------------------------------------------------- */

typedef void (*ghal_irq_handler)(void *ctx);
typedef struct ghal_irq_source ghal_irq_source;

enum {
    GHAL_IRQ_TICK = 0,      /* scheduler tick (dos32: IRQ0 / PIT) */
    GHAL_IRQ_INPUT = 1,     /* ghal_input has events (every host) */
    GHAL_IRQ_AUDIO = 2,     /* ghal_audio has room (hosts with it) */
    GHAL_IRQ_SERIAL = 3,    /* a ghal_serial port has events (hosts
                             * with it) */
    GHAL_IRQ_PARALLEL = 4   /* a ghal_parallel port took data (hosts
                             * with it) */
};
/* A hardware interrupt line (0-15) of the PCs' interrupt controllers;
 * only where ghal_caps() has GHAL_CAP_HW_IRQ (dos32).  The first handler
 * of a line hooks its vector and unmasks the line, the last one detached
 * masks it as it was and gives the vector back.  The handlers run with
 * interrupts off, inside ghal_crit; GHAL sends the end of interrupt to
 * the controller(s) after them.  A line is not shared with the handler
 * that was there before (no chaining). */
#define GHAL_IRQ_HW(line)   (0x100 + (line))
#define GHAL_IRQ_HW_LINES   16

ghal_status ghal_irq_attach(int source, ghal_irq_handler fn, void *ctx,
                            ghal_irq_source **out);
/* Not from inside a handler. */
ghal_status ghal_irq_detach(ghal_irq_source *src);
/* Tick rate of GHAL_IRQ_TICK in Hz (GEOS uses 60). */
ghal_status ghal_irq_set_tick_rate(unsigned hz);
/* Non-zero while the caller runs a ghal_irq handler (the kernel must
 * not switch contexts there; it reschedules when the handler is done). */
int         ghal_irq_active(void);

/* ---------------------------------------------------------------------
 * ghal_fault -- CPU exceptions.
 * dos32: DPMI exceptions; linux: SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGTRAP;
 * windows: vectored exception handler.
 * ------------------------------------------------------------------- */

typedef enum ghal_fault_kind {
    GHAL_FAULT_ACCESS,      /* invalid memory access */
    GHAL_FAULT_DIVIDE,      /* integer divide error */
    GHAL_FAULT_ILLEGAL,     /* invalid instruction */
    GHAL_FAULT_BREAKPOINT,  /* breakpoint / trap */
    GHAL_FAULT_FPU          /* floating point exception */
} ghal_fault_kind;

typedef struct ghal_fault_info {
    ghal_fault_kind kind;
    void           *address;    /* faulting data address, if known */
    void           *pc;         /* faulting instruction, if known */
} ghal_fault_info;

/* The handler does not return normally: it reports and ends GEOS, or
 * continues elsewhere (e.g. longjmp).  If it returns, the GHAL ends the
 * process with a crash report. */
typedef void (*ghal_fault_handler)(const ghal_fault_info *info);
ghal_status ghal_fault_set_handler(ghal_fault_handler fn);

/* ---------------------------------------------------------------------
 * ghal_module -- load code (geodes).  GHAL-Concept.md section 4.4.
 *
 * The kernel reads the file and passes its contents; the GHAL lays it out
 * in memory, resolves its imports through `import' and relocates it.  The
 * format is the host's own:
 *   linux, gonware: ELF shared object (ET_DYN), one per architecture;
 *   dos32:          DXE3, the module format of DJGPP (dxe3gen).
 * Names are C names on every host (the leading underscore of DJGPP's
 * COFF symbols is not part of them).  A module has no host C library:
 * all it imports comes from `import' (the kernel and other geodes).
 * ------------------------------------------------------------------- */

typedef struct ghal_module ghal_module;
/* Address of an imported name, or NULL if unknown. */
typedef void *(*ghal_module_import)(void *ctx, const char *name);

/* Load a module from image[0..size); the image may be freed afterwards.
 * Runs the module's initializers.  On GHAL_ERR_UNRESOLVED the missing
 * name is logged (ghal_log). */
ghal_status ghal_module_load(const void *image, size_t size,
                             ghal_module_import import, void *ctx,
                             ghal_module **out);
/* Address of a name the module exports, or NULL. */
void       *ghal_module_symbol(const ghal_module *m, const char *name);
/* Lay out a module from image[0..size) only to read its data: no import
 * is resolved, no initializer runs, and the addresses it holds stay
 * those of the module (its first byte is address 0).  ghal_module_symbol
 * gives where a name is in the copy.  For the attributes of a geode file
 * without loading it (FileEnum).  Released with ghal_module_unload. */
ghal_status ghal_module_inspect(const void *image, size_t size,
                                ghal_module **out);
/* Whether addr is in the module (its code, data or bss). */
int         ghal_module_contains(const ghal_module *m, const void *addr);
/* Run the module's finalizers (not of an inspected one) and release it. */
void        ghal_module_unload(ghal_module *m);
/* "elf" or "dxe3" */
const char *ghal_module_format(void);

/* ---------------------------------------------------------------------
 * ghal_fs -- files and directories of the host, for the HostFS file
 * system driver (GHAL-Concept.md section 4).  Paths are host paths:
 * '/'-separated on POSIX, DOS paths ('\\' or '/') on dos32, where names
 * are 8.3.  Calls may block the calling context; they are made outside
 * ghal_crit.
 * ------------------------------------------------------------------- */
typedef struct ghal_file ghal_file;
typedef struct ghal_dir ghal_dir;

/* ghal_fs_open flags */
#define GHAL_FS_READ        0x0001u
#define GHAL_FS_WRITE       0x0002u
#define GHAL_FS_CREATE      0x0004u /* create if missing */
#define GHAL_FS_TRUNCATE    0x0008u /* make empty */
#define GHAL_FS_EXCL        0x0010u /* with CREATE: fail if it exists */

/* ghal_fs_info attrs (the DOS attribute bits) */
#define GHAL_FS_ATTR_READONLY 0x01u
#define GHAL_FS_ATTR_HIDDEN   0x02u
#define GHAL_FS_ATTR_SYSTEM   0x04u
#define GHAL_FS_ATTR_DIR      0x10u
#define GHAL_FS_ATTR_ARCHIVE  0x20u

typedef struct ghal_fs_info {
    uint64_t      size;
    ghal_datetime mtime;            /* local time */
    unsigned      attrs;            /* GHAL_FS_ATTR_* */
} ghal_fs_info;

/* seek origins */
#define GHAL_FS_SEEK_SET    0
#define GHAL_FS_SEEK_CUR    1
#define GHAL_FS_SEEK_END    2

ghal_status ghal_fs_open(const char *path, unsigned flags, ghal_file **out);
ghal_status ghal_fs_close(ghal_file *f);
/* *done: bytes read (less at the end of the file) or written */
ghal_status ghal_fs_read(ghal_file *f, void *buf, size_t n, size_t *done);
ghal_status ghal_fs_write(ghal_file *f, const void *buf, size_t n,
                          size_t *done);
ghal_status ghal_fs_seek(ghal_file *f, int64_t offset, int whence,
                         uint64_t *pos);
ghal_status ghal_fs_truncate(ghal_file *f, uint64_t size);
ghal_status ghal_fs_sync(ghal_file *f);
/* What was written is seen by every other open of the file (a lookup by the
 * GEOS name reads the header): DOS does that only on a commit, a POSIX host
 * always (nothing to wait for, the disk is not involved) */
ghal_status ghal_fs_publish(ghal_file *f);
ghal_status ghal_fs_fstat(ghal_file *f, ghal_fs_info *info);
/* the modification time of an open file; it stays when the file is
 * closed unless it is written again (DOS: function 5701h) */
ghal_status ghal_fs_set_fmtime(ghal_file *f, const ghal_datetime *dt);

/* info may be NULL: only whether it exists */
ghal_status ghal_fs_stat(const char *path, ghal_fs_info *info);
/* the attributes GHAL_FS_ATTR_READONLY, HIDDEN, SYSTEM, ARCHIVE; on
 * POSIX only READONLY means something */
ghal_status ghal_fs_set_attrs(const char *path, unsigned attrs);
ghal_status ghal_fs_set_mtime(const char *path, const ghal_datetime *dt);
ghal_status ghal_fs_delete(const char *path);
ghal_status ghal_fs_rename(const char *from, const char *to);
ghal_status ghal_fs_mkdir(const char *path);
ghal_status ghal_fs_rmdir(const char *path);
/* the size of the file system that holds `path', the space free on it
 * and its allocation unit, in bytes */
ghal_status ghal_fs_space(const char *path, uint64_t *total, uint64_t *avail,
                          uint32_t *blockSize);

/* the entries of a directory, without "." and "..";
 * ghal_fs_readdir returns GHAL_ERR_END after the last one */
ghal_status ghal_fs_opendir(const char *path, ghal_dir **out);
ghal_status ghal_fs_readdir(ghal_dir *d, char *name, size_t size,
                            ghal_fs_info *info);
void        ghal_fs_closedir(ghal_dir *d);

/* Named attributes of a file or directory (POSIX: the extended attribute
 * "user.geos.<name>"); GHAL_ERR_UNSUPPORTED where the host has none
 * (dos32, file systems without xattrs).  ghal_fs_xattr_get: *size in:
 * the buffer, out: the attribute's size; GHAL_ERR_NOTFOUND if it is not
 * set. */
ghal_status ghal_fs_xattr_get(const char *path, const char *name, void *buf,
                              size_t *size);
ghal_status ghal_fs_xattr_set(const char *path, const char *name,
                              const void *buf, size_t size);
ghal_status ghal_fs_xattr_remove(const char *path, const char *name);

/* ---------------------------------------------------------------------
 * ghal_log -- debug output.
 * ------------------------------------------------------------------- */

enum { GHAL_LOG_DEBUG, GHAL_LOG_INFO, GHAL_LOG_WARN, GHAL_LOG_ERROR };

void        ghal_log(int level, const char *fmt, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
/* Send the log elsewhere instead of stderr (GAPI: the host's system
 * log); NULL: stderr again.  The message has no level prefix and no
 * newline. */
typedef void ghal_log_sink(int level, const char *msg);
void        ghal_log_set_sink(ghal_log_sink *sink);
/* Stop in the host debugger if one is attached (int 3 / SIGTRAP); on
 * POSIX hosts without one, GEOS_FATAL_ABORT set: abort() (a core dump). */
void        ghal_debug_break(void);

/* ---------------------------------------------------------------------
 * ghal_exit -- leave GEOS.
 * ------------------------------------------------------------------- */

enum {
    GHAL_EXIT_NORMAL  = 0,
    GHAL_EXIT_ERROR   = 1,
    GHAL_EXIT_RESTART = 2   /* start GEOS again (GPMI_CALL_RESTART_LOADER) */
};

#if defined(__GNUC__) || defined(__clang__)
__attribute__((noreturn))
#endif
void        ghal_exit(int how);

/* ---------------------------------------------------------------------
 * ghal_cleanup -- what a driver changed in the host, given back when the
 * program ends without the driver having done it: ghal_exit (a fatal
 * error), a fault no handler took, exit or the end of main.  The
 * functions run last added first, each once, before the GHAL's own
 * restoring (dos32: the interrupt vectors and the timer).  A driver adds
 * one when it changes the host (the video mode) and removes it when it
 * gives the host back itself.  The pair (fn, ctx) names the entry; adding
 * it again does nothing.  Up to 16 (GHAL_ERR_NOMEM).  fn may run in a
 * fault's context: keep it short.
 *
 * dos32: error lines logged while a cleanup function is registered are
 * written again after the functions ran (the graphics mode hid them).
 * ------------------------------------------------------------------- */

typedef void (*ghal_cleanup_fn)(void *ctx);
ghal_status ghal_cleanup_add(ghal_cleanup_fn fn, void *ctx);
void        ghal_cleanup_remove(ghal_cleanup_fn fn, void *ctx);

/* ---------------------------------------------------------------------
 * ghal_caps -- what this host offers.
 * ------------------------------------------------------------------- */

enum {
    GHAL_CAP_THREADS      = 1u << 0,  /* GEOS threads are host threads */
    GHAL_CAP_HW_IRQ       = 1u << 1,  /* real hardware interrupts (dos32) */
    GHAL_CAP_EXEC_PROTECT = 1u << 2   /* ghal_mem_protect enforces X */
};

const char *ghal_host_name(void);     /* "dos32", "linux", ... */
uint32_t    ghal_caps(void);

/* ---------------------------------------------------------------------
 * ghal_exec -- running a program of the host (DosExec).
 *
 * DOS16 GEOS shut itself down, had the loader run the DOS program and
 * started again after it.  The program runs while GEOS waits: ghal_exec
 * does not return until it has ended, and no GEOS thread runs meanwhile
 * (the caller holds the baton).  Paths are host paths.
 * ------------------------------------------------------------------- */

enum {
    /* the program uses the console: it gets GEOS's standard input and
     * output (else it has none: /dev/null, NUL) */
    GHAL_EXEC_INTERACTIVE = 1u << 0,
    /* `args' is a command line for the host's command interpreter
     * (`sh -c', COMMAND.COM /C), `program' is ignored; without args
     * the interpreter itself runs, for the user */
    GHAL_EXEC_COMMAND     = 1u << 1
};

/* The first executable file named `name' (no directory) along the
 * host's PATH, as a host path.  dos32 tries the extensions .COM, .EXE
 * and .BAT as DOS does.  GHAL_ERR_NOTFOUND if there is none. */
ghal_status ghal_exec_search(const char *name, char *out, size_t size);

/* Run `program' (a host path) with the arguments `args' (the DOS
 * command tail: words separated by blanks, "..." keeps blanks together;
 * NULL for none) in the host directory `cwd' (NULL: the directory GEOS
 * was started in).  *status gets the exit status of the program (may be
 * NULL).  GHAL_ERR_NOTFOUND if the program cannot be started (no such
 * file, no execute permission, no emulator for its format),
 * GHAL_ERR_UNSUPPORTED where the host runs no programs. */
ghal_status ghal_exec(const char *program, const char *args, const char *cwd,
                      unsigned flags, int *status);

/* ---------------------------------------------------------------------
 * ghal_display -- the screen as a surface (GHAL-Concept.md section 4,
 * host services).  The generic video driver draws into the surface and
 * flushes the rectangles it changed.
 *
 * The surface is 32 bits a pixel, 0x00RRGGBB in a native uint32_t; a
 * driver for palette modes converts when it flushes.  There is one
 * display.
 *
 * Backends (chosen at build time, ghal_display_backend):
 *   "x11"   a window on the X server of $DISPLAY, or the whole screen
 *           (GHAL_DISPLAY_FULLSCREEN).  To test without giving GEOS the
 *           desktop, run it in a window, or full screen on an X server
 *           of its own: Xvnc (Port32/tools/geos-xvnc.sh) or Xvfb.
 *   "null"  a surface in memory, shown nowhere (hosts without a backend
 *           yet, tests).
 * The environment variable GEOS_DISPLAY overrides the caller's choice:
 * "window" or "fullscreen".
 * ------------------------------------------------------------------- */

enum {
    GHAL_DISPLAY_FULLSCREEN = 1u << 0  /* the whole screen; its size wins */
};

typedef struct ghal_surface {
    uint32_t   *pixels;     /* 0x00RRGGBB */
    uint32_t    pitch;      /* bytes from one line to the next */
    uint16_t    width, height;
} ghal_surface;

/* Open the display with width x height pixels (in full screen mode the
 * screen's size is used).  The surface stays valid until close. */
ghal_status ghal_display_open(unsigned width, unsigned height,
                              unsigned flags, ghal_surface *out);
/* Show the rectangle of the surface. */
void        ghal_display_flush(int x, int y, int w, int h);
void        ghal_display_close(void);
/* Non-zero once the user closed the window. */
int         ghal_display_close_requested(void);
/* For tests: the pixel at (x, y) as the host shows it (0x00RRGGBB), or
 * the surface's for "null". */
uint32_t    ghal_display_read_back(int x, int y);
/* The same for a rectangle in one go (a pixel at a time costs a round trip
 * to the X server each): out gets w*h pixels row by row, 0 outside. */
void        ghal_display_read_back_rect(int x, int y, int w, int h,
                                        uint32_t *out);
/* "x11", "null" */
const char *ghal_display_backend(void);

/* ---------------------------------------------------------------------
 * ghal_input -- keyboard and pointer, as events in the openinput format:
 * HID usages (USB HID Usage Tables), so a key is the physical key and
 * the keyboard driver applies the layout, as it did with scan codes.
 *
 *   page 0x07 (keyboard)  usage = HID key code, value 1 down, 0 up;
 *                         GHAL_INPUT_REPEAT on a key the host repeats;
 *                         `text' is the character the host's layout
 *                         gives for a press (0 if none)
 *   page 0x09 (button)    usage 1 primary, 2 secondary, 3 middle
 *   page 0x01 (desktop)   usage 0x30 X, 0x31 Y: GHAL_INPUT_ABSOLUTE in
 *                         surface pixels, else a movement;
 *                         usage 0x38 wheel: +1 away from the user
 *   page 0x0c (consumer)  usage 0x238 pan (horizontal wheel)
 *
 * Events come from the display's backend (x11: the window's events) or
 * from ghal_input_post.  Each time events arrive, the handlers attached
 * to GHAL_IRQ_INPUT run, as the keyboard and mouse interrupts did; they
 * read the events with ghal_input_read.  The queue holds
 * GHAL_INPUT_QUEUE events; more are dropped (and counted).
 * ------------------------------------------------------------------- */

enum {
    GHAL_HID_PAGE_DESKTOP  = 0x01,
    GHAL_HID_PAGE_KEYBOARD = 0x07,
    GHAL_HID_PAGE_BUTTON   = 0x09,
    GHAL_HID_PAGE_CONSUMER = 0x0c,
    GHAL_HID_X = 0x30, GHAL_HID_Y = 0x31, GHAL_HID_WHEEL = 0x38,
    GHAL_HID_PAN = 0x238
};

enum {
    GHAL_INPUT_ABSOLUTE = 1u << 0,  /* X/Y: a position */
    GHAL_INPUT_REPEAT   = 1u << 1   /* key: a repeat of the host */
};

enum { GHAL_INPUT_SOURCE_KEYBOARD = 0, GHAL_INPUT_SOURCE_POINTER = 1 };

#define GHAL_INPUT_QUEUE 256

typedef struct ghal_input_event {
    uint16_t page, usage;
    int32_t  value;
    uint16_t source;        /* GHAL_INPUT_SOURCE_* */
    uint16_t flags;         /* GHAL_INPUT_* */
    uint32_t text;          /* Unicode, keyboard presses only */
    uint32_t time_ms;       /* ghal_time_monotonic_ns / 1e6 */
} ghal_input_event;

/* Masks of sources, for ghal_input_read: each driver takes its own. */
#define GHAL_INPUT_KEYBOARD (1u << GHAL_INPUT_SOURCE_KEYBOARD)
#define GHAL_INPUT_POINTER  (1u << GHAL_INPUT_SOURCE_POINTER)
#define GHAL_INPUT_ALL      0xffffu
/* Take the oldest event of one of the sources in the mask; 0 if there
 * is none.  Events of other sources stay queued, in order. */
int         ghal_input_read(unsigned sources, ghal_input_event *ev);
/* Queue events (time_ms is filled in when 0) and run the GHAL_IRQ_INPUT
 * handlers.  For backends, and for tests and drivers that make input. */
ghal_status ghal_input_post(const ghal_input_event *ev, unsigned n);
/* Events dropped because the queue was full, since the start. */
uint32_t    ghal_input_dropped(void);

/* ---------------------------------------------------------------------
 * ghal_audio -- PCM output (GHAL-Concept.md section 4, host services),
 * for the host sound driver, which mixes its voices and sample streams
 * into it.
 *
 * One stream: signed 16-bit samples, 1 or 2 channels interleaved, at
 * the rate asked for.  GHAL keeps a ring of frames; the backend takes
 * them at the device's pace (silence when the ring is empty: an
 * underrun).  Whenever the ring is half empty or more, the handlers of
 * GHAL_IRQ_AUDIO run, as a sound card's DMA interrupt did, and refill
 * it with ghal_audio_write.  The backend's own thread never waits for
 * ghal_crit: a thread of GHAL raises the interrupt.  While paused, the
 * device takes nothing and the interrupt does not come.
 *
 * Backends ("pipewire" where its library was there at build time, else
 * "null"); the environment variable GEOS_AUDIO chooses: "null" or
 * "pipewire".  "null" takes the frames in real time and plays them
 * nowhere (the tests use it, ctest sets GEOS_AUDIO=null).  Not on dos32
 * (there the Sound Blaster driver drives the card): GHAL_ERR_UNSUPPORTED.
 * ------------------------------------------------------------------- */

typedef struct ghal_audio ghal_audio;

/* What the device took, as it took it (silence for underruns); called
 * on a host thread, not as an interrupt.  For tests and recording. */
typedef void (*ghal_audio_tap)(void *ctx, const int16_t *frames,
                               size_t n);

/* frames: the size of the ring (0: a tenth of a second).  Starts
 * paused. */
ghal_status ghal_audio_open(unsigned rate, unsigned channels,
                            size_t frames, ghal_audio **out);
void        ghal_audio_close(ghal_audio *a);
void        ghal_audio_pause(ghal_audio *a, int paused);
/* Frames that fit into the ring now. */
size_t      ghal_audio_room(ghal_audio *a);
/* Up to n frames into the ring, without waiting; returns how many. */
size_t      ghal_audio_write(ghal_audio *a, const int16_t *frames, size_t n);
/* Frames the device took from the ring, and frames of silence it got
 * for want of them, since the open. */
uint64_t    ghal_audio_played(ghal_audio *a);
uint64_t    ghal_audio_underruns(ghal_audio *a);
void        ghal_audio_set_tap(ghal_audio *a, ghal_audio_tap fn, void *ctx);
/* "pipewire", "null" */
const char *ghal_audio_backend(ghal_audio *a);

/* ---------------------------------------------------------------------
 * ghal_io -- the I/O ports and the BIOS data area of a PC, for the
 * drivers of PC hardware (the serial and parallel port drivers on
 * dos32).  Only where ghal_caps() has GHAL_CAP_HW_IRQ; elsewhere a read
 * gives 0xff (no device), a write does nothing and the BIOS data area
 * reads as zeros.
 * ------------------------------------------------------------------- */

uint8_t     ghal_io_in8(uint16_t port);
void        ghal_io_out8(uint16_t port, uint8_t value);
/* The word at 0040:offset (BIOS_SERIAL_PORTS 0, BIOS_PRINTER_PORTS 8) */
uint16_t    ghal_bios_word(unsigned offset);
/* 16- and 32-bit ports, as ghal_io_in8/out8 */
uint16_t    ghal_io_in16(uint16_t port);
void        ghal_io_out16(uint16_t port, uint16_t value);
uint32_t    ghal_io_in32(uint16_t port);
void        ghal_io_out32(uint16_t port, uint32_t value);

/* ---------------------------------------------------------------------
 * ghal_dos -- the DOS host services of dos32 (GHAL-Concept.md 4.6), for
 * the drivers of PC hardware that DOS16 GEOS had (video, keyboard,
 * mouse, Sound Blaster ...): real-mode interrupts (BIOS and DOS
 * drivers), conventional memory (real-mode buffers, ISA DMA) and
 * physical memory (VGA's A0000h, a VESA frame buffer).  Pointers they
 * give are plain C pointers (DJGPP: near pointers, which these services
 * switch on; Watcom: flat).  Elsewhere they fail with
 * GHAL_ERR_UNSUPPORTED (ghal_dos_ptr: NULL).
 * ------------------------------------------------------------------- */

/* The registers of a real-mode call: the layout of DPMI function 0300h
 * (__dpmi_regs of DJGPP).  flags: bit 0 is the carry out.  ss:sp 0: the
 * DPMI host gives a stack. */
typedef struct ghal_dos_regs {
    uint32_t    edi, esi, ebp, reserved, ebx, edx, ecx, eax;
    uint16_t    flags, es, ds, fs, gs, ip, cs, sp, ss;
} ghal_dos_regs;

/* Real-mode interrupt vector (10h video BIOS, 15h, 16h, 1Ah, 33h mouse
 * driver ...) with r in and out. */
ghal_status ghal_dos_int(unsigned vector, ghal_dos_regs *r);

/* Far call of a real-mode procedure at r->cs:r->ip that returns with
 * RETF (DPMI 0301h), r in and out: code in conventional memory, e.g.
 * the power driver's "sti; hlt; retf" (HLT is privileged in protected
 * mode under DPMI, not in real mode). */
ghal_status ghal_dos_call(ghal_dos_regs *r);

/* A pointer to a linear address of the first megabyte (1 .. 0xfffff;
 * the BIOS data area is at 0x400, VGA memory at 0xa0000), or NULL. */
void       *ghal_dos_ptr(uint32_t linear);

/* A block of conventional memory (below 640K), paragraph aligned. */
typedef struct ghal_dos_mem {
    void       *ptr;        /* C pointer to it */
    uint16_t    segment;    /* its real-mode segment (offset 0) */
    uint16_t    handle;     /* the DPMI selector, for the free */
    uint32_t    phys;       /* its physical address (= linear: DPMI hosts
                               map the first megabyte 1:1), for ISA DMA */
    uint32_t    size;       /* bytes */
} ghal_dos_mem;

/* size bytes; with GHAL_DOS_MEM_DMA the block does not cross a 64K
 * boundary (8-bit ISA DMA; 16-bit DMA needs size <= 64K too: then no
 * 128K boundary is crossed either). */
enum { GHAL_DOS_MEM_DMA = 1u << 0 };
ghal_status ghal_dos_mem_alloc(uint32_t size, unsigned flags,
                               ghal_dos_mem *out);
void        ghal_dos_mem_free(ghal_dos_mem *m);

/* Physical memory as a C pointer: below 1M the first megabyte itself,
 * above it a DPMI mapping (0800h).  Unmap with the same pointer. */
ghal_status ghal_phys_map(uint32_t phys, uint32_t size, void **out);
void        ghal_phys_unmap(void *p, uint32_t size);

/* A real-mode callback (DPMI 0303h): a far address seg:off that
 * real-mode code (a DOS mouse driver's event handler, INT 33h 000Ch)
 * calls with a far CALL; fn runs then as an interrupt handler would
 * (interrupts off, inside ghal_crit, ghal_irq_active() true) with r the
 * real-mode registers of the call; what it leaves in r goes back, and
 * the callback returns with RETF.  The caller's stack is at
 * ghal_dos_ptr(r->ss * 16 + r->sp).  Up to four.  Whoever handed the
 * address to real-mode code takes it back there before the free (and in
 * a ghal_cleanup function, for a crash). */
typedef void (*ghal_dos_callback_fn)(ghal_dos_regs *r, void *ctx);
ghal_status ghal_dos_callback_alloc(ghal_dos_callback_fn fn, void *ctx,
                                    uint16_t *seg, uint16_t *off);
void        ghal_dos_callback_free(uint16_t seg, uint16_t off);

/* ---------------------------------------------------------------------
 * ghal_serial -- a serial port of the host (GHAL-Concept.md section 5),
 * for the serial driver where there is no UART of its own to program
 * (Linux: a tty device, termios).
 *
 * GHAL keeps a receive and a transmit ring per port and a host thread
 * that moves the bytes between them and the device.  Whenever something
 * happens (bytes came in, the transmit ring took bytes out, a modem
 * input line changed, a line error, ghal_serial_kick) the handlers of
 * GHAL_IRQ_SERIAL run, as the UART's interrupt did; ghal_serial_events
 * tells each port's handler what happened to its port.  The rings never
 * block GEOS: what does not fit is not taken.  When the receive ring is
 * full, GHAL stops reading the device (the host's own buffers and flow
 * control hold the rest).  Flow control (XON/XOFF, RTS/CTS) is the
 * driver's business, as with a UART: the host does none.
 *
 * Modem lines: where the device has none (a pty), ghal_serial_get_modem
 * says CTS, DSR and DCD are up and ghal_serial_set_modem does nothing.
 * Line errors are not reported yet (GHAL_SERIAL_ERROR never comes).
 * Not on dos32 (there the driver programs the UART through ghal_io):
 * GHAL_ERR_UNSUPPORTED.
 * ------------------------------------------------------------------- */

typedef struct ghal_serial ghal_serial;

enum {                      /* ghal_serial_events */
    GHAL_SERIAL_RX     = 1u << 0,   /* bytes came in */
    GHAL_SERIAL_TX     = 1u << 1,   /* the transmit ring has more room,
                                     * or ghal_serial_kick */
    GHAL_SERIAL_MODEM  = 1u << 2,   /* a modem input line changed */
    GHAL_SERIAL_ERROR  = 1u << 3    /* a line error (*errors) */
};
enum {                      /* modem lines */
    GHAL_SERIAL_DTR = 1u << 0,      /* outputs */
    GHAL_SERIAL_RTS = 1u << 1,
    GHAL_SERIAL_CTS = 1u << 4,      /* inputs */
    GHAL_SERIAL_DSR = 1u << 5,
    GHAL_SERIAL_RI  = 1u << 6,
    GHAL_SERIAL_DCD = 1u << 7
};
enum {                      /* line errors */
    GHAL_SERIAL_OVERRUN = 1u << 1,
    GHAL_SERIAL_PARITY  = 1u << 2,
    GHAL_SERIAL_FRAMING = 1u << 3,
    GHAL_SERIAL_BREAK   = 1u << 4
};
enum {                      /* parity */
    GHAL_SERIAL_PARITY_NONE = 0,
    GHAL_SERIAL_PARITY_ODD,
    GHAL_SERIAL_PARITY_EVEN,
    GHAL_SERIAL_PARITY_MARK,
    GHAL_SERIAL_PARITY_SPACE
};

/* path: the host device (a tty).  Raw mode, 9600 baud, 8 bits, no
 * parity, one stop bit; DTR and RTS as the device has them until
 * ghal_serial_set_modem.  GHAL_ERR_INVAL if it is not a terminal. */
ghal_status ghal_serial_open(const char *path, ghal_serial **out);
void        ghal_serial_close(ghal_serial *s);
/* baud: bits per second (the nearest the host has); bits 5-8; stop 1
 * or 2; brk: send a break while non-zero */
ghal_status ghal_serial_set_format(ghal_serial *s, uint32_t baud,
                                   unsigned bits, unsigned parity,
                                   unsigned stop, int brk);
/* the outputs (GHAL_SERIAL_DTR, GHAL_SERIAL_RTS) */
void        ghal_serial_set_modem(ghal_serial *s, unsigned lines);
/* the inputs (GHAL_SERIAL_CTS, DSR, RI, DCD) as they are now */
unsigned    ghal_serial_get_modem(ghal_serial *s);
/* Up to n bytes into the transmit ring; returns how many. */
size_t      ghal_serial_write(ghal_serial *s, const void *p, size_t n);
/* Room in the transmit ring; bytes in it the device has not taken. */
size_t      ghal_serial_tx_room(ghal_serial *s);
size_t      ghal_serial_tx_pending(ghal_serial *s);
/* Up to n bytes out of the receive ring; returns how many. */
size_t      ghal_serial_read(ghal_serial *s, void *p, size_t n);
size_t      ghal_serial_rx_avail(ghal_serial *s);
/* What happened since the last call (GHAL_SERIAL_RX ...), cleared;
 * errors (may be NULL): the line errors with GHAL_SERIAL_ERROR. */
unsigned    ghal_serial_events(ghal_serial *s, unsigned *errors);
/* Empty the rings (rx, tx non-zero) and the host's queues. */
void        ghal_serial_flush(ghal_serial *s, int rx, int tx);
/* GHAL_IRQ_SERIAL soon, with GHAL_SERIAL_TX for this port: the
 * transmitter interrupt a UART gives when it is enabled.  May be called
 * inside ghal_crit and from a handler. */
void        ghal_serial_kick(ghal_serial *s);

/* ---------------------------------------------------------------------
 * ghal_parallel -- a printer port of the host (GHAL-Concept.md section
 * 5), for the parallel driver where there is no port of its own to
 * program (Linux: a printer device such as /dev/usb/lp0, or a file).
 *
 * GHAL keeps a ring and a host thread that writes it to the device.
 * Whenever the thread wrote some of it, the handlers of
 * GHAL_IRQ_PARALLEL run, as the printer's acknowledge interrupt did.
 * Not on dos32 (there the driver programs the port through ghal_io):
 * GHAL_ERR_UNSUPPORTED.
 * ------------------------------------------------------------------- */

typedef struct ghal_parallel ghal_parallel;

enum {                      /* ghal_parallel_status */
    GHAL_PARALLEL_BUSY    = 1u << 0,    /* the device takes nothing now */
    GHAL_PARALLEL_OFFLINE = 1u << 1,
    GHAL_PARALLEL_NOPAPER = 1u << 2,
    GHAL_PARALLEL_ERROR   = 1u << 3,    /* the printer says error */
    GHAL_PARALLEL_FAILED  = 1u << 4     /* writing failed for good */
};

/* path: the device or file (a file is appended to, created if need
 * be). */
ghal_status ghal_parallel_open(const char *path, ghal_parallel **out);
/* drain: write what is in the ring first (else it is dropped) */
void        ghal_parallel_close(ghal_parallel *p, int drain);
/* Up to n bytes into the ring; returns how many. */
size_t      ghal_parallel_write(ghal_parallel *p, const void *b, size_t n);
size_t      ghal_parallel_room(ghal_parallel *p);
size_t      ghal_parallel_pending(ghal_parallel *p);
/* GHAL_PARALLEL_BUSY ...: what the device says (a file: nothing) and
 * GHAL_PARALLEL_FAILED after a failed write */
unsigned    ghal_parallel_status(ghal_parallel *p);

#ifdef __cplusplus
}
#endif

#endif /* GHAL_H */
