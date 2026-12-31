/*
 * ghal_posix.c -- GHAL backend for POSIX hosts (linux; later other Unix).
 *
 * Implements the whole of ghal.h but ghal_fs, ghal_module, ghal_display,
 * ghal_input, ghal_audio and the ports (ghal_port_posix.c).  ghal_irq
 * offers GHAL_IRQ_TICK, GHAL_IRQ_INPUT, GHAL_IRQ_AUDIO, GHAL_IRQ_SERIAL
 * and GHAL_IRQ_PARALLEL.
 */
#define _GNU_SOURCE 1   /* MAP_ANONYMOUS, _SC_AVPHYS_PAGES */

#include "ghal.h"
#include "ghal_internal.h"

#include <errno.h>
#ifdef __GLIBC__
#include <dlfcn.h>
#include <execinfo.h>
#endif
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* ghal_mem                                                           */
/*                                                                    */
/* Every block is preceded by a header.  Plain blocks come from       */
/* malloc.  Paged blocks are mmap'ed: the header sits alone in the    */
/* first page, so the user pages can be protected without touching    */
/* it.                                                                */
/* ------------------------------------------------------------------ */

#define MEM_MAGIC 0x47484d42u   /* "GHMB" */

typedef struct mem_header {
    size_t   size;              /* user size */
    size_t   map_len;           /* paged: total mapping length, else 0 */
    uint32_t magic;
    uint32_t flags;
} mem_header;

/* keep user data aligned like malloc does */
#define HDR_SPACE (((sizeof(mem_header) + 15) / 16) * 16)

static size_t page_size(void)
{
    static size_t ps;
    if (!ps) {
        long v = sysconf(_SC_PAGESIZE);
        ps = v > 0 ? (size_t)v : 4096;
    }
    return ps;
}

static size_t round_up(size_t n, size_t to)
{
    return (n + to - 1) / to * to;
}

static mem_header *header_of(const void *block)
{
    mem_header *h;
    if (!block)
        return NULL;
    h = (mem_header *)((const char *)block - HDR_SPACE);
    if (h->magic != MEM_MAGIC) {
        ghal_log(GHAL_LOG_ERROR, "ghal_mem: %p is not a GHAL block", block);
        abort();
    }
    return h;
}

