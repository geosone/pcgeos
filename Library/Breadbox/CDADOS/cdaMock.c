/*
 * cdaMock.c -- a file-backed mock CD drive behind the CD audio driver
 * (cdados.h describes the file).  It answers the device requests the
 * library sends through MSCDEX: IOCTL input and output, play, stop,
 * resume, seek, open and close.  The head moves with the host clock while
 * the disk plays (times "speed" faster), the Q channel and the audio
 * status follow it, a disk that has played to its end stops.  No real
 * drive or block device is touched, the disk is a text file.
 */
#include "cdados.h"
#include "ghal.h"
#include "system.h"

#include <string.h>

#define MAX_TRACKS	99
#define SECTORS_SEC	75
#define LEADIN		150		/* Red Book: 0:02:00 before sector 0 */

/* a driver has the kernel's few C functions only (memcpy, memset): the
 * text of the disk file is read by hand */
static Boolean Is(const char *line, const char *word)
{
    while (*word)
	if (*line++ != *word++)
	    return FALSE;
    return TRUE;
}

static int Number(const char *s)
{
    int n = 0;

    while (*s >= '0' && *s <= '9')
	n = n * 10 + *s++ - '0';
    return n;
}

typedef struct {
    byte	audio;
    dword	start;			/* absolute sector */
    dword	length;
} MockTrack;

static struct {
    char	path[260];
    byte	letter;			/* 'D' .. */
    int		speed;
    int		numTracks;
    MockTrack	tracks[MAX_TRACKS];
    byte	upc[7];
    int		hasUpc;
    /* the drive */
    int		present, doorOpen, locked;
    int		state;			/* 0 stopped, 1 playing, 2 paused */
    dword	pos;			/* the head, at timeBase when playing */
    dword	playStart, playEnd;
    uint64_t	timeBase;
    byte	chan[8];
    int		wanted;
} m;

/* ---------------------------------------------------------- the disk file */

static Boolean LoadDisk(void)
{
    char text[2048], *line, *next;
    ghal_file *f;
    size_t n = 0;
    dword at = 0;

    if (ghal_fs_open(m.path, GHAL_FS_READ, &f) != GHAL_OK)
	return FALSE;
    if (ghal_fs_read(f, text, sizeof(text) - 1, &n) != GHAL_OK)
	n = 0;
    ghal_fs_close(f);
    text[n] = 0;
    m.numTracks = 0;
    m.hasUpc = 0;
    m.speed = 1;
    m.letter = 'D';
    for (line = text; line && *line; line = next) {
	char *arg;

	for (next = line; *next && *next != '\n'; next++)
	    ;
	if (*next)
	    *next++ = 0;
	else
	    next = NULL;
	while (*line == ' ' || *line == '\t')
	    line++;
	if (!*line || *line == '#' || *line == '\r')
	    continue;
	arg = line;
	while (*arg && *arg != ' ' && *arg != '\t')
	    arg++;
	while (*arg == ' ' || *arg == '\t')
	    *arg++ = 0;
	if (Is(line, "drive")) {
	    if (*arg >= 'a' && *arg <= 'z')
		*arg -= 'a' - 'A';
	    if (*arg >= 'A' && *arg <= 'Z')
		m.letter = (byte) *arg;
	} else if (Is(line, "speed")) {
	    int s = Number(arg);

	    m.speed = s < 1 ? 1 : s;
	} else if (Is(line, "upc")) {
	    int i;

	    memset(m.upc, 0, sizeof(m.upc));
	    for (i = 0; i < 14 && arg[i] >= '0' && arg[i] <= '9'; i++)
		m.upc[i / 2] |= (byte) ((arg[i] - '0') << (i % 2 ? 0 : 4));
	    m.hasUpc = i == 14;
	} else if (Is(line, "audio") || Is(line, "data")) {
	    int secs = Number(arg);
	    MockTrack *t;

	    if (m.numTracks >= MAX_TRACKS || secs < 1)
		continue;
	    t = &m.tracks[m.numTracks++];
	    t->audio = line[0] == 'a';
	    t->start = at;
	    t->length = (dword) secs * SECTORS_SEC;
	    at += t->length;
	}
    }
    return m.numTracks > 0;
}

