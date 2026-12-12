/*
 * test_ghal_dos.c -- the DOS host services of ghal.h (ghal_dos_*,
 * ghal_phys_*, ghal_io_in16/32): on dos32 against the PC that QEMU gives
 * dosrun, elsewhere they must say GHAL_ERR_UNSUPPORTED.
 *
 *   - ghal_dos_int: int 12h gives the memory size the BIOS data area
 *     has; int 10h AX=1017h fills a real-mode buffer (the DAC's colours)
 *   - ghal_dos_ptr: the BIOS data area as ghal_bios_word reads it
 *   - ghal_dos_mem_alloc: a DMA buffer crosses no 64K boundary, its
 *     pointer, segment and physical address agree
 *   - ghal_phys_map: the text screen at B8000h (the first megabyte) and
 *     the VESA frame buffer of QEMU's VGA (a DPMI mapping)
 *   - ghal_io_in16/32: the PCI host bridge's IDs (port CF8h/CFCh)
 *   - ghal_dos_callback: a real-mode stub far-calls a callback, which
 *     sees its registers and stack and changes them (DJGPP; Watcom:
 *     unsupported)
 *   - ghal_cleanup (every host): run at the exit, last added first, once
 */
#include "ghal.h"

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

#ifdef GEOS_HOST_DOS32
static void Interrupts(void)
{
    ghal_dos_regs r;
    ghal_dos_mem m;
    uint8_t *p;

    memset(&r, 0, sizeof(r));
    CHECK(ghal_dos_int(0x12, &r) == GHAL_OK);
    printf("int 12h: %lu K\n", (unsigned long) (r.eax & 0xffff));
    CHECK((r.eax & 0xffff) == ghal_bios_word(0x13));
    CHECK((r.eax & 0xffff) >= 256 && (r.eax & 0xffff) <= 640);
    CHECK(ghal_dos_int(0x100, &r) == GHAL_ERR_INVAL);

    /* the DAC's first 16 colours into a real-mode buffer */
    CHECK(ghal_dos_mem_alloc(48, 0, &m) == GHAL_OK);
    if (!m.ptr)
        return;
    p = m.ptr;
    memset(p, 0xaa, 48);
    memset(&r, 0, sizeof(r));
    r.eax = 0x1017;
    r.ebx = 0;
    r.ecx = 16;
    r.es = m.segment;
    r.edx = 0;
    CHECK(ghal_dos_int(0x10, &r) == GHAL_OK);
    printf("DAC 0: %u %u %u, 15: %u %u %u\n", p[0], p[1], p[2], p[45],
           p[46], p[47]);
    CHECK(p[0] == 0 && p[1] == 0 && p[2] == 0);         /* black */
    CHECK(p[45] != 0xaa && p[46] != 0xaa && p[47] != 0xaa);
    ghal_dos_mem_free(&m);
    CHECK(m.ptr == NULL);
}

static void Memory(void)
{
    ghal_dos_mem m;
    uint8_t *w = ghal_dos_ptr(0x400);
    void *t;
    int i;

    CHECK(w != NULL);
    if (w)
        CHECK((w[0x13] | w[0x14] << 8) == ghal_bios_word(0x13));
    CHECK(ghal_dos_ptr(0) == NULL && ghal_dos_ptr(0x100000) == NULL);

    for (i = 0; i < 4; i++) {
        CHECK(ghal_dos_mem_alloc(0x8000, GHAL_DOS_MEM_DMA, &m) == GHAL_OK);
        if (!m.ptr)
            break;
        CHECK((m.phys >> 16) == ((m.phys + m.size - 1) >> 16));
        CHECK(m.phys == (uint32_t) m.segment << 4 && m.size == 0x8000);
        CHECK(m.ptr == ghal_dos_ptr(m.phys));
        memset(m.ptr, i, m.size);
        ghal_dos_mem_free(&m);
    }
    CHECK(ghal_dos_mem_alloc(0x10001, GHAL_DOS_MEM_DMA, &m) ==
          GHAL_ERR_INVAL);

    /* the text screen: the same memory as ghal_dos_ptr's */
    CHECK(ghal_phys_map(0xb8000, 4000, &t) == GHAL_OK);
    CHECK(t == ghal_dos_ptr(0xb8000));
    ghal_phys_unmap(t, 4000);
}