static void *alloc_paged(size_t size)
{
    size_t ps = page_size();
    size_t len = ps + round_up(size, ps);
    char *base = mmap(NULL, len, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    mem_header *h;
    if (base == MAP_FAILED)
        return NULL;
    h = (mem_header *)(base + ps - HDR_SPACE);
    h->size = size;
    h->map_len = len;
    h->magic = MEM_MAGIC;
    h->flags = GHAL_MEM_PAGED;
    return base + ps;               /* mmap memory is already zero */
}

void *ghal_mem_alloc(size_t size, unsigned flags)
{
    mem_header *h;
    if (size == 0 || size > SIZE_MAX - HDR_SPACE - 2 * page_size())
        return NULL;
    if (flags & GHAL_MEM_PAGED)
        return alloc_paged(size);
    h = (flags & GHAL_MEM_ZERO) ? calloc(1, HDR_SPACE + size)
                                : malloc(HDR_SPACE + size);
    if (!h)
        return NULL;
    h->size = size;
    h->map_len = 0;
    h->magic = MEM_MAGIC;
    h->flags = 0;
    return (char *)h + HDR_SPACE;
}

void *ghal_mem_resize(void *block, size_t size)
{
    mem_header *h = header_of(block);
    void *nb;
    if (!h || size == 0 || size > SIZE_MAX - HDR_SPACE - 2 * page_size())
        return NULL;
    if (h->map_len) {
        nb = alloc_paged(size);
        if (!nb)
            return NULL;
        /* the old block may be RX or read-only: reading is enough */
        if (mprotect(block, h->map_len - page_size(), PROT_READ) != 0) {
            ghal_mem_free(nb);
            return NULL;
        }
        memcpy(nb, block, h->size < size ? h->size : size);
        ghal_mem_free(block);
        return nb;
    }
    h->magic = 0;
    nb = realloc(h, HDR_SPACE + size);
    if (!nb) {
        h->magic = MEM_MAGIC;
        return NULL;
    }
    h = nb;
    h->magic = MEM_MAGIC;
    h->size = size;
    return (char *)h + HDR_SPACE;
}

void ghal_mem_free(void *block)
{
    mem_header *h = header_of(block);
    if (!h)
        return;
    h->magic = 0;
    if (h->map_len)
        munmap((char *)block - page_size(), h->map_len);
    else
        free(h);
}

size_t ghal_mem_size(const void *block)
{
    mem_header *h = header_of(block);
    return h ? h->size : 0;
}

ghal_status ghal_mem_protect(void *block, unsigned prot)
{
    mem_header *h = header_of(block);
    int p = 0;
    if (!h || !h->map_len || (prot & ~(unsigned)(GHAL_PROT_R | GHAL_PROT_W | GHAL_PROT_X)))
        return GHAL_ERR_INVAL;
    if (prot & GHAL_PROT_R) p |= PROT_READ;
    if (prot & GHAL_PROT_W) p |= PROT_WRITE;
    if (prot & GHAL_PROT_X) p |= PROT_EXEC;
    if (mprotect(block, h->map_len - page_size(), p) != 0)
        return errno == ENOMEM ? GHAL_ERR_NOMEM : GHAL_ERR_HOST;
    return GHAL_OK;
}

ghal_status ghal_mem_protect_range(void *block, size_t offset, size_t len,
                                   unsigned prot)
{
    mem_header *h = header_of(block);
    size_t ps = page_size(), avail;
    int p = PROT_NONE;
    if (!h || !(h->flags & GHAL_MEM_PAGED) || offset % ps != 0 ||
        (prot & ~(unsigned)(GHAL_PROT_R | GHAL_PROT_W | GHAL_PROT_X)))
        return GHAL_ERR_INVAL;
    avail = h->map_len - ps;
    len = (len + ps - 1) / ps * ps;
    if (offset > avail || len > avail - offset)
        return GHAL_ERR_INVAL;
    if (len == 0)
        return GHAL_OK;
    if (prot & GHAL_PROT_R) p |= PROT_READ;
    if (prot & GHAL_PROT_W) p |= PROT_WRITE;
    if (prot & GHAL_PROT_X) p |= PROT_EXEC;
    if (mprotect((char *)block + offset, len, p) != 0)
        return errno == ENOMEM ? GHAL_ERR_NOMEM : GHAL_ERR_HOST;
    return GHAL_OK;
}

ghal_status ghal_mem_get_info(ghal_mem_info *info)
{
    long pages, avail;
    if (!info)
        return GHAL_ERR_INVAL;
    info->page_size = (uint32_t)page_size();
    pages = sysconf(_SC_PHYS_PAGES);
#ifdef _SC_AVPHYS_PAGES
    avail = sysconf(_SC_AVPHYS_PAGES);
#else
    avail = -1;
#endif
    info->total = pages > 0 ? (uint64_t)pages * info->page_size : 0;
    info->available = avail > 0 ? (uint64_t)avail * info->page_size : 0;
    return GHAL_OK;
}

/* ------------------------------------------------------------------ */
/* ghal_time                                                          */
/* ------------------------------------------------------------------ */

uint64_t ghal_time_monotonic_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

ghal_status ghal_time_get_local(ghal_datetime *dt)
{
    time_t now;
    struct tm tm;
    if (!dt)
        return GHAL_ERR_INVAL;
    now = time(NULL);
    if (now == (time_t)-1 || !localtime_r(&now, &tm))
        return GHAL_ERR_HOST;
    dt->year = (uint16_t)(tm.tm_year + 1900);
    dt->month = (uint8_t)(tm.tm_mon + 1);
    dt->day = (uint8_t)tm.tm_mday;
    dt->hour = (uint8_t)tm.tm_hour;
    dt->minute = (uint8_t)tm.tm_min;
    dt->second = (uint8_t)(tm.tm_sec > 59 ? 59 : tm.tm_sec);
    dt->weekday = (uint8_t)tm.tm_wday;
    return GHAL_OK;
}

/* ------------------------------------------------------------------ */
/* ghal_crit, ghal_hostlock: recursive locks                          */
/* ------------------------------------------------------------------ */

static pthread_mutex_t crit_lock, host_lock;
static pthread_cond_t idle_cv;          /* signalled after each ghal_irq run */
static pthread_once_t locks_once = PTHREAD_ONCE_INIT;

/* Who holds ghal_crit since when, and a counter of baton passes: the
 * hang watchdog (GEOS_HANG_DUMP, below) reports them. */
static pthread_t crit_owner;
static volatile int crit_owned;
static volatile long long crit_since;       /* ms, CLOCK_MONOTONIC */
static volatile unsigned long progress;     /* ghal_ctx_switch/exit count */

static long long hang_now(void)
{
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void hang_register(const char *role, ghal_ctx *c);
static void hang_unregister(void);

static _Thread_local unsigned crit_depth;   /* nesting of the caller */
static _Thread_local int irq_active;        /* caller runs a handler */

static void init_locks(void)
{
    pthread_mutexattr_t a;
    pthread_condattr_t c;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&crit_lock, &a);
    pthread_mutex_init(&host_lock, &a);
    pthread_mutexattr_destroy(&a);
    pthread_condattr_init(&c);
    pthread_condattr_setclock(&c, CLOCK_MONOTONIC);
    pthread_cond_init(&idle_cv, &c);
    pthread_condattr_destroy(&c);
}

static void lock(pthread_mutex_t *m)
{
    pthread_once(&locks_once, init_locks);
    if (pthread_mutex_lock(m) != 0)
        abort();
}

static void unlock(pthread_mutex_t *m)
{
    if (pthread_mutex_unlock(m) != 0) {
        ghal_log(GHAL_LOG_ERROR, "ghal: leave without enter");
        abort();
    }
}

void ghal_crit_enter(void)
{
    lock(&crit_lock);
    if (crit_depth++ == 0) {
        crit_owner = pthread_self();
        crit_owned = 1;
        crit_since = hang_now();
    }
}

void ghal_crit_leave(void)
{
    if (crit_depth == 0) {
        ghal_log(GHAL_LOG_ERROR, "ghal: leave without enter");
        abort();
    }
    if (--crit_depth == 0)
        crit_owned = 0;
    unlock(&crit_lock);
}

void ghal_hostlock_enter(void) { lock(&host_lock); }
void ghal_hostlock_leave(void) { unlock(&host_lock); }

/* leave ghal_crit completely; returns the depth for crit_restore */
static unsigned crit_release(void)
{
    unsigned d = crit_depth;
    while (crit_depth)
        ghal_crit_leave();
    return d;
}

static void crit_restore(unsigned d)
{
    while (d--)
        ghal_crit_enter();
}

/* the power driver's idle (ghal_idle_set_hook) */
static void (*volatile idle_hook)(void);

void ghal_idle_set_hook(void (*hook)(void))
{
    idle_hook = hook;
}

void ghal_idle(void)
{
    struct timespec t;
    unsigned d = crit_depth;
    void (*hook)(void) = idle_hook;

    if (d == 0) {                       /* misuse; do not spin */
        ghal_crit_enter();
        ghal_idle();
        ghal_crit_leave();
        return;
    }
    if (hook) {                         /* outside ghal_crit */
        unsigned r = crit_release();

        hook();
        crit_restore(r);
    }
    /* cond_wait needs the recursive lock held exactly once */
    while (crit_depth > 1)
        ghal_crit_leave();
    clock_gettime(CLOCK_MONOTONIC, &t);
    t.tv_nsec += 100000000L;            /* 100 ms: return early at worst */
    if (t.tv_nsec >= 1000000000L) {
        t.tv_nsec -= 1000000000L;
        t.tv_sec++;
    }
    crit_depth = 0;
    crit_owned = 0;
    pthread_cond_timedwait(&idle_cv, &crit_lock, &t);
    crit_depth = 1;
    crit_owner = pthread_self();
    crit_owned = 1;
    crit_since = hang_now();
    crit_restore(d - 1);
}

int ghal_irq_active(void)
{
    return irq_active;
}

/* ------------------------------------------------------------------ */
/* ghal_ctx: one host thread per context and a baton.                 */
/*                                                                    */
/* Every context has a flag `run' and a condition variable; a context */
/* runs only while its flag is set.  ghal_ctx_switch sets the flag of */
/* the target, clears its own and waits.  ghal_crit is a host lock,   */
/* so a context leaves it completely before it waits and enters it    */
/* again (to its old depth) when it runs again.                       */
/* ------------------------------------------------------------------ */

#define CTX_MIN_STACK (256u * 1024u)

struct ghal_ctx {
    pthread_t      th;
    int            has_thread;  /* made by ghal_ctx_create */
    int            run;         /* may run (ctx_lock) */
    int            started;     /* fn was called */
    int            ended;       /* ghal_ctx_exit */
    int            cancel;      /* destroyed before it ran */
    pthread_cond_t cv;
    ghal_ctx_entry fn;
    void          *arg;
    jmp_buf        done;        /* ghal_ctx_exit returns from ctx_main */
};

static pthread_mutex_t ctx_lock = PTHREAD_MUTEX_INITIALIZER;
static _Thread_local ghal_ctx *ctx_cur;

static ghal_ctx *ctx_new(void)
{
    ghal_ctx *c = calloc(1, sizeof(*c));
    if (c)
        pthread_cond_init(&c->cv, NULL);
    return c;
}

ghal_ctx *ghal_ctx_self(void)
{
    if (!ctx_cur) {
        ctx_cur = ctx_new();
        if (!ctx_cur)
            abort();
        ctx_cur->run = 1;
        ctx_cur->started = 1;
        hang_register("program", ctx_cur);
    }
    return ctx_cur;
}

static void crash_thread_init(void);

static void *ctx_main(void *p)
{
    ghal_ctx *c = p;
    int cancel;

    ctx_cur = c;
    crash_thread_init();
    hang_register("ctx", c);
    pthread_mutex_lock(&ctx_lock);
    while (!c->run)
        pthread_cond_wait(&c->cv, &ctx_lock);
    cancel = c->cancel;
    c->started = !cancel;
    pthread_mutex_unlock(&ctx_lock);
    if (cancel || setjmp(c->done)) {
        hang_unregister();
        return NULL;
    }
    c->fn(c->arg);
    ghal_log(GHAL_LOG_ERROR, "ghal_ctx: entry function returned");
    abort();
}

ghal_status ghal_ctx_create(ghal_ctx_entry fn, void *arg, size_t stack_size,
                            ghal_ctx **out)
{
    pthread_attr_t a;
    ghal_ctx *c;
    int r;

    if (!fn || !out)
        return GHAL_ERR_INVAL;
    *out = NULL;
    c = ctx_new();
    if (!c)
        return GHAL_ERR_NOMEM;
    c->fn = fn;
    c->arg = arg;
    if (stack_size < CTX_MIN_STACK)
        stack_size = CTX_MIN_STACK;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, stack_size);
    r = pthread_create(&c->th, &a, ctx_main, c);
    pthread_attr_destroy(&a);
    if (r != 0) {
        pthread_cond_destroy(&c->cv);
        free(c);
        return r == EAGAIN ? GHAL_ERR_NOMEM : GHAL_ERR_HOST;
    }
    c->has_thread = 1;
    *out = c;
    return GHAL_OK;
}

