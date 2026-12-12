/*
 * ghal_port_posix.c -- the ports of a POSIX host (Linux): ghal_serial on
 * a tty (termios), ghal_parallel on a printer device or a file, and
 * ghal_io, which a POSIX host does not have (GHAL-Concept.md section 5).
 *
 * Each open port has a host thread.  A serial port's thread polls the
 * device and a wake-up pipe: it reads into the receive ring while there
 * is room, writes the transmit ring out, watches the modem input lines
 * (every 50 ms, where the device has them) and raises GHAL_IRQ_SERIAL
 * when something happened.  A parallel port's thread writes its ring to
 * the device (a blocking write: it may wait for the printer as long as
 * it likes, GEOS does not) and raises GHAL_IRQ_PARALLEL after each
 * write.  The rings are guarded by a mutex of the port, never by
 * ghal_crit: the threads raise the interrupt with the mutex released,
 * and the handlers take the mutex inside ghal_crit.
 */
#define _GNU_SOURCE 1   /* CMSPAR, pipe2 */

#include "ghal.h"
#include "ghal_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#ifdef __linux__
#include <linux/lp.h>
#endif

/* ------------------------------------------------------------------ */
/* ghal_io: no PC ports here                                          */
/* ------------------------------------------------------------------ */

uint8_t ghal_io_in8(uint16_t port)
{
    (void)port;
    return 0xff;
}

void ghal_io_out8(uint16_t port, uint8_t value)
{
    (void)port;
    (void)value;
}

uint16_t ghal_bios_word(unsigned offset)
{
    (void)offset;
    return 0;
}

uint16_t ghal_io_in16(uint16_t port) { (void)port; return 0xffff; }
void ghal_io_out16(uint16_t port, uint16_t value) { (void)port; (void)value; }
uint32_t ghal_io_in32(uint16_t port) { (void)port; return 0xffffffffu; }
void ghal_io_out32(uint16_t port, uint32_t value) { (void)port; (void)value; }

/* ------------------------------------------------------------------ */
/* ghal_dos: no DOS here                                              */
/* ------------------------------------------------------------------ */

ghal_status ghal_dos_int(unsigned vector, ghal_dos_regs *r)
{
    (void)vector;
    (void)r;
    return GHAL_ERR_UNSUPPORTED;
}

ghal_status ghal_dos_call(ghal_dos_regs *r)
{
    (void)r;
    return GHAL_ERR_UNSUPPORTED;
}

void *ghal_dos_ptr(uint32_t linear)
{
    (void)linear;
    return NULL;
}

ghal_status ghal_dos_mem_alloc(uint32_t size, unsigned flags,
                               ghal_dos_mem *out)
{
    (void)size;
    (void)flags;
    if (out)
        memset(out, 0, sizeof(*out));
    return GHAL_ERR_UNSUPPORTED;
}

void ghal_dos_mem_free(ghal_dos_mem *m) { (void)m; }

ghal_status ghal_phys_map(uint32_t phys, uint32_t size, void **out)
{
    (void)phys;
    (void)size;
    if (out)
        *out = NULL;
    return GHAL_ERR_UNSUPPORTED;
}

void ghal_phys_unmap(void *p, uint32_t size) { (void)p; (void)size; }

ghal_status ghal_dos_callback_alloc(ghal_dos_callback_fn fn, void *ctx,
                                    uint16_t *seg, uint16_t *off)
{
    (void)fn;
    (void)ctx;
    if (seg)
        *seg = 0;
    if (off)
        *off = 0;
    return GHAL_ERR_UNSUPPORTED;
}

void ghal_dos_callback_free(uint16_t seg, uint16_t off)
{
    (void)seg;
    (void)off;
}

/* ------------------------------------------------------------------ */
/* rings                                                              */
/* ------------------------------------------------------------------ */

typedef struct {
    uint8_t *buf;
    size_t   size, head, n;     /* head: the oldest byte */
} ring;

