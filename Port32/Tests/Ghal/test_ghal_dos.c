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

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef GEOS_HOST_DOS32
    Interrupts();
    Memory();
    FrameBuffer();
    Ports();
#else
    {
        ghal_dos_regs r;
        ghal_dos_mem m;
        void *p = &m;

        memset(&r, 0, sizeof(r));
        CHECK(ghal_dos_int(0x10, &r) == GHAL_ERR_UNSUPPORTED);
        CHECK(ghal_dos_ptr(0x400) == NULL);
        CHECK(ghal_dos_mem_alloc(16, 0, &m) == GHAL_ERR_UNSUPPORTED &&
              m.ptr == NULL);
        CHECK(ghal_phys_map(0xa0000, 0x10000, &p) == GHAL_ERR_UNSUPPORTED &&
              p == NULL);
        CHECK(ghal_io_in16(0x3da) == 0xffff &&
              ghal_io_in32(0xcfc) == 0xffffffffu);
    }
#endif
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