void ghal_ctx_switch(ghal_ctx *to)
{
    ghal_ctx *self = ghal_ctx_self();
    unsigned d;

    if (!to || to == self || to->ended)
        return;
    progress++;
    d = crit_release();
    pthread_mutex_lock(&ctx_lock);
    self->run = 0;
    to->run = 1;
    pthread_cond_signal(&to->cv);
    while (!self->run)
        pthread_cond_wait(&self->cv, &ctx_lock);
    pthread_mutex_unlock(&ctx_lock);
    crit_restore(d);
}

void ghal_ctx_exit(ghal_ctx *to)
{
    ghal_ctx *self = ghal_ctx_self();

    progress++;
    crit_release();
    pthread_mutex_lock(&ctx_lock);
    self->run = 0;
    self->ended = 1;
    if (to && to != self) {
        to->run = 1;
        pthread_cond_signal(&to->cv);
    }
    if (self->has_thread) {
        pthread_mutex_unlock(&ctx_lock);
        ctx_cur = NULL;
        longjmp(self->done, 1);         /* no pthread_exit: no unwinder */
    }
    /* the program's own thread: never runs again */
    for (;;)
        pthread_cond_wait(&self->cv, &ctx_lock);
}

void ghal_ctx_destroy(ghal_ctx *c)
{
    if (!c || c == ctx_cur)
        return;
    pthread_mutex_lock(&ctx_lock);
    if (c->started && !c->ended) {
        pthread_mutex_unlock(&ctx_lock);
        ghal_log(GHAL_LOG_ERROR, "ghal_ctx_destroy: context still alive");
        return;
    }
    if (!c->has_thread) {               /* the program's own thread */
        pthread_mutex_unlock(&ctx_lock);
        return;                         /* waits in ghal_ctx_exit for good */
    }
    if (!c->started) {
        c->cancel = 1;
        c->run = 1;
        pthread_cond_signal(&c->cv);
    }
    pthread_mutex_unlock(&ctx_lock);
    if (c->has_thread)
        pthread_join(c->th, NULL);
    pthread_cond_destroy(&c->cv);
    free(c);
}