static size_t ring_put(ring *r, const uint8_t *p, size_t n)
{
    size_t done = 0;
    while (done < n && r->n < r->size) {
        size_t tail = (r->head + r->n) % r->size;
        size_t k = r->size - tail;
        if (k > r->size - r->n)
            k = r->size - r->n;
        if (k > n - done)
            k = n - done;
        memcpy(r->buf + tail, p + done, k);
        r->n += k;
        done += k;
    }
    return done;
}

static size_t ring_get(ring *r, uint8_t *p, size_t n)
{
    size_t done = 0;
    while (done < n && r->n) {
        size_t k = r->size - r->head;
        if (k > r->n)
            k = r->n;
        if (k > n - done)
            k = n - done;
        memcpy(p + done, r->buf + r->head, k);
        r->head = (r->head + k) % r->size;
        r->n -= k;
        done += k;
    }
    return done;
}

/* the oldest bytes as one piece (for write) */
static size_t ring_span(const ring *r, const uint8_t **p)
{
    size_t k = r->size - r->head;
    *p = r->buf + r->head;
    return k < r->n ? k : r->n;
}

static void ring_drop(ring *r, size_t n)
{
    r->head = (r->head + n) % r->size;
    r->n -= n;
}

/* the free space after the newest byte as one piece (for read) */
static size_t ring_room_span(const ring *r, uint8_t **p)
{
    size_t tail = (r->head + r->n) % r->size;
    size_t k = r->size - tail;
    *p = r->buf + tail;
    return k < r->size - r->n ? k : r->size - r->n;
}

/* ------------------------------------------------------------------ */
/* ghal_serial                                                        */
/* ------------------------------------------------------------------ */

#define SERIAL_RX_SIZE  4096
/* small, as a UART's FIFO: what is in it goes out even after the
 * driver stopped sending (XOFF) */
#define SERIAL_TX_SIZE  64
#define MODEM_POLL_MS   50
#define HUP_RETRY_MS    100

struct ghal_serial {
    int             fd;
    int             wake[2];        /* the thread's wake-up pipe */
    pthread_t       thread;
    pthread_mutex_t lock;
    ring            rx, tx;
    uint8_t         rxbuf[SERIAL_RX_SIZE], txbuf[SERIAL_TX_SIZE];
    unsigned        events, errors;
    int             has_modem;      /* TIOCMGET works */
    unsigned        lines;          /* the inputs, last seen */
    int             stop;
};

static unsigned lines_in(int bits)
{
    unsigned l = 0;
    if (bits & TIOCM_CTS) l |= GHAL_SERIAL_CTS;
    if (bits & TIOCM_DSR) l |= GHAL_SERIAL_DSR;
    if (bits & TIOCM_RI)  l |= GHAL_SERIAL_RI;
    if (bits & TIOCM_CD)  l |= GHAL_SERIAL_DCD;
    return l;
}

static void serial_wake(ghal_serial *s)
{
    char c = 0;
    ssize_t r;
    do
        r = write(s->wake[1], &c, 1);
    while (r < 0 && errno == EINTR);
}

