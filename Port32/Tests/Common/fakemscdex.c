/*
 * fakemscdex.c -- a stand-in for MSCDEX and a CD-ROM drive (see
 * fakemscdex.h).  The requests it knows are those of the CD-ROM library
 * (Library/CDRom): the INT 2Fh calls, the request header's commands and
 * the control blocks of IOCTL input and output.
 */
#include "fakemscdex.h"
#include "ghal.h"

#include <string.h>

FakeCd fakeCd;

#ifdef __DJGPP__

static uint16_t cbSeg, cbOff, stubSeg;
static ghal_dos_mem stub;
static uint32_t oldVec;
static int installed;

/* Red Book: minutes, seconds, frames of an absolute sector (+150) */
static uint32_t RedBook(uint32_t abs)
{
    uint32_t n = abs + 150;

    return (n % 75) | ((n / 75 % 60) << 8) | ((n / 4500) << 16);
}

static uint32_t Absolute(uint32_t rb)
{
    return (rb >> 16 & 0xff) * 4500UL + (rb >> 8 & 0xff) * 75UL +
	   (rb & 0xff) - 150UL;
}

uint32_t FakeCdTrackStart(int track)
{
    return (uint32_t) (track - 1) * FAKECD_TRACK_SECTORS;
}

static int TrackOf(uint32_t pos)
{
    int t = (int) (pos / FAKECD_TRACK_SECTORS) + 1;

    return t > FAKECD_TRACKS ? FAKECD_TRACKS : t;
}

void FakeCdAdvance(uint32_t sectors)
{
    if (fakeCd.state != 1)
	return;
    fakeCd.pos += sectors;
    if (fakeCd.pos >= fakeCd.playEnd) {
	fakeCd.pos = fakeCd.playEnd;
	fakeCd.state = 0;
    }
}

static uint8_t *Far(uint32_t seg, uint32_t off)
{
    return ghal_dos_ptr(seg * 16 + off);
}