/* ------------------------------------------------------------------ */
/* ghal_irq                                                           */
/*                                                                    */
/* GHAL_IRQ_TICK: a host thread wakes at the tick rate (absolute      */
/* deadlines, so no drift) and calls every attached handler inside    */
/* ghal_crit_enter/leave, i.e. serialized against the kernel exactly  */
/* like a real interrupt.  The handler list is only changed inside    */
/* ghal_crit, too.                                                    */
/* ------------------------------------------------------------------ */

struct ghal_irq_source {
    struct ghal_irq_source *next;
    ghal_irq_handler        fn;
    void                   *ctx;
};

static struct ghal_irq_source *tick_list;
static struct ghal_irq_source *input_list;  /* GHAL_IRQ_INPUT */
static struct ghal_irq_source *audio_list;  /* GHAL_IRQ_AUDIO */
static struct ghal_irq_source *serial_list; /* GHAL_IRQ_SERIAL */
static struct ghal_irq_source *parallel_list; /* GHAL_IRQ_PARALLEL */

/* the list of a source raised by ghal_irq_raise, else NULL */
static struct ghal_irq_source **raised_list(int source)
{
    switch (source) {
    case GHAL_IRQ_INPUT:    return &input_list;
    case GHAL_IRQ_AUDIO:    return &audio_list;
    case GHAL_IRQ_SERIAL:   return &serial_list;
    case GHAL_IRQ_PARALLEL: return &parallel_list;
    default:                return NULL;
    }
}
static unsigned  tick_hz = 60;          /* GEOS default */
static pthread_t tick_thread;
static int       tick_running;          /* thread exists */
static volatile int tick_stop;
static pthread_mutex_t tick_ctl = PTHREAD_MUTEX_INITIALIZER; /* start/stop */