static void *serial_main(void *arg)
{
    ghal_serial *s = arg;
    int hup = 0;

    for (;;) {
        struct pollfd pfd[2];
        int nfds = 1, timeout = -1, r, raise;

        pthread_mutex_lock(&s->lock);
        if (s->stop) {
            pthread_mutex_unlock(&s->lock);
            return NULL;
        }
        pfd[0].fd = s->wake[0];
        pfd[0].events = POLLIN;
        pfd[1].fd = s->fd;
        pfd[1].events = 0;
        if (s->rx.n < s->rx.size)
            pfd[1].events |= POLLIN;
        if (s->tx.n)
            pfd[1].events |= POLLOUT;
        pthread_mutex_unlock(&s->lock);
        /* a hung-up device (the other end of a pty closed) reports
         * POLLHUP for good: look again a little later */
        if (hup)
            timeout = HUP_RETRY_MS;
        else
            nfds = 2;
        if (s->has_modem && (timeout < 0 || timeout > MODEM_POLL_MS))
            timeout = MODEM_POLL_MS;
        r = poll(pfd, (nfds_t)nfds, timeout);
        if (r < 0 && errno != EINTR)
            return NULL;
        if (r <= 0) {
            pfd[0].revents = 0;
            pfd[1].revents = 0;
        }
        if (hup) {
            hup = 0;
            pfd[1].revents = 0;
        }
        if (pfd[0].revents & POLLIN) {
            char junk[32];
            while (read(s->wake[0], junk, sizeof junk) > 0)
                ;
        }
        pthread_mutex_lock(&s->lock);
        if (pfd[1].revents & POLLIN) {
            uint8_t *p;
            size_t k = ring_room_span(&s->rx, &p);
            ssize_t n = k ? read(s->fd, p, k) : 0;
            if (n > 0) {
                s->rx.n += (size_t)n;
                s->events |= GHAL_SERIAL_RX;
            } else if (k && (n == 0 || errno == EIO))
                hup = 1;
        } else if (pfd[1].revents & (POLLHUP | POLLERR))
            hup = 1;
        if (pfd[1].revents & POLLOUT) {
            const uint8_t *p;
            size_t k = ring_span(&s->tx, &p);
            ssize_t n = k ? write(s->fd, p, k) : 0;
            if (n > 0) {
                ring_drop(&s->tx, (size_t)n);
                s->events |= GHAL_SERIAL_TX;
            } else if (n < 0 && errno == EIO)
                hup = 1;
        }
        if (s->has_modem) {
            int bits;
            if (ioctl(s->fd, TIOCMGET, &bits) == 0 &&
                lines_in(bits) != s->lines) {
                s->lines = lines_in(bits);
                s->events |= GHAL_SERIAL_MODEM;
            }
        }
        raise = s->events != 0;
        pthread_mutex_unlock(&s->lock);
        if (raise)
            ghal_irq_raise(GHAL_IRQ_SERIAL);
    }
}

static speed_t speed_of(uint32_t baud)
{
    static const struct { uint32_t baud; speed_t sp; } t[] = {
        { 50, B50 }, { 75, B75 }, { 110, B110 }, { 134, B134 },
        { 150, B150 }, { 200, B200 }, { 300, B300 }, { 600, B600 },
        { 1200, B1200 }, { 1800, B1800 }, { 2400, B2400 },
        { 4800, B4800 }, { 9600, B9600 }, { 19200, B19200 },
        { 38400, B38400 }, { 57600, B57600 }, { 115200, B115200 }
    };
    size_t i, best = 0;
    uint32_t d = UINT32_MAX;
    for (i = 0; i < sizeof t / sizeof t[0]; i++) {
        uint32_t e = t[i].baud > baud ? t[i].baud - baud : baud - t[i].baud;
        if (e < d) {
            d = e;
            best = i;
        }
    }
    return t[best].sp;
}

ghal_status ghal_serial_open(const char *path, ghal_serial **out)
{
    ghal_serial *s;
    struct termios tio;
    int bits;

    if (!out)
        return GHAL_ERR_INVAL;
    *out = NULL;
    if (!path || !*path)
        return GHAL_ERR_INVAL;
    s = calloc(1, sizeof *s);
    if (!s)
        return GHAL_ERR_NOMEM;
    s->fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (s->fd < 0) {
        ghal_status st = errno == ENOENT ? GHAL_ERR_NOTFOUND :
            errno == EACCES || errno == EBUSY ? GHAL_ERR_ACCESS :
            GHAL_ERR_HOST;
        free(s);
        return st;
    }
    if (tcgetattr(s->fd, &tio) != 0) {      /* not a tty */
        close(s->fd);
        free(s);
        return GHAL_ERR_INVAL;
    }
    cfmakeraw(&tio);
    tio.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS);
    tio.c_cflag |= CS8 | CLOCAL | CREAD;
    tio.c_iflag &= ~(IXON | IXOFF | IXANY | INPCK);
    tio.c_cc[VMIN] = 1;
    tio.c_cc[VTIME] = 0;
    cfsetispeed(&tio, B9600);
    cfsetospeed(&tio, B9600);
    (void)tcsetattr(s->fd, TCSANOW, &tio);
    if (pipe2(s->wake, O_NONBLOCK | O_CLOEXEC) != 0) {
        close(s->fd);
        free(s);
        return GHAL_ERR_HOST;
    }
    s->rx.buf = s->rxbuf;
    s->rx.size = sizeof s->rxbuf;
    s->tx.buf = s->txbuf;
    s->tx.size = sizeof s->txbuf;
    if (ioctl(s->fd, TIOCMGET, &bits) == 0) {
        s->has_modem = 1;
        s->lines = lines_in(bits);
    } else
        s->lines = GHAL_SERIAL_CTS | GHAL_SERIAL_DSR | GHAL_SERIAL_DCD;
    pthread_mutex_init(&s->lock, NULL);
    if (pthread_create(&s->thread, NULL, serial_main, s) != 0) {
        pthread_mutex_destroy(&s->lock);
        close(s->wake[0]);
        close(s->wake[1]);
        close(s->fd);
        free(s);
        return GHAL_ERR_HOST;
    }
    *out = s;
    return GHAL_OK;
}