/* QEMU's VGA: VBE 2.0 with a linear frame buffer above 1M */
static void FrameBuffer(void)
{
    ghal_dos_mem m;
    ghal_dos_regs r;
    uint8_t *b;
    uint16_t *modes;
    uint32_t lfb = 0, mode;
    volatile uint32_t *p;
    int i;

    CHECK(ghal_dos_mem_alloc(1024, 0, &m) == GHAL_OK);
    if (!m.ptr)
        return;
    b = m.ptr;
    memset(b, 0, 1024);
    memcpy(b, "VBE2", 4);
    memset(&r, 0, sizeof(r));
    r.eax = 0x4f00;
    r.es = m.segment;
    CHECK(ghal_dos_int(0x10, &r) == GHAL_OK && (r.eax & 0xffff) == 0x4f);
    modes = ghal_dos_ptr((uint32_t) (b[0x10] | b[0x11] << 8) * 16 +
                         (b[0x0e] | b[0x0f] << 8));
    CHECK(modes != NULL);
    for (i = 0; modes && i < 64 && modes[i] != 0xffff && !lfb; i++) {
        mode = modes[i];
        memset(&r, 0, sizeof(r));
        r.eax = 0x4f01;
        r.ecx = mode;
        r.es = m.segment;
        r.edi = 512;
        if (ghal_dos_int(0x10, &r) != GHAL_OK || (r.eax & 0xffff) != 0x4f)
            continue;
        if ((b[512] & 0x80) != 0)
            lfb = (uint32_t) b[512 + 0x28] | (uint32_t) b[512 + 0x29] << 8 |
                  (uint32_t) b[512 + 0x2a] << 16 |
                  (uint32_t) b[512 + 0x2b] << 24;
    }
    ghal_dos_mem_free(&m);
    printf("VESA frame buffer at %08lx\n", (unsigned long) lfb);
    CHECK(lfb >= 0x100000);
    if (lfb < 0x100000)
        return;
    CHECK(ghal_phys_map(lfb, 0x10000, (void **) &p) == GHAL_OK);
    if (p) {
        /* the VGA's memory, though the mode is text: it keeps a word */
        uint32_t old = p[1000];
        p[1000] = 0x12345678;
        CHECK(p[1000] == 0x12345678);
        p[1000] = old;
        ghal_phys_unmap((void *) p, 0x10000);
    }
}


/* a real-mode callback, far-called by a stub in conventional memory that
 * an unused interrupt vector (65h) points to */
static int cbCalls, cbInIrq;
static uint16_t cbRetIp;

static void Callback(ghal_dos_regs *r, void *ctx)
{
    uint16_t *stack = ghal_dos_ptr((uint32_t) r->ss * 16 + r->sp);

    cbCalls++;
    cbInIrq = ghal_irq_active();
    cbRetIp = stack ? stack[0] : 0xffff;
    r->eax = (r->eax & 0xffff0000u) | ((r->eax + *(int *) ctx) & 0xffff);
    r->ebx = 0xbeef;
}