static void *tick_main(void *arg)
{
    struct timespec next;
    (void)arg;
    hang_register("tick", NULL);
    clock_gettime(CLOCK_MONOTONIC, &next);
    for (;;) {
        struct ghal_irq_source *s;
        long period;
        ghal_crit_enter();
        period = 1000000000L / (long)tick_hz;
        ghal_crit_leave();
        next.tv_nsec += period;
        while (next.tv_nsec >= 1000000000L) {
            next.tv_nsec -= 1000000000L;
            next.tv_sec++;
        }
        while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL) == EINTR)
            ;
        ghal_crit_enter();
        if (tick_stop) {
            ghal_crit_leave();
            hang_unregister();
            return NULL;
        }
        irq_active = 1;
        for (s = tick_list; s; s = s->next)
            s->fn(s->ctx);
        irq_active = 0;
        pthread_cond_broadcast(&idle_cv);
        ghal_crit_leave();
    }
}

ghal_status ghal_irq_attach(int source, ghal_irq_handler fn, void *ctx,
                            ghal_irq_source **out)
{
    struct ghal_irq_source *s;
    ghal_status st = GHAL_OK;
    if (out)
        *out = NULL;
    if (!fn || !out)
        return GHAL_ERR_INVAL;
    if (source != GHAL_IRQ_TICK && !raised_list(source))
        return GHAL_ERR_UNSUPPORTED;
    s = malloc(sizeof *s);
    if (!s)
        return GHAL_ERR_NOMEM;
    s->fn = fn;
    s->ctx = ctx;
    if (raised_list(source)) {
        /* raised by whoever posts input, or by ghal_audio
         * (ghal_irq_raise) */
        struct ghal_irq_source **l = raised_list(source);
        ghal_crit_enter();
        s->next = *l;
        *l = s;
        ghal_crit_leave();
        *out = s;
        return GHAL_OK;
    }
    pthread_mutex_lock(&tick_ctl);
    ghal_crit_enter();
    s->next = tick_list;
    tick_list = s;
    tick_stop = 0;
    ghal_crit_leave();
    if (!tick_running) {
        if (pthread_create(&tick_thread, NULL, tick_main, NULL) == 0) {
            tick_running = 1;
        } else {
            ghal_crit_enter();
            tick_list = s->next;
            ghal_crit_leave();
            free(s);
            s = NULL;
            st = GHAL_ERR_HOST;
        }
    }
    pthread_mutex_unlock(&tick_ctl);
    *out = s;
    return st;
}

/* Must not be called from a handler (it waits for the tick thread). */
ghal_status ghal_irq_detach(ghal_irq_source *src)
{
    struct ghal_irq_source **pp;
    int found = 0, last;
    if (!src)
        return GHAL_ERR_INVAL;
    ghal_crit_enter();
    {
        static const int raised[] = {
            GHAL_IRQ_INPUT, GHAL_IRQ_AUDIO, GHAL_IRQ_SERIAL,
            GHAL_IRQ_PARALLEL
        };
        unsigned i;
        for (i = 0; i < sizeof raised / sizeof raised[0]; i++)
            for (pp = raised_list(raised[i]); *pp; pp = &(*pp)->next)
                if (*pp == src) {
                    *pp = src->next;
                    ghal_crit_leave();
                    free(src);
                    return GHAL_OK;
                }
    }
    ghal_crit_leave();
    pthread_mutex_lock(&tick_ctl);
    ghal_crit_enter();
    for (pp = &tick_list; *pp; pp = &(*pp)->next) {
        if (*pp == src) {
            *pp = src->next;
            found = 1;
            break;
        }
    }
    last = found && !tick_list;
    if (last)
        tick_stop = 1;
    ghal_crit_leave();
    if (last && tick_running) {
        pthread_join(tick_thread, NULL);
        tick_running = 0;
    }
    pthread_mutex_unlock(&tick_ctl);
    if (!found)
        return GHAL_ERR_INVAL;
    free(src);
    return GHAL_OK;
}

void ghal_irq_raise(int source)
{
    struct ghal_irq_source *s, **l = raised_list(source);
    int was;
    if (!l)
        return;
    ghal_crit_enter();
    was = irq_active;
    irq_active = 1;
    for (s = *l; s; s = s->next)
        s->fn(s->ctx);
    irq_active = was;
    pthread_cond_broadcast(&idle_cv);
    ghal_crit_leave();
}

ghal_status ghal_irq_set_tick_rate(unsigned hz)
{
    if (hz < 1 || hz > 1000)
        return GHAL_ERR_INVAL;
    ghal_crit_enter();
    tick_hz = hz;
    ghal_crit_leave();
    return GHAL_OK;
}

/* ------------------------------------------------------------------ */
/* ghal_fault                                                         */
/*                                                                    */
/* CPU exceptions arrive as signals.  The handler runs on an          */
/* alternate stack (installed for the thread that sets the handler),  */
/* so a stack overflow is reported too.                               */
/* ------------------------------------------------------------------ */

#include <ucontext.h>

static ghal_fault_handler fault_handler;
static const int fault_signals[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP };

static void *fault_pc(void *uc_void)
{
    ucontext_t *uc = uc_void;
    if (!uc)
        return NULL;
#if defined(__linux__) && defined(__x86_64__)
    return (void *)uc->uc_mcontext.gregs[REG_RIP];
#elif defined(__linux__) && defined(__i386__)
    return (void *)uc->uc_mcontext.gregs[REG_EIP];
#elif defined(__linux__) && defined(__aarch64__)
    return (void *)uc->uc_mcontext.pc;
#elif defined(__linux__) && defined(__arm__)
    return (void *)uc->uc_mcontext.arm_pc;
#else
    return NULL;
#endif
}

static void fault_entry(int sig, siginfo_t *si, void *uc)
{
    ghal_fault_info info;
    switch (sig) {
    case SIGFPE:
        info.kind = (si->si_code == FPE_INTDIV || si->si_code == FPE_INTOVF)
                  ? GHAL_FAULT_DIVIDE : GHAL_FAULT_FPU;
        break;
    case SIGILL:  info.kind = GHAL_FAULT_ILLEGAL;    break;
    case SIGTRAP: info.kind = GHAL_FAULT_BREAKPOINT; break;
    default:      info.kind = GHAL_FAULT_ACCESS;     break;
    }
    info.address = si->si_addr;
    info.pc = fault_pc(uc);
    if (fault_handler)
        fault_handler(&info);
    /* The handler returned (or there is none): report, then die with the
     * original signal so the host debugger / core dump sees the fault. */
    {
        char msg[160];
        int n = snprintf(msg, sizeof msg,
                         "geos[error]: unhandled fault %d (signal %d) at pc %p, address %p\n",
                         (int)info.kind, sig, info.pc, info.address);
        if (n > 0)
            (void)!write(2, msg, (size_t)n < sizeof msg ? (size_t)n : sizeof msg - 1);
    }
    (void)ghal_cleanup_run();
    signal(sig, SIG_DFL);
    raise(sig);
}

ghal_status ghal_fault_set_handler(ghal_fault_handler fn)
{
    static char *altstack;
    struct sigaction sa;
    size_t i;
    if (!altstack) {
        stack_t ss;
        size_t size = 64 * 1024;
        altstack = malloc(size);
        if (!altstack)
            return GHAL_ERR_NOMEM;
        ss.ss_sp = altstack;
        ss.ss_size = size;
        ss.ss_flags = 0;
        if (sigaltstack(&ss, NULL) != 0)
            return GHAL_ERR_HOST;
    }
    fault_handler = fn;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = fault_entry;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (i = 0; i < sizeof fault_signals / sizeof fault_signals[0]; i++)
        if (sigaction(fault_signals[i], &sa, NULL) != 0)
            return GHAL_ERR_HOST;
    return GHAL_OK;
}

/* ------------------------------------------------------------------ */
/* Crash report (GEOS_FATAL_ABORT)                                    */
/*                                                                    */
/* With GEOS_FATAL_ABORT set, a fault in any thread (every GEOS       */
/* thread has an alternate stack, so a stack overflow is reported     */
/* too) prints pc, fault address, stack pointer, the geodes' load     */
/* addresses and the frame record chain, then dies with the signal.   */
/* Without a debugger this is the only way to see a fault under       */
/* qemu-user, which just says "uncaught target signal".               */
/* ------------------------------------------------------------------ */

static int crash_report_on;

static void crash_entry(int sig, siginfo_t *si, void *uc_void)
{
    ucontext_t *uc = uc_void;
    void **fp = NULL;
    void *sp = NULL;
    int k;

#if defined(__linux__) && defined(__aarch64__)
    fp = (void **)uc->uc_mcontext.regs[29];
    sp = (void *)uc->uc_mcontext.sp;
#elif defined(__linux__) && defined(__x86_64__)
    fp = (void **)uc->uc_mcontext.gregs[REG_RBP];
    sp = (void *)uc->uc_mcontext.gregs[REG_RSP];
#elif defined(__linux__) && defined(__i386__)
    fp = (void **)uc->uc_mcontext.gregs[REG_EBP];
    sp = (void *)uc->uc_mcontext.gregs[REG_ESP];
#elif defined(__linux__) && defined(__arm__)
    fp = (void **)uc->uc_mcontext.arm_fp;
    sp = (void *)uc->uc_mcontext.arm_sp;
#endif
    fprintf(stderr, "geos[fatal]: signal %d at pc %p, address %p, sp %p\n",
            sig, fault_pc(uc), si->si_addr, sp);
    ghal_module_debug_print();
    {
        /* the host mappings of programs and libraries (to resolve pc) */
        char line[512];
        FILE *m = fopen("/proc/self/maps", "r");

        while (m && fgets(line, sizeof line, m))
            if (strstr(line, "r-xp") && strchr(line, '/'))
                fputs(line, stderr);
        if (m)
            fclose(m);
    }
    for (k = 0; fp && k < 48; k++) {
        void **next = (void **)fp[0];

        fprintf(stderr, "frame %p\n", fp[1]);
        if (next <= fp || (char *)next - (char *)fp > 1 << 20)
            break;
        fp = next;
    }
    fflush(stderr);
    signal(sig, SIG_DFL);
    raise(sig);
}