/* Not inside ghal_crit (the thread may be raising the interrupt). */
void ghal_serial_close(ghal_serial *s)
{
    if (!s)
        return;
    pthread_mutex_lock(&s->lock);
    s->stop = 1;
    pthread_mutex_unlock(&s->lock);
    serial_wake(s);
    pthread_join(s->thread, NULL);
    pthread_mutex_destroy(&s->lock);
    close(s->wake[0]);
    close(s->wake[1]);
    close(s->fd);
    free(s);
}

ghal_status ghal_serial_set_format(ghal_serial *s, uint32_t baud,
                                   unsigned bits, unsigned parity,
                                   unsigned stop, int brk)
{
    struct termios tio;
    static const tcflag_t sizes[] = { CS5, CS6, CS7, CS8 };

    if (!s || bits < 5 || bits > 8 || parity > GHAL_SERIAL_PARITY_SPACE ||
        stop < 1 || stop > 2)
        return GHAL_ERR_INVAL;
    if (tcgetattr(s->fd, &tio) != 0)
        return GHAL_ERR_HOST;
    tio.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB);
#ifdef CMSPAR
    tio.c_cflag &= ~CMSPAR;
#endif
    tio.c_cflag |= sizes[bits - 5];
    if (stop == 2)
        tio.c_cflag |= CSTOPB;
    switch (parity) {
    case GHAL_SERIAL_PARITY_ODD:
        tio.c_cflag |= PARENB | PARODD;
        break;
    case GHAL_SERIAL_PARITY_EVEN:
        tio.c_cflag |= PARENB;
        break;
#ifdef CMSPAR
    case GHAL_SERIAL_PARITY_MARK:
        tio.c_cflag |= PARENB | PARODD | CMSPAR;
        break;
    case GHAL_SERIAL_PARITY_SPACE:
        tio.c_cflag |= PARENB | CMSPAR;
        break;
#endif
    default:
        break;
    }
    cfsetispeed(&tio, speed_of(baud));
    cfsetospeed(&tio, speed_of(baud));
    (void)tcsetattr(s->fd, TCSANOW, &tio);
    (void)ioctl(s->fd, brk ? TIOCSBRK : TIOCCBRK);
    return GHAL_OK;
}

void ghal_serial_set_modem(ghal_serial *s, unsigned lines)
{
    int bits;
    if (!s || !s->has_modem || ioctl(s->fd, TIOCMGET, &bits) != 0)
        return;
    bits &= ~(TIOCM_DTR | TIOCM_RTS);
    if (lines & GHAL_SERIAL_DTR)
        bits |= TIOCM_DTR;
    if (lines & GHAL_SERIAL_RTS)
        bits |= TIOCM_RTS;
    (void)ioctl(s->fd, TIOCMSET, &bits);
}

unsigned ghal_serial_get_modem(ghal_serial *s)
{
    unsigned l;
    if (!s)
        return 0;
    pthread_mutex_lock(&s->lock);
    l = s->lines;
    pthread_mutex_unlock(&s->lock);
    return l;
}

size_t ghal_serial_write(ghal_serial *s, const void *p, size_t n)
{
    size_t done;
    if (!s)
        return 0;
    pthread_mutex_lock(&s->lock);
    done = ring_put(&s->tx, p, n);
    pthread_mutex_unlock(&s->lock);
    if (done)
        serial_wake(s);
    return done;
}