Boolean CDAMockWanted(void)
{
    char path[sizeof(m.path)];
    int i;

    memset(&m, 0, sizeof(m));
    if (SysGetDosEnvironment("GEOS_CDAUDIO_MOCK", path, sizeof(path)))
	return FALSE;
    memcpy(m.path, path, sizeof(m.path));
    if (!LoadDisk()) {
	memset(&m, 0, sizeof(m));
	return FALSE;
    }
    m.present = 1;
    m.wanted = 1;
    memset(m.chan, 0, sizeof(m.chan));
    for (i = 0; i < 4; i++) {
	m.chan[i * 2] = (byte) i;
	m.chan[i * 2 + 1] = 255;
    }
    return TRUE;
}

/* --------------------------------------------------------------- the head */

static dword DiskEnd(void)
{
    return m.numTracks ? m.tracks[m.numTracks - 1].start +
			 m.tracks[m.numTracks - 1].length : 0;
}

static dword RedBook(dword abs)
{
    dword n = abs + LEADIN;

    return (n % SECTORS_SEC) | ((n / SECTORS_SEC % 60) << 8) |
	   ((n / (SECTORS_SEC * 60)) << 16);
}

static dword Absolute(dword rb)
{
    return (rb >> 16 & 0xff) * (dword) (SECTORS_SEC * 60) +
	   (rb >> 8 & 0xff) * (dword) SECTORS_SEC + (rb & 0xff) - LEADIN;
}

/* the head now: a playing disk moves with the clock */
static void Update(void)
{
    uint64_t now, ds;

    if (m.state != 1)
	return;
    now = ghal_time_monotonic_ns();
    ds = (now - m.timeBase) * (uint64_t) SECTORS_SEC * (uint64_t) m.speed /
	 1000000000ULL;
    if (m.pos + ds >= m.playEnd) {
	m.pos = m.playEnd;
	m.state = 0;
    } else {
	m.pos += (dword) ds;
	/* keep the remainder of the clock */
	m.timeBase += ds * 1000000000ULL / ((uint64_t) SECTORS_SEC *
					    (uint64_t) m.speed);
    }
}

static int TrackOf(dword pos)
{
    int t;

    for (t = m.numTracks; t > 1; t--)
	if (pos >= m.tracks[t - 1].start)
	    break;
    return t;
}

/* ------------------------------------------------------------- requests */

static void Wr16(byte *p, dword v) { p[0] = (byte) v; p[1] = (byte) (v >> 8); }
static void Wr32(byte *p, dword v) { Wr16(p, v); Wr16(p + 2, v >> 16); }
static word BCD(int v) { return (word) (((v / 10) << 4) | (v % 10)); }

/* the control block of IOCTL input: the status word to give back */
static word IoctlIn(byte *c, word size)
{
    word st = CDA_ST_DONE;
    int t;
    dword rel, abs;

    if (size < 1)
	return CDA_ST_ERROR | 3;
    switch (c[0]) {
    case 0:				/* the address of the device header */
	Wr32(c + 1, 0);
	break;
    case 1:				/* the head location */
	Wr32(c + 2, c[1] == 1 ? RedBook(m.pos) : m.pos);
	break;
    case 4:				/* the audio channels */
	memcpy(c + 1, m.chan, 8);
	break;
    case 6: {				/* the device status */
	dword p = 0x0200 | 0x0010 | 0x0100;	/* Red Book, audio, volume */

	if (m.doorOpen)
	    p |= 1;
	if (!m.locked)
	    p |= 2;
	if (!m.present)
	    p |= 0x0800;
	Wr32(c + 1, p);
	break;
    }
    case 7:				/* the sector size */
	Wr16(c + 2, 2048);
	break;
    case 8:				/* the volume size */
	Wr32(c + 1, DiskEnd());
	break;
    case 9:
	c[1] = 1;			/* not changed */
	break;
    case 10:				/* the disk: tracks, lead-out */
	if (!m.present)
	    return CDA_ST_ERROR | 2;
	c[1] = 1;
	c[2] = (byte) m.numTracks;
	Wr32(c + 3, RedBook(DiskEnd()));
	break;
    case 11:				/* a track */
	t = c[1];
	if (!m.present || t < 1 || t > m.numTracks)
	    return CDA_ST_ERROR | 7;
	Wr32(c + 2, RedBook(m.tracks[t - 1].start));
	c[6] = m.tracks[t - 1].audio ? 0x00 : 0x40;
	break;
    case 12:				/* the Q channel */
	if (!m.present)
	    return CDA_ST_ERROR | 2;
	abs = m.pos;
	t = TrackOf(abs);
	rel = abs - m.tracks[t - 1].start;
	c[1] = m.tracks[t - 1].audio ? 0x10 : 0x40;
	c[2] = (byte) BCD(t);
	c[3] = 1;
	c[4] = (byte) (rel / (SECTORS_SEC * 60));
	c[5] = (byte) (rel / SECTORS_SEC % 60);
	c[6] = (byte) (rel % SECTORS_SEC);
	c[7] = 0;
	c[8] = (byte) (RedBook(abs) >> 16);
	c[9] = (byte) (RedBook(abs) >> 8);
	c[10] = (byte) RedBook(abs);
	break;
    case 14:				/* the UPC code */
	memset(c + 1, 0, 10);
	if (m.hasUpc) {
	    c[1] = 0x02;
	    memcpy(c + 2, m.upc, 7);
	}
	break;
    case 15:				/* the audio status */
	Wr16(c + 1, m.state == 2 ? 1 : 0);
	Wr32(c + 3, RedBook(m.playStart));
	Wr32(c + 7, RedBook(m.playEnd));
	break;
    default:
	return CDA_ST_ERROR | 3;
    }
    if (m.state == 1 && (c[0] == 1 || c[0] == 12 || c[0] == 15))
	st |= CDA_ST_BUSY;
    return st;
}