static void crash_thread_init(void)
{
    stack_t ss;

    /* (a GEOS thread has its own host stack: a stack overflow in it needs
     * the alternate stack to reach a fault handler as well) */
    if (!crash_report_on && !fault_handler)
        return;
    ss.ss_size = 64 * 1024;
    ss.ss_sp = malloc(ss.ss_size);
    ss.ss_flags = 0;
    if (ss.ss_sp)
        (void)sigaltstack(&ss, NULL);
}

/* ------------------------------------------------------------------ */
/* Hang report (GEOS_HANG_DUMP=<seconds>)                             */
/*                                                                    */
/* A watchdog thread watches the baton passes (ghal_ctx_switch/exit). */
/* When there is none for <seconds> it reports once per period: who   */
/* holds ghal_crit and since when, the state of every context, and    */
/* for every host thread the pc and the frame record chain (SIGUSR2,  */
/* so no ptrace and no debugger is needed; under qemu-user as well).  */
/* It only reports; it never stops the process.                       */
/* ------------------------------------------------------------------ */

#define HANG_MAX 512

static struct hang_thread {
    pthread_t   th;
    const char *role;
    ghal_ctx   *c;
    int         used;
} hang_tab[HANG_MAX];
static pthread_mutex_t hang_lock = PTHREAD_MUTEX_INITIALIZER;
static int hang_secs;

static void hang_register(const char *role, ghal_ctx *c)
{
    int i;

    if (!hang_secs)
        return;
    pthread_mutex_lock(&hang_lock);
    for (i = 0; i < HANG_MAX; i++)
        if (!hang_tab[i].used) {
            hang_tab[i].th = pthread_self();
            hang_tab[i].role = role;
            hang_tab[i].c = c;
            hang_tab[i].used = 1;
            break;
        }
    pthread_mutex_unlock(&hang_lock);
}

static void hang_unregister(void)
{
    int i;
    pthread_t me = pthread_self();

    if (!hang_secs)
        return;
    pthread_mutex_lock(&hang_lock);
    for (i = 0; i < HANG_MAX; i++)
        if (hang_tab[i].used && pthread_equal(hang_tab[i].th, me))
            hang_tab[i].used = 0;
    pthread_mutex_unlock(&hang_lock);
}

static void hang_signal(int sig, siginfo_t *si, void *uc_void)
{
    ucontext_t *uc = uc_void;
    void **fp = NULL;
    void *sp = NULL;
    int k, i;
    const char *role = "?";
    ghal_ctx *c = NULL;
    pthread_t me = pthread_self();

    (void)sig;
    (void)si;
    for (i = 0; i < HANG_MAX; i++)
        if (hang_tab[i].used && pthread_equal(hang_tab[i].th, me)) {
            role = hang_tab[i].role;
            c = hang_tab[i].c;
        }
#if defined(__linux__) && defined(__aarch64__)
    fp = (void **)uc->uc_mcontext.regs[29];
    sp = (void *)uc->uc_mcontext.sp;
#elif defined(__linux__) && defined(__x86_64__)
    fp = (void **)uc->uc_mcontext.gregs[REG_RBP];
    sp = (void *)uc->uc_mcontext.gregs[REG_RSP];
#elif defined(__linux__) && defined(__i386__)
    fp = (void **)uc->uc_mcontext.gregs[REG_EBP];
    sp = (void *)uc->uc_mcontext.gregs[REG_ESP];
#elif defined(__linux__) && defined(__arm__)
    fp = (void **)uc->uc_mcontext.arm_fp;
    sp = (void *)uc->uc_mcontext.arm_sp;
#endif
    fprintf(stderr, "geos[hang]: thread %s%s pc %p sp %p%s\n", role,
            c && c->run ? " (has the baton)" : "", fault_pc(uc), sp,
            crit_owned && pthread_equal(crit_owner, me) ? " HOLDS ghal_crit" : "");
    for (k = 0; fp && k < 24; k++) {
        void **next = (void **)fp[0];

        fprintf(stderr, "geos[hang]:   frame %p\n", fp[1]);
        if (next <= fp || (char *)next - (char *)fp > 1 << 20)
            break;
        fp = next;
    }
    fflush(stderr);
}