static uint16_t Rd16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t Rd32(const uint8_t *p) { return Rd16(p) | (uint32_t) Rd16(p + 2) << 16; }
static void Wr16(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
static void Wr32(uint8_t *p, uint32_t v) { Wr16(p, v); Wr16(p + 2, v >> 16); }

#define ST_DONE		0x0100
#define ST_BUSY		0x0200
#define ST_ERROR	0x8000

/* the control block of IOCTL input; the status word to give back */
static uint16_t IoctlIn(uint8_t *c)
{
    uint16_t st = ST_DONE;
    int t;
    uint32_t rel, abs;

    switch (c[0]) {
    case 0:				/* the address of the device header */
	Wr32(c + 1, 0);
	break;
    case 1:				/* the head location */
	Wr32(c + 2, c[1] == 1 ? RedBook(fakeCd.pos) : fakeCd.pos);
	if (fakeCd.state == 1)
	    st |= ST_BUSY;
	break;
    case 4:				/* the audio channels */
	memcpy(c + 1, fakeCd.chan, 8);
	break;
    case 6: {				/* the device status */
	uint32_t p = 0x0200 | 0x0010;	/* Red Book, audio */

	if (fakeCd.doorOpen)
	    p |= 1;
	if (!fakeCd.locked)
	    p |= 2;
	if (!fakeCd.present)
	    p |= 0x0800;
	Wr32(c + 1, p);
	break;
    }
    case 7:				/* the sector size */
	Wr16(c + 2, 2048);
	break;
    case 8:				/* the volume size */
	Wr32(c + 1, FAKECD_TRACKS * FAKECD_TRACK_SECTORS);
	break;
    case 9:
	c[1] = 1;			/* not changed */
	break;
    case 10:				/* the disk: tracks, lead-out */
	if (!fakeCd.present)
	    return ST_ERROR | 2;
	c[1] = 1;
	c[2] = fakeCd.audio ? FAKECD_TRACKS : 1;
	Wr32(c + 3, RedBook((fakeCd.audio ? FAKECD_TRACKS : 1) *
			    FAKECD_TRACK_SECTORS));
	break;
    case 11:				/* a track */
	t = c[1];
	if (!fakeCd.present || t < 1 || t > (fakeCd.audio ? FAKECD_TRACKS : 1))
	    return ST_ERROR | 7;
	Wr32(c + 2, RedBook(FakeCdTrackStart(t)));
	c[6] = fakeCd.audio ? 0x00 : 0x40;
	break;
    case 12:				/* the Q channel */
	if (fakeCd.qErrors)
	    return ST_ERROR | 3;
	abs = fakeCd.pos;
	t = TrackOf(abs);
	rel = abs - FakeCdTrackStart(t);
	c[1] = 0x10;
	c[2] = (uint8_t) (((t / 10) << 4) | (t % 10));	/* BCD */
	c[3] = 1;
	c[4] = (uint8_t) (rel / 4500);
	c[5] = (uint8_t) (rel / 75 % 60);
	c[6] = (uint8_t) (rel % 75);
	c[7] = 0;
	c[8] = (uint8_t) (RedBook(abs) >> 16);
	c[9] = (uint8_t) (RedBook(abs) >> 8);
	c[10] = (uint8_t) RedBook(abs);
	if (fakeCd.state == 1)
	    st |= ST_BUSY;
	break;
    case 14:				/* the UPC code: none */
	memset(c + 1, 0, 10);
	break;
    case 15:				/* the audio status */
	if (fakeCd.state == 1)
	    st |= ST_BUSY;			/* playing, as MSCDEX reports it */
	Wr16(c + 1, fakeCd.state == 2 ? 1 : 0);
	Wr32(c + 3, RedBook(fakeCd.playStart));
	Wr32(c + 7, RedBook(fakeCd.playEnd));
	break;
    default:
	return ST_ERROR | 3;
    }
    return st;
}

static uint16_t IoctlOut(uint8_t *c)
{
    switch (c[0]) {
    case 0:				/* eject */
	fakeCd.ejects++;
	fakeCd.present = 0;
	fakeCd.doorOpen = 1;
	fakeCd.state = 0;
	break;
    case 1:
	fakeCd.locked = c[1];
	break;
    case 2:
	fakeCd.resets++;
	fakeCd.state = 0;
	break;
    case 3:				/* the audio channels */
	memcpy(fakeCd.chan, c + 1, 8);
	break;
    case 5:				/* close the tray: the disk is back */
	fakeCd.closeTrays++;
	fakeCd.present = 1;
	fakeCd.doorOpen = 0;
	break;
    default:
	return ST_ERROR | 3;
    }
    return ST_DONE;
}

/* a request at ES:BX */
static void Request(uint8_t *rq)
{
    uint16_t st = ST_DONE;
    uint8_t *data;
    uint32_t n, i, s;

    switch (rq[2]) {
    case 3:				/* IOCTL input */
	st = IoctlIn(Far(Rd16(rq + 16), Rd16(rq + 14)));
	break;
    case 12:				/* IOCTL output */
	st = IoctlOut(Far(Rd16(rq + 16), Rd16(rq + 14)));
	break;
    case 0: case 7: case 11: case 13: case 14:
	break;
    case 128:				/* read long */
	data = Far(Rd16(rq + 16), Rd16(rq + 14));
	n = Rd16(rq + 18);
	s = Rd32(rq + 20);
	for (i = 0; i < n * 2048; i++)
	    data[i] = (uint8_t) (s + i / 2048 + i);
	break;
    case 131:				/* seek */
	fakeCd.seeks++;
	fakeCd.pos = rq[13] == 1 ? Absolute(Rd32(rq + 20)) : Rd32(rq + 20);
	break;
    case 132:				/* play audio */
	fakeCd.plays++;
	fakeCd.lastMode = rq[13];
	fakeCd.lastStart = Rd32(rq + 14);
	fakeCd.lastCount = Rd32(rq + 18);
	fakeCd.playStart = rq[13] == 1 ? Absolute(fakeCd.lastStart)
				       : fakeCd.lastStart;
	fakeCd.playEnd = fakeCd.playStart + fakeCd.lastCount;
	fakeCd.pos = fakeCd.playStart;
	fakeCd.state = 1;
	break;
    case 133:				/* stop: a stop of a playing disk
					   pauses, one of a paused stops */
	fakeCd.stops++;
	fakeCd.state = fakeCd.state == 1 ? 2 : 0;
	break;
    case 136:				/* resume */
	fakeCd.resumes++;
	if (fakeCd.state == 2)
	    fakeCd.state = 1;
	break;
    default:
	st = ST_ERROR | 3;
    }
    rq[3] = (uint8_t) st;
    rq[4] = (uint8_t) (st >> 8);
}

static void Callback(ghal_dos_regs *r, void *ctx)
{
    uint16_t ax = (uint16_t) r->eax, cx = (uint16_t) r->ecx;
    uint8_t *buf = Far(r->es, (uint16_t) r->ebx);
    uint32_t i, n;

    (void) ctx;
    fakeCd.calls++;
    r->flags &= ~1u;
    switch (ax) {
    case 0x1500:			/* the drives */
	r->ebx = 1;
	r->ecx = FAKECD_DRIVE;
	break;
    case 0x1501:			/* the drive list */
	memset(buf, 0, 5);
	break;
    case 0x1502: case 0x1503: case 0x1504:	/* the file names */
	if (cx != FAKECD_DRIVE)
	    goto invalid;
	memset(buf, 0, 38);
	strcpy((char *) buf, ax == 0x1502 ? "COPYRIGHT.TXT" :
			     ax == 0x1503 ? "ABSTRACT.TXT" : "BIBLIO.TXT");
	break;
    case 0x1505:			/* the volume descriptors */
	if (cx != FAKECD_DRIVE)
	    goto invalid;
	memset(buf, 0, 2048);
	if ((uint16_t) r->edx == 0) {
	    buf[0] = 1;
	    memcpy(buf + 1, "CD001", 5);
	    r->eax = 1;
	} else {
	    buf[0] = 0xff;
	    r->eax = 0xff;
	}
	break;
    case 0x1508:			/* absolute read: the sectors */
	if (cx != FAKECD_DRIVE)
	    goto invalid;
	n = (uint16_t) r->edx;
	for (i = 0; i < n * 2048; i++)
	    buf[i] = (uint8_t) (((uint32_t) (uint16_t) r->esi << 16 |
				 (uint16_t) r->edi) + i / 2048 + i);
	break;
    case 0x1509:			/* absolute write: reserved */
	goto invalid;
    case 0x150b:			/* a drive of MSCDEX? */
	r->eax = cx == FAKECD_DRIVE ? 1 : 0;
	r->ebx = 0xadad;
	break;
    case 0x150c:			/* the version */
	r->ebx = 0x0206;
	break;
    case 0x150d:			/* the drive letters */
	buf[0] = FAKECD_DRIVE;
	break;
    case 0x150f:			/* a directory entry: its length */
	memset(buf, 0, 285);
	buf[0] = 34;
	break;
    case 0x1510:			/* a request */
	if (cx != FAKECD_DRIVE)
	    goto invalid;
	Request(buf);
	break;
    default:
    invalid:
	r->eax = 1;			/* invalid function */
	r->flags |= 1u;
    }
}

int FakeMscdexStart(void)
{
    /* cmp ah,15h; jne chain; call far callback; retf 2; chain: jmp far old
     * (the carry of the handler's answer stays: retf 2 drops the saved
     * flags) */
    uint8_t code[] = {
	0x80, 0xfc, 0x15,
	0x75, 0x08,
	0x9a, 0, 0, 0, 0,
	0xca, 0x02, 0x00,
	0xea, 0, 0, 0, 0
    };
    uint16_t *vec;

    if (installed)
	return 1;
    memset(&fakeCd, 0, sizeof(fakeCd));
    fakeCd.present = 1;
    fakeCd.audio = 1;
    if (ghal_dos_callback_alloc(Callback, NULL, &cbSeg, &cbOff) != GHAL_OK)
	return 0;
    if (ghal_dos_mem_alloc(32, 0, &stub) != GHAL_OK) {
	ghal_dos_callback_free(cbSeg, cbOff);
	return 0;
    }
    vec = ghal_dos_ptr(0x2f * 4);
    ghal_crit_enter();
    oldVec = vec[0] | (uint32_t) vec[1] << 16;
    code[6] = cbOff & 0xff;
    code[7] = cbOff >> 8;
    code[8] = cbSeg & 0xff;
    code[9] = cbSeg >> 8;
    code[14] = vec[0] & 0xff;
    code[15] = vec[0] >> 8;
    code[16] = vec[1] & 0xff;
    code[17] = vec[1] >> 8;
    memcpy(stub.ptr, code, sizeof(code));
    stubSeg = stub.segment;
    vec[0] = 0;
    vec[1] = stubSeg;
    ghal_crit_leave();
    installed = 1;
    return 1;
}

void FakeMscdexStop(void)
{
    uint16_t *vec;

    if (!installed)
	return;
    vec = ghal_dos_ptr(0x2f * 4);
    ghal_crit_enter();
    vec[0] = oldVec & 0xffff;
    vec[1] = oldVec >> 16;
    ghal_crit_leave();
    ghal_dos_mem_free(&stub);
    ghal_dos_callback_free(cbSeg, cbOff);
    installed = 0;
}

#else /* no real-mode callbacks */

uint32_t FakeCdTrackStart(int track)
{
    return (uint32_t) (track - 1) * FAKECD_TRACK_SECTORS;
}

void FakeCdAdvance(uint32_t sectors)
{
    (void) sectors;
}

int FakeMscdexStart(void)
{
    return 0;
}

void FakeMscdexStop(void)
{
}

#endif
