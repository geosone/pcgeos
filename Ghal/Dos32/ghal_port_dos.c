/*
 * ghal_port_dos.c -- the ports of the dos32 host: ghal_io reaches the
 * PC's I/O ports and the BIOS data area, so the serial and parallel
 * drivers program the UARTs and printer ports themselves, as in DOS16
 * ("DOS stays DOS").  ghal_serial and ghal_parallel, the host ports of
 * the other hosts, are not here (GHAL-Concept.md section 5).
 *
 * ghal_dos: the DOS host services of the drivers of PC hardware: real-
 * mode interrupts, conventional memory, physical memory.
 */
#include "ghal.h"

#include <stddef.h>
#include <string.h>

#ifdef __DJGPP__
#include <dpmi.h>
#include <go32.h>
#include <pc.h>
#include <sys/farptr.h>
#include <sys/nearptr.h>
#else
#include <conio.h>
#include <i86.h>
#endif

uint8_t ghal_io_in8(uint16_t port)
{
#ifdef __DJGPP__
    return inportb(port);
#else
    return (uint8_t)inp(port);
#endif
}

void ghal_io_out8(uint16_t port, uint8_t value)
{
#ifdef __DJGPP__
    outportb(port, value);
#else
    outp(port, value);
#endif
}

uint16_t ghal_bios_word(unsigned offset)
{
#ifdef __DJGPP__
    return _farpeekw(_dos_ds, 0x400 + offset);
#else
    return *(volatile uint16_t *)(0x400 + offset);  /* flat: linear 1st MB */
#endif
}

uint16_t ghal_io_in16(uint16_t port)
{
#ifdef __DJGPP__
    return inportw(port);
#else
    return (uint16_t)inpw(port);
#endif
}

void ghal_io_out16(uint16_t port, uint16_t value)
{
#ifdef __DJGPP__
    outportw(port, value);
#else
    outpw(port, value);
#endif
}

uint32_t ghal_io_in32(uint16_t port)
{
#ifdef __DJGPP__
    return inportl(port);
#else
    return (uint32_t)inpd(port);
#endif
}

void ghal_io_out32(uint16_t port, uint32_t value)
{
#ifdef __DJGPP__
    outportl(port, value);
#else
    outpd(port, value);
#endif
}

/* ------------------------------------------------------------------ */
/* ghal_dos: the DOS host services (GHAL-Concept.md 4.6)              */
/* ------------------------------------------------------------------ */
/* DJGPP: memory outside the program's segment is reached with near    */
/* pointers: __djgpp_nearptr_enable sets the data segment's limit to   */
/* 4G, and linear address a is the pointer a + __djgpp_conventional_   */
/* base (it does not move: _CRT0_FLAG_NONMOVE_SBRK, ghal_dos32.c).     */
/* Watcom under DOS/32A is flat and zero-based: the pointer is the     */
/* linear address; DPMI is called through int 31h.                    */

#ifdef __DJGPP__
static int NearOn(void)
{
    static int on;

    if (!on)
        on = __djgpp_nearptr_enable() ? 1 : -1;
    return on > 0;
}

static void *Linear(uint32_t a)
{
    return NearOn() ? (void *)(a + __djgpp_conventional_base) : NULL;
}
#else
static int Dpmi(union REGS *r, struct SREGS *s)
{
    int386x(0x31, r, r, s);
    return !r->x.cflag;
}

static void *Linear(uint32_t a)
{
    return (void *)a;
}
#endif

ghal_status ghal_dos_int(unsigned vector, ghal_dos_regs *r)
{
    if (!r || vector > 0xff)
        return GHAL_ERR_INVAL;
#ifdef __DJGPP__
    {
        __dpmi_regs d;

        typedef char same_layout[sizeof(d) >= 50 &&
                                 offsetof(ghal_dos_regs, ss) == 48 ? 1 : -1];
        (void)sizeof(same_layout);
        memset(&d, 0, sizeof(d));
        memcpy(&d, r, 50);
        if (__dpmi_simulate_real_mode_interrupt((int)vector, &d) != 0)
            return GHAL_ERR_HOST;
        memcpy(r, &d, 50);
    }
#else
    {
        union REGS g;
        struct SREGS s;

        segread(&s);
        memset(&g, 0, sizeof(g));
        g.w.ax = 0x0300;
        g.h.bl = (unsigned char)vector;
        s.es = s.ds;
        g.x.edi = (unsigned)r;
        if (!Dpmi(&g, &s))
            return GHAL_ERR_HOST;
    }
#endif
    return GHAL_OK;
}