static void Callbacks(void)
{
    static const uint8_t stubCode[] = {
	0x9a, 0, 0, 0, 0,		/* call far callback */
	0xcf				/* iret */
    };
    static int add = 0x111;
    ghal_dos_mem m;
    ghal_dos_regs r;
    uint16_t seg, off, *vec;
    uint8_t *stub;
    uint32_t oldVec;
    ghal_status st;

    st = ghal_dos_callback_alloc(Callback, &add, &seg, &off);
#ifdef __WATCOMC__
    CHECK(st == GHAL_ERR_UNSUPPORTED);
    return;
#endif
    CHECK(st == GHAL_OK);
    if (st != GHAL_OK)
	return;
    printf("callback at %04x:%04x\n", seg, off);
    CHECK(ghal_dos_mem_alloc(16, 0, &m) == GHAL_OK);
    stub = m.ptr;
    memcpy(stub, stubCode, sizeof(stubCode));
    stub[1] = off & 0xff;
    stub[2] = off >> 8;
    stub[3] = seg & 0xff;
    stub[4] = seg >> 8;
    vec = ghal_dos_ptr(0x65 * 4);
    ghal_crit_enter();
    oldVec = vec[0] | (uint32_t) vec[1] << 16;
    vec[0] = 0;
    vec[1] = m.segment;
    ghal_crit_leave();

    memset(&r, 0, sizeof(r));
    r.eax = 0x1000;
    r.ebx = 0x1234;
    CHECK(ghal_dos_int(0x65, &r) == GHAL_OK);
    printf("callback: %d call(s), in irq %d, return ip %04x, "
	   "ax %04lx bx %04lx\n", cbCalls, cbInIrq, cbRetIp,
	   (unsigned long) (r.eax & 0xffff), (unsigned long) (r.ebx & 0xffff));
    CHECK(cbCalls == 1 && cbInIrq);
    CHECK(cbRetIp == 5);		/* after the call: its caller's frame */
    CHECK((r.eax & 0xffff) == 0x1111 && (r.ebx & 0xffff) == 0xbeef);
    r.eax = 0x2000;
    CHECK(ghal_dos_int(0x65, &r) == GHAL_OK);
    CHECK(cbCalls == 2 && (r.eax & 0xffff) == 0x2111);

    ghal_crit_enter();
    vec[0] = oldVec & 0xffff;
    vec[1] = oldVec >> 16;
    ghal_crit_leave();
    ghal_dos_mem_free(&m);
    ghal_dos_callback_free(seg, off);
    /* the slot is free again: four fit */
    {
	uint16_t s[4], o[4];
	int i, n = 0;

	for (i = 0; i < 4; i++)
	    n += ghal_dos_callback_alloc(Callback, &add, &s[i], &o[i]) ==
		 GHAL_OK;
	CHECK(n == 4);
	CHECK(ghal_dos_callback_alloc(Callback, &add, &seg, &off) ==
	      GHAL_ERR_NOMEM);
	for (i = 0; i < n; i++)
	    ghal_dos_callback_free(s[i], o[i]);
    }
}

static void Ports(void)
{
    uint32_t id;

    ghal_io_out32(0xcf8, 0x80000000u);          /* bus 0, device 0 */
    id = ghal_io_in32(0xcfc);
    printf("PCI 0:0.0: %08lx\n", (unsigned long) id);
    CHECK(id != 0xffffffffu && id != 0);
    CHECK(ghal_io_in16(0xcfc) == (id & 0xffff));
    ghal_io_out16(0xcf8, 0);                    /* harmless */
}
#endif

#ifndef GEOS_HOST_DOS32
static void Callback0(ghal_dos_regs *r, void *ctx)
{
    (void) r;
    (void) ctx;
}
#endif

/* ghal_cleanup on every host: B and A run at the exit, in that order and
 * once each (ctest looks for it after "ok"); C was taken off again */
static void CleanupPrint(void *ctx)
{
    printf("cleanup %s\n", (const char *) ctx);
}

static void Cleanups(void)
{
    static const char a[] = "A", b[] = "B", c[] = "C (removed)";

    CHECK(ghal_cleanup_add(CleanupPrint, (void *) a) == GHAL_OK);
    CHECK(ghal_cleanup_add(CleanupPrint, (void *) b) == GHAL_OK);
    CHECK(ghal_cleanup_add(CleanupPrint, (void *) a) == GHAL_OK);
    CHECK(ghal_cleanup_add(CleanupPrint, (void *) c) == GHAL_OK);
    CHECK(ghal_cleanup_add(NULL, NULL) == GHAL_ERR_INVAL);
    ghal_cleanup_remove(CleanupPrint, (void *) c);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef GEOS_HOST_DOS32
    Interrupts();
    Memory();
    FrameBuffer();
    Ports();
    Callbacks();
#else
    {
        ghal_dos_regs r;
        ghal_dos_mem m;
        void *p = &m;
        uint16_t seg = 1, off = 1;

        memset(&r, 0, sizeof(r));
        CHECK(ghal_dos_int(0x10, &r) == GHAL_ERR_UNSUPPORTED);
        CHECK(ghal_dos_ptr(0x400) == NULL);
        CHECK(ghal_dos_mem_alloc(16, 0, &m) == GHAL_ERR_UNSUPPORTED &&
              m.ptr == NULL);
        CHECK(ghal_phys_map(0xa0000, 0x10000, &p) == GHAL_ERR_UNSUPPORTED &&
              p == NULL);
        CHECK(ghal_io_in16(0x3da) == 0xffff &&
              ghal_io_in32(0xcfc) == 0xffffffffu);
        CHECK(ghal_dos_callback_alloc(Callback0, NULL, &seg, &off) ==
              GHAL_ERR_UNSUPPORTED && seg == 0 && off == 0);
    }
#endif
    Cleanups();
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
