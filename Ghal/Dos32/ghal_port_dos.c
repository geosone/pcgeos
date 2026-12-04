/*
 * ghal_port_dos.c -- the ports of the dos32 host: ghal_io reaches the
 * PC's I/O ports and the BIOS data area, so the serial and parallel
 * drivers program the UARTs and printer ports themselves, as in DOS16
 * ("DOS stays DOS").  ghal_serial and ghal_parallel, the host ports of
 * the other hosts, are not here (GHAL-Concept.md section 5).
 */
#include "ghal.h"

#ifdef __DJGPP__
#include <go32.h>
#include <pc.h>
#include <sys/farptr.h>
#else
#include <conio.h>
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