size_t ghal_serial_tx_room(ghal_serial *s)
{
    size_t k;
    if (!s)
        return 0;
    pthread_mutex_lock(&s->lock);
    k = s->tx.size - s->tx.n;
    pthread_mutex_unlock(&s->lock);
    return k;
}

size_t ghal_serial_tx_pending(ghal_serial *s)
{
    size_t k;
    if (!s)
        return 0;
    pthread_mutex_lock(&s->lock);
    k = s->tx.n;
    pthread_mutex_unlock(&s->lock);
    return k;
}

size_t ghal_serial_read(ghal_serial *s, void *p, size_t n)
{
    size_t done, before;
    if (!s)
        return 0;
    pthread_mutex_lock(&s->lock);
    before = s->rx.n;
    done = ring_get(&s->rx, p, n);
    pthread_mutex_unlock(&s->lock);
    if (before == s->rx.size && done)
        serial_wake(s);                 /* room again: read on */
    return done;
}

size_t ghal_serial_rx_avail(ghal_serial *s)
{
    size_t k;
    if (!s)
        return 0;
    pthread_mutex_lock(&s->lock);
    k = s->rx.n;
    pthread_mutex_unlock(&s->lock);
    return k;
}

unsigned ghal_serial_events(ghal_serial *s, unsigned *errors)
{
    unsigned e;
    if (errors)
        *errors = 0;
    if (!s)
        return 0;
    pthread_mutex_lock(&s->lock);
    e = s->events;
    s->events = 0;
    if (errors)
        *errors = s->errors;
    s->errors = 0;
    pthread_mutex_unlock(&s->lock);
    return e;
}

void ghal_serial_flush(ghal_serial *s, int rx, int tx)
{
    if (!s)
        return;
    pthread_mutex_lock(&s->lock);
    if (rx) {
        s->rx.head = s->rx.n = 0;
        (void)tcflush(s->fd, TCIFLUSH);
    }
    if (tx) {
        s->tx.head = s->tx.n = 0;
        (void)tcflush(s->fd, TCOFLUSH);
    }
    pthread_mutex_unlock(&s->lock);
    serial_wake(s);
}

void ghal_serial_kick(ghal_serial *s)
{
    if (!s)
        return;
    pthread_mutex_lock(&s->lock);
    s->events |= GHAL_SERIAL_TX;
    pthread_mutex_unlock(&s->lock);
    serial_wake(s);
}

/* ------------------------------------------------------------------ */
/* ghal_parallel                                                      */
/* ------------------------------------------------------------------ */

#define PARALLEL_SIZE   4096

struct ghal_parallel {
    int             fd;
    int             is_lp;          /* LPGETSTATUS works */
    pthread_t       thread;
    pthread_mutex_t lock;
    pthread_cond_t  cv;             /* data came, or stop */
    ring            r;
    uint8_t         buf[PARALLEL_SIZE];
    unsigned        failed;
    int             stop, drain;
};

static void *parallel_main(void *arg)
{
    ghal_parallel *p = arg;

    for (;;) {
        const uint8_t *b;
        size_t k;
        ssize_t n;

        pthread_mutex_lock(&p->lock);
        while (!p->r.n && !p->stop)
            pthread_cond_wait(&p->cv, &p->lock);
        if (p->stop && (!p->drain || !p->r.n || p->failed)) {
            pthread_mutex_unlock(&p->lock);
            return NULL;
        }
        k = ring_span(&p->r, &b);   /* only this thread takes bytes out */
        pthread_mutex_unlock(&p->lock);
        do
            n = write(p->fd, b, k);
        while (n < 0 && errno == EINTR);
        pthread_mutex_lock(&p->lock);
        if (n > 0)
            ring_drop(&p->r, (size_t)n);
        else {
            p->failed = 1;          /* for good: what is left is lost */
            p->r.head = p->r.n = 0;
        }
        pthread_mutex_unlock(&p->lock);
        ghal_irq_raise(GHAL_IRQ_PARALLEL);
    }
}