static void hang_report(unsigned long stalled)
{
    int i;
    char line[512];
    FILE *m;

    fprintf(stderr, "geos[hang]: no baton pass for %lu s; ghal_crit %s", stalled,
            crit_owned ? "held" : "free");
    if (crit_owned)
        fprintf(stderr, " for %lld ms", hang_now() - crit_since);
    fputc('\n', stderr);
    ghal_module_debug_print();
    m = fopen("/proc/self/maps", "r");
    while (m && fgets(line, sizeof line, m))
        if (strstr(line, "r-xp") && strchr(line, '/'))
            fputs(line, stderr);
    if (m)
        fclose(m);
    pthread_mutex_lock(&hang_lock);
    for (i = 0; i < HANG_MAX; i++) {
        struct hang_thread *t = &hang_tab[i];

        if (!t->used)
            continue;
        if (t->c)
            fprintf(stderr, "geos[hang]: ctx %p run %d started %d ended %d cancel %d\n",
                    (void *)t->c, t->c->run, t->c->started, t->c->ended,
                    t->c->cancel);
        pthread_kill(t->th, SIGUSR2);
        usleep(100000);
    }
    pthread_mutex_unlock(&hang_lock);
}

static void *hang_main(void *arg)
{
    unsigned long last = progress, quiet = 0;

    (void)arg;
    for (;;) {
        sleep(1);
        if (progress != last) {
            last = progress;
            quiet = 0;
            continue;
        }
        if (++quiet % (unsigned long)hang_secs == 0)
            hang_report(quiet);
    }
    return NULL;
}

__attribute__((constructor)) static void hang_report_init(void)
{
    const char *e = getenv("GEOS_HANG_DUMP");
    struct sigaction sa;
    pthread_t th;
    pthread_attr_t a;

    if (!e || atoi(e) <= 0)
        return;
    hang_secs = atoi(e);
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = hang_signal;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGUSR2, &sa, NULL);
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &a, hang_main, NULL) != 0)
        hang_secs = 0;
    pthread_attr_destroy(&a);
}

__attribute__((constructor)) static void crash_report_init(void)
{
    struct sigaction sa;

    if (!getenv("GEOS_FATAL_ABORT"))
        return;
    crash_report_on = 1;
    crash_thread_init();
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = crash_entry;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
}

/* ------------------------------------------------------------------ */
/* ghal_log                                                           */
/* ------------------------------------------------------------------ */

static ghal_log_sink *log_sink;

void ghal_log_set_sink(ghal_log_sink *sink)
{
    log_sink = sink;
}

void ghal_log(int level, const char *fmt, ...)
{
    static const char *const names[] = { "debug", "info", "warn", "error" };
    va_list ap;
    if (level < GHAL_LOG_DEBUG || level > GHAL_LOG_ERROR)
        level = GHAL_LOG_ERROR;
    if (log_sink) {
        char msg[1024];
        va_start(ap, fmt);
        vsnprintf(msg, sizeof msg, fmt, ap);
        va_end(ap);
        log_sink(level, msg);
        return;
    }
    fprintf(stderr, "geos[%s]: ", names[level]);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

static int being_traced(void)
{
#ifdef __linux__
    char line[256];
    int traced = 0;
    FILE *f = fopen("/proc/self/status", "r");
    if (!f)
        return 0;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "TracerPid:", 10) == 0) {
            traced = atoi(line + 10) != 0;
            break;
        }
    }
    fclose(f);
    return traced;
#else
    return 0;
#endif
}

void ghal_debug_break(void)
{
    if (being_traced())
        raise(SIGTRAP);
    else if (getenv("GEOS_FATAL_ABORT")) {
        /* for errors gdb's timing hides: the stack and the geodes' load
         * addresses (to resolve with addr2line), then a core dump */
#ifdef __GLIBC__
        void *frames[64];
        Dl_info di;
        int n = backtrace(frames, 64);

        if (dladdr((void *)ghal_debug_break, &di))
            fprintf(stderr, "program %s at %p\n", di.dli_fname, di.dli_fbase);
        backtrace_symbols_fd(frames, n, 2);
#endif
        {
            /* the frame record chain as well (backtrace() finds nothing
             * under qemu-user): saved frame pointer, return address */
            void **fp = __builtin_frame_address(0);
            int k;

            for (k = 0; fp && k < 48; k++) {
                void **next = fp[0];

                fprintf(stderr, "frame %p\n", fp[1]);
                if (next <= fp || (char *)next - (char *)fp > 1 << 20)
                    break;
                fp = next;
            }
        }
        ghal_module_debug_print();
        abort();
    }
}

/* ------------------------------------------------------------------ */
/* ghal_exit                                                          */
/* ------------------------------------------------------------------ */

void ghal_exit(int how)
{
    /* GHAL_EXIT_RESTART: the process exits with status 2; the start
     * script (or ghal_boot, once it exists) runs GEOS again. */
    (void)ghal_cleanup_run();
    fflush(NULL);
    exit(how == GHAL_EXIT_NORMAL ? 0 : how == GHAL_EXIT_RESTART ? 2 : 1);
}

/* ------------------------------------------------------------------ */
/* ghal_caps                                                          */
/* ------------------------------------------------------------------ */

const char *ghal_host_name(void)
{
#ifdef __linux__
    return "linux";
#else
    return "posix";
#endif
}

uint32_t ghal_caps(void)
{
    return GHAL_CAP_THREADS | GHAL_CAP_EXEC_PROTECT;
}