ghal_status ghal_dos_call(ghal_dos_regs *r)
{
    if (!r || !r->cs)
        return GHAL_ERR_INVAL;
#ifdef __DJGPP__
    {
        __dpmi_regs d;

        memset(&d, 0, sizeof(d));
        memcpy(&d, r, 50);
        if (__dpmi_simulate_real_mode_procedure_retf(&d) != 0)
            return GHAL_ERR_HOST;
        memcpy(r, &d, 50);
    }
#else
    {
        union REGS g;
        struct SREGS s;

        segread(&s);
        memset(&g, 0, sizeof(g));
        g.w.ax = 0x0301;
        s.es = s.ds;
        g.x.edi = (unsigned)r;
        if (!Dpmi(&g, &s))
            return GHAL_ERR_HOST;
    }
#endif
    return GHAL_OK;
}

void *ghal_dos_ptr(uint32_t linear)
{
    if (!linear || linear > 0xfffff)
        return NULL;
    return Linear(linear);
}

/* conventional memory: paragraphs; the DPMI selector in *sel */
static int DosAlloc(unsigned paras, uint16_t *seg, uint16_t *sel)
{
#ifdef __DJGPP__
    int s, r = __dpmi_allocate_dos_memory((int)paras, &s);
    if (r == -1)
        return 0;
    *seg = (uint16_t)r;
    *sel = (uint16_t)s;
    return 1;
#else
    union REGS g;
    struct SREGS s;

    segread(&s);
    memset(&g, 0, sizeof(g));
    g.w.ax = 0x0100;
    g.w.bx = (unsigned short)paras;
    if (!Dpmi(&g, &s))
        return 0;
    *seg = g.w.ax;
    *sel = g.w.dx;
    return 1;
#endif
}

static void DosFree(uint16_t sel)
{
#ifdef __DJGPP__
    __dpmi_free_dos_memory(sel);
#else
    union REGS g;
    struct SREGS s;

    segread(&s);
    memset(&g, 0, sizeof(g));
    g.w.ax = 0x0101;
    g.w.dx = sel;
    Dpmi(&g, &s);
#endif
}

ghal_status ghal_dos_mem_alloc(uint32_t size, unsigned flags,
                               ghal_dos_mem *out)
{
    uint32_t start, alloc = size;
    uint16_t seg, sel;

    if (!out)
        return GHAL_ERR_INVAL;
    memset(out, 0, sizeof(*out));
    if (!size || size > 0x9ffff ||
        ((flags & GHAL_DOS_MEM_DMA) && size > 0x10000))
        return GHAL_ERR_INVAL;
    /* for DMA twice the size: one half of it crosses no 64K boundary */
    if (flags & GHAL_DOS_MEM_DMA)
        alloc = size * 2;
    if (!DosAlloc((alloc + 15) / 16, &seg, &sel))
        return GHAL_ERR_NOMEM;
    start = (uint32_t)seg << 4;
    if ((flags & GHAL_DOS_MEM_DMA) &&
        (start >> 16) != ((start + size - 1) >> 16))
        start = (start + 0xffff) & ~(uint32_t)0xffff;
    out->ptr = Linear(start);
    if (!out->ptr) {
        DosFree(sel);
        return GHAL_ERR_UNSUPPORTED;
    }
    out->segment = (uint16_t)(start >> 4);
    out->handle = sel;
    out->phys = start;
    out->size = size;
    return GHAL_OK;
}

void ghal_dos_mem_free(ghal_dos_mem *m)
{
    if (m && m->ptr) {
        DosFree(m->handle);
        memset(m, 0, sizeof(*m));
    }
}