static word IoctlOut(byte *c, word size)
{
    if (size < 1)
	return CDA_ST_ERROR | 3;
    switch (c[0]) {
    case 0:				/* eject */
	m.present = 0;
	m.doorOpen = 1;
	m.state = 0;
	m.pos = 0;
	break;
    case 1:
	m.locked = size > 1 ? c[1] : 0;
	break;
    case 2:				/* reset */
	m.state = 0;
	break;
    case 3:				/* the audio channels */
	if (size > 8)
	    memcpy(m.chan, c + 1, 8);
	break;
    case 5:				/* close the tray: the disk (as the
					   file has it now) is in */
	if (LoadDisk()) {
	    m.present = 1;
	    m.state = 0;
	    m.pos = 0;
	    m.playStart = m.playEnd = 0;
	}
	m.doorOpen = 0;
	break;
    default:
	return CDA_ST_ERROR | 3;
    }
    return CDA_ST_DONE;
}

static void MockCall(byte letter, CDARequest *rq, void *data, word size)
{
    word st = CDA_ST_DONE;
    dword start, count;

    if (letter != m.letter - 'A') {
	rq->status = CDA_ST_ERROR | 1;
	return;
    }
    ghal_crit_enter();
    Update();
    switch (rq->function) {
    case CDA_RQ_IOCTL_INPUT:
	st = IoctlIn(data, size);
	break;
    case CDA_RQ_IOCTL_OUTPUT:
	st = IoctlOut(data, size);
	break;
    case CDA_RQ_INIT: case 7: case 11:
    case CDA_RQ_OPEN: case CDA_RQ_CLOSE:
	break;
    case CDA_RQ_SEEK:
	m.pos = rq->mode == 1 ? Absolute(rq->values.seek.position)
			      : rq->values.seek.position;
	m.state = 0;
	break;
    case CDA_RQ_PLAY:
	if (!m.present) {
	    st = CDA_ST_ERROR | 2;
	    break;
	}
	start = rq->values.play.start;
	count = rq->values.play.number;
	if (rq->mode == 1)
	    start = Absolute(start);
	if (start >= DiskEnd()) {
	    st = CDA_ST_ERROR | 8;		/* sector not found */
	    break;
	}
	m.playStart = start;
	m.playEnd = start + count;
	if (m.playEnd > DiskEnd())
	    m.playEnd = DiskEnd();
	m.pos = start;
	m.timeBase = ghal_time_monotonic_ns();
	m.state = 1;
	break;
    case CDA_RQ_STOP:			/* a stop of a playing disk pauses,
					   one of a paused disk stops */
	m.state = m.state == 1 ? 2 : 0;
	break;
    case CDA_RQ_RESUME:
	if (m.state == 2) {
	    m.timeBase = ghal_time_monotonic_ns();
	    m.state = 1;
	}
	break;
    default:
	st = CDA_ST_ERROR | 3;
    }
    if (m.state == 1 && rq->function != CDA_RQ_IOCTL_INPUT)
	st |= CDA_ST_BUSY;
    ghal_crit_leave();
    rq->status = st;
}

/* ------------------------------------------------------------- the backend */

static byte MockNumDrives(void) { return m.wanted ? 1 : 0; }
static word MockVersion(void) { return 0x0206; }
static void MockLetters(byte *buf)
{
    memset(buf, 0, CDA_MAX_DRIVES + 1);
    buf[0] = (byte) (m.letter - 'A');
}

const CDABackend cdaMockBackend = {
    MockNumDrives, MockVersion, MockLetters, MockCall
};