ghal_status ghal_parallel_open(const char *path, ghal_parallel **out)
{
    ghal_parallel *p;
    struct stat st;

    if (!out)
        return GHAL_ERR_INVAL;
    *out = NULL;
    if (!path || !*path)
        return GHAL_ERR_INVAL;
    p = calloc(1, sizeof *p);
    if (!p)
        return GHAL_ERR_NOMEM;
    p->fd = open(path, O_WRONLY | O_CREAT | O_APPEND | O_NOCTTY | O_CLOEXEC,
                 0666);
    if (p->fd < 0) {
        ghal_status s = errno == ENOENT ? GHAL_ERR_NOTFOUND :
            errno == EACCES || errno == EBUSY ? GHAL_ERR_ACCESS :
            GHAL_ERR_HOST;
        free(p);
        return s;
    }
#ifdef LPGETSTATUS
    if (fstat(p->fd, &st) == 0 && S_ISCHR(st.st_mode)) {
        int status;
        p->is_lp = ioctl(p->fd, LPGETSTATUS, &status) == 0;
    }
#else
    (void)st;
#endif
    p->r.buf = p->buf;
    p->r.size = sizeof p->buf;
    pthread_mutex_init(&p->lock, NULL);
    pthread_cond_init(&p->cv, NULL);
    if (pthread_create(&p->thread, NULL, parallel_main, p) != 0) {
        pthread_cond_destroy(&p->cv);
        pthread_mutex_destroy(&p->lock);
        close(p->fd);
        free(p);
        return GHAL_ERR_HOST;
    }
    *out = p;
    return GHAL_OK;
}

/* Not inside ghal_crit (the thread may be raising the interrupt). */
void ghal_parallel_close(ghal_parallel *p, int drain)
{
    if (!p)
        return;
    pthread_mutex_lock(&p->lock);
    p->stop = 1;
    p->drain = drain;
    pthread_cond_signal(&p->cv);
    pthread_mutex_unlock(&p->lock);
    pthread_join(p->thread, NULL);
    pthread_cond_destroy(&p->cv);
    pthread_mutex_destroy(&p->lock);
    close(p->fd);
    free(p);
}

size_t ghal_parallel_write(ghal_parallel *p, const void *b, size_t n)
{
    size_t done;
    if (!p)
        return 0;
    pthread_mutex_lock(&p->lock);
    done = p->failed ? 0 : ring_put(&p->r, b, n);
    if (done)
        pthread_cond_signal(&p->cv);
    pthread_mutex_unlock(&p->lock);
    return done;
}

size_t ghal_parallel_room(ghal_parallel *p)
{
    size_t k;
    if (!p)
        return 0;
    pthread_mutex_lock(&p->lock);
    k = p->failed ? 0 : p->r.size - p->r.n;
    pthread_mutex_unlock(&p->lock);
    return k;
}

size_t ghal_parallel_pending(ghal_parallel *p)
{
    size_t k;
    if (!p)
        return 0;
    pthread_mutex_lock(&p->lock);
    k = p->r.n;
    pthread_mutex_unlock(&p->lock);
    return k;
}

unsigned ghal_parallel_status(ghal_parallel *p)
{
    unsigned s = 0;
    if (!p)
        return GHAL_PARALLEL_FAILED;
    pthread_mutex_lock(&p->lock);
    if (p->failed)
        s |= GHAL_PARALLEL_FAILED;
    pthread_mutex_unlock(&p->lock);
#ifdef LPGETSTATUS
    if (p->is_lp) {
        int st;
        if (ioctl(p->fd, LPGETSTATUS, &st) == 0) {
            if (!(st & LP_PBUSY))       /* active low */
                s |= GHAL_PARALLEL_BUSY;
            if (!(st & LP_PSELECD))
                s |= GHAL_PARALLEL_OFFLINE;
            if (st & LP_POUTPA)
                s |= GHAL_PARALLEL_NOPAPER;
            if (!(st & LP_PERRORP))     /* active low */
                s |= GHAL_PARALLEL_ERROR;
        }
    }
#endif
    return s;
}