ghal_status ghal_phys_map(uint32_t phys, uint32_t size, void **out)
{
    void *p;

    if (!out || !size)
        return GHAL_ERR_INVAL;
    *out = NULL;
    if (phys < 0x100000 && size <= 0x100000 - phys) {
        p = Linear(phys);
    } else {
#ifdef __DJGPP__
        __dpmi_meminfo mi;

        if (!NearOn())
            return GHAL_ERR_UNSUPPORTED;
        mi.handle = 0;
        mi.address = phys;
        mi.size = size;
        if (__dpmi_physical_address_mapping(&mi) != 0)
            return GHAL_ERR_HOST;
        p = Linear(mi.address);
#else
        union REGS g;
        struct SREGS s;

        segread(&s);
        memset(&g, 0, sizeof(g));
        g.w.ax = 0x0800;
        g.w.bx = (unsigned short)(phys >> 16);
        g.w.cx = (unsigned short)phys;
        g.w.si = (unsigned short)(size >> 16);
        g.w.di = (unsigned short)size;
        if (!Dpmi(&g, &s))
            return GHAL_ERR_HOST;
        p = (void *)((uint32_t)g.w.bx << 16 | g.w.cx);
#endif
    }
    if (!p)
        return GHAL_ERR_UNSUPPORTED;
    *out = p;
    return GHAL_OK;
}

void ghal_phys_unmap(void *p, uint32_t size)
{
    uint32_t linear;

    (void)size;
    if (!p)
        return;
#ifdef __DJGPP__
    linear = (uint32_t)((uintptr_t)p - __djgpp_conventional_base);
#else
    linear = (uint32_t)p;
#endif
    if (linear < 0x100000)
        return;                         /* the first megabyte itself */
#ifdef __DJGPP__
    {
        __dpmi_meminfo mi;

        mi.handle = 0;
        mi.address = linear;
        mi.size = 0;
        __dpmi_free_physical_address_mapping(&mi);
    }
#else
    {
        union REGS g;
        struct SREGS s;

        segread(&s);
        memset(&g, 0, sizeof(g));
        g.w.ax = 0x0801;
        g.w.bx = (unsigned short)(linear >> 16);
        g.w.cx = (unsigned short)linear;
        Dpmi(&g, &s);
    }
#endif
}

/* ------------------------------------------------------------------ */
/* no host ports                                                      */
/* ------------------------------------------------------------------ */

ghal_status ghal_serial_open(const char *path, ghal_serial **out)
{
    (void)path;
    if (out)
        *out = NULL;
    return GHAL_ERR_UNSUPPORTED;
}

void ghal_serial_close(ghal_serial *s) { (void)s; }

ghal_status ghal_serial_set_format(ghal_serial *s, uint32_t baud,
                                   unsigned bits, unsigned parity,
                                   unsigned stop, int brk)
{
    (void)s; (void)baud; (void)bits; (void)parity; (void)stop; (void)brk;
    return GHAL_ERR_UNSUPPORTED;
}

void ghal_serial_set_modem(ghal_serial *s, unsigned lines)
{
    (void)s;
    (void)lines;
}

unsigned ghal_serial_get_modem(ghal_serial *s) { (void)s; return 0; }

size_t ghal_serial_write(ghal_serial *s, const void *p, size_t n)
{
    (void)s; (void)p; (void)n;
    return 0;
}

size_t ghal_serial_tx_room(ghal_serial *s) { (void)s; return 0; }
size_t ghal_serial_tx_pending(ghal_serial *s) { (void)s; return 0; }

size_t ghal_serial_read(ghal_serial *s, void *p, size_t n)
{
    (void)s; (void)p; (void)n;
    return 0;
}

size_t ghal_serial_rx_avail(ghal_serial *s) { (void)s; return 0; }

unsigned ghal_serial_events(ghal_serial *s, unsigned *errors)
{
    (void)s;
    if (errors)
        *errors = 0;
    return 0;
}

void ghal_serial_flush(ghal_serial *s, int rx, int tx)
{
    (void)s; (void)rx; (void)tx;
}

void ghal_serial_kick(ghal_serial *s) { (void)s; }

ghal_status ghal_parallel_open(const char *path, ghal_parallel **out)
{
    (void)path;
    if (out)
        *out = NULL;
    return GHAL_ERR_UNSUPPORTED;
}

void ghal_parallel_close(ghal_parallel *p, int drain)
{
    (void)p;
    (void)drain;
}

size_t ghal_parallel_write(ghal_parallel *p, const void *b, size_t n)
{
    (void)p; (void)b; (void)n;
    return 0;
}

size_t ghal_parallel_room(ghal_parallel *p) { (void)p; return 0; }
size_t ghal_parallel_pending(ghal_parallel *p) { (void)p; return 0; }

unsigned ghal_parallel_status(ghal_parallel *p)
{
    (void)p;
    return GHAL_PARALLEL_FAILED;
}
