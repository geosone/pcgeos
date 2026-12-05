/*
 * stdio_asm.c -- after stdio_asm.asm: the buffered streams of GEOS's
 * ANSI C library (stdio.h): fopen, fdopen, fclose, fdclose, fseek,
 * feof, ftell, fwrite, fread, fgets, fgetc, fflush and rename.
 *
 * As in the asm, a stream is a block holding a FILE header and a buffer
 * of BUF_SIZE bytes; the block's handle is what fopen and fdopen return
 * as the FILE pointer, and the block is the stream's semaphore
 * (MemPLock/MemUnlockV).  The streams of a geode are a list whose head
 * is in the geode's private data (ansic.h).  Not supported, as in the
 * asm: append and binary modes, the error indicator.
 *
 * Port32 (Port32/ABI.md): the FILE pointer is the stream's 32-bit handle
 * (the asm: an fptr with the handle in its low word, 0 in its high one);
 * the list links and the file handle in FILE are 32 bits; the list head
 * takes two words of private data.
 */
#include <geos.h>
#include <heap.h>
#include <file.h>
#include <geode.h>
#include <thread.h>
#include <ec.h>
#include <Ansi/stdio.h>
#include "ansic.h"
#include "ansicErrors.h"

/* FileMode */
#define FM_DIRTY	0x8000	/* buffer modified, not flushed */
#define FM_EXCL		0x4000	/* file is exclusive */
#define FM_DWRITE	0x2000	/* (not functioning) others may not write */
#define FM_DREAD	0x1000	/* (not functioning) others may not read */
#define FM_WRITE	0x0800	/* written since the last positioning */
#define FM_READ		0x0400	/* read since the last positioning */
#define FM_NBF		0x0200	/* (not functioning) no buffering */
#define FM_LBF		0x0100	/* (not used) line buffering */
#define FM_ERR		0x0080	/* (not used) the error indicator */
#define FM_EOF		0x0040	/* the end-of-file indicator */
#define FM_BIN		0x0020	/* (not functioning) binary stream */
#define FM_CREATE	0x0010	/* the file may be created on open */
#define FM_TRUNC	0x0008	/* (not functioning) truncated on open */
#define FM_OPENA	0x0004	/* (not functioning) writes append */
#define FM_OPENW	0x0002	/* open for writing */
#define FM_OPENR	0x0001	/* open for reading */

typedef struct {
    word	_mode;		/* FileMode */
    word	_bend;		/* offset of the first byte after the data */
    word	_next;		/* offset of the next byte to read or write */
    word	_pad;
    MemHandle	_nextHandle;	/* the next stream of the list */
    FileHandle	_fileHandle;	/* the stream's file */
} StreamHeader;

#define BUF_START	((word) sizeof(StreamHeader))
#define BUF_SIZE	4096
#define BUF_END		(BUF_SIZE + BUF_START)

#define STREAM_LIST	8	/* bytes from mallocOffset (streamOffset) */

#define StreamOf(f)	((MemHandle) (uintptr_t) (f))
#define DATA(s)		((byte *) (s))

/* ---------------------------------------------------------------------
 * Stream utilities
 * ------------------------------------------------------------------- */

static StreamHeader *StreamPLock(MemHandle sh)
{
    return MemPLock(sh);
}

#define StreamUnlockV(sh)	MemUnlockV(sh)

static MemHandle StreamGetHead(void)
{
    return AnsiCPrivReadHandle(0, STREAM_LIST);
}

static Boolean StreamSetHead(MemHandle sh)
{
    return AnsiCPrivWriteHandle(0, STREAM_LIST, sh);
}

/* Write the buffer to the file if it is dirty: TRUE on an error (the
 * asm: carry set) */
static Boolean StreamFlush(StreamHeader *s)
{
    if (!(s->_mode & FM_DIRTY))
	return FALSE;
    if (s->_mode & FM_OPENW) {
	word n = (word) (s->_bend - BUF_START);

	if (FileWrite(s->_fileHandle, DATA(s) + BUF_START, n, FALSE) != n ||
	    ThreadGetError())
	    return TRUE;
    }
    s->_next = s->_bend = BUF_START;
    s->_mode &= ~(FM_DIRTY | FM_WRITE);
    return FALSE;
}

/* Flush all streams of the current geode: TRUE if one failed */
static Boolean StreamFlushAll(void)
{
    MemHandle sh = StreamGetHead(), next;
    word errors = 0;

    while (sh) {
	StreamHeader *s = StreamPLock(sh);

	if (StreamFlush(s))
	    errors++;
	next = s->_nextHandle;
	StreamUnlockV(sh);
	sh = next;
    }
    return errors != 0;
}

/* Fill the buffer from the file, flushing it first: TRUE on an error */
static Boolean StreamFill(StreamHeader *s)
{
    word n;

    if (s->_mode & FM_EOF)
	return TRUE;
    if (StreamFlush(s))
	return TRUE;
    n = FileRead(s->_fileHandle, DATA(s) + BUF_START, BUF_SIZE, FALSE);
    if (ThreadGetError()) {
	if (ThreadGetError() == ERROR_ACCESS_DENIED)
	    return TRUE;
	s->_mode |= FM_EOF;		/* the end of the file */
    }
    s->_next = BUF_START;
    s->_bend = (word) (BUF_START + n);
    return FALSE;
}

/* A new stream on the file `fh' with the FileMode `mode', first in the
 * geode's list: 0 if there is no memory */
static MemHandle StreamAlloc(FileHandle fh, word mode)
{
    MemHandle sh = MemAlloc(BUF_END, HF_SWAPABLE, HAF_ZERO_INIT | HAF_LOCK);
    StreamHeader *s;

    if (!sh)
	return 0;
    s = MemDeref(sh);
    s->_next = s->_bend = BUF_START;
    s->_fileHandle = fh;
    s->_mode = mode;
    s->_nextHandle = StreamGetHead();
    (void) StreamSetHead(sh);
    MemUnlock(sh);
    return sh;
}

/* Flush the stream, take it from the list and free it: its file; *err
 * TRUE if the flush failed */
static FileHandle StreamFree(MemHandle sh, Boolean *err)
{
    StreamHeader *s = StreamPLock(sh);
    MemHandle next = s->_nextHandle, cur;
    FileHandle fh = s->_fileHandle;

    *err = StreamFlush(s);
    StreamUnlockV(sh);
    cur = StreamGetHead();
    if (cur == sh) {
	(void) StreamSetHead(next);
    } else {
	for (;;) {
	    MemHandle n;

	    EC_ERROR_IF(!cur, ERROR_ANSIC_STREAM_HANDLE_NOT_IN_LIST);
	    if (!cur)
		break;
	    s = StreamPLock(cur);
	    n = s->_nextHandle;
	    if (n == sh) {
		s->_nextHandle = next;
		StreamUnlockV(cur);
		break;
	    }
	    StreamUnlockV(cur);
	    cur = n;
	}
    }
    MemFree(sh);
    return fh;
}

/* Copy n bytes into the buffer, or write them to the file: TRUE on an
 * error */
static Boolean StreamWrite(StreamHeader *s, const byte *data, word n)
{
    word i;

    if (n >= BUF_END - s->_next) {
	/* more than fits: flush, then buffer it if it is small */
	if (StreamFlush(s))
	    return TRUE;
	if (n >= BUF_SIZE / 2)
	    return FileWrite(s->_fileHandle, data, n, FALSE) != n ||
		ThreadGetError() != 0;
    }
    s->_mode |= FM_DIRTY | FM_WRITE;
    for (i = 0; i < n; i++)
	DATA(s)[s->_next + i] = data[i];
    s->_next = (word) (s->_next + n);
    s->_bend = s->_next;
    return FALSE;
}

/* Read up to n bytes from the buffer and the file: the bytes read */
static word StreamRead(StreamHeader *s, byte *dest, word n)
{
    word got = 0;

    for (;;) {
	word have = (word) (s->_bend - s->_next), c = n < have ? n : have, i;

	for (i = 0; i < c; i++)
	    dest[got + i] = DATA(s)[s->_next + i];
	s->_next = (word) (s->_next + c);
	got = (word) (got + c);
	n = (word) (n - c);
	if (!n)
	    return got;
	if (n >= BUF_SIZE / 2) {
	    /* much more: straight from the file */
	    word r = FileRead(s->_fileHandle, dest + got, n, FALSE);
	    word e = ThreadGetError();

	    if (!e)
		return (word) (got + r);
	    if (e == ERROR_SHORT_READ_WRITE) {
		s->_mode |= FM_EOF;
		return (word) (got + r);
	    }
	    return got;
	}
	if (s->_mode & FM_EOF)
	    return got;
	if (StreamFill(s))
	    return 0;			/* as the asm: nothing read */
	if (s->_bend == s->_next)
	    return got;
    }
}

/* ---------------------------------------------------------------------
 * The mode string
 * ------------------------------------------------------------------- */

/* The FileAccessFlags (low byte) and FileCreateFlags (high byte) and the
 * FileMode of a mode string: FALSE if it is not supported */
static Boolean ParseModeString(const char *m, word *flags, word *mode)
{
    word f = 0, fm = 0;

    for (; *m; m++) {
	switch (*m) {
	case 'r':
	    EC_ERROR_IF(f & 0xff, ERROR_ANSIC_MAY_ONLY_HAVE_ONE_R_OR_W);
	    f |= FILE_ACCESS_R;
	    fm |= FM_OPENR;
	    break;
	case 'w':
	    EC_ERROR_IF(f & 0xff, ERROR_ANSIC_MAY_ONLY_HAVE_ONE_R_OR_W);
	    f |= FILE_CREATE_TRUNCATE | FILE_ACCESS_W;
	    fm |= FM_OPENW | FM_CREATE;
	    break;
	case 'a':
	    EC_ERROR(ERROR_ANSCI_APPEND_MODE_NOT_SUPPORTED);
	    return FALSE;
	case 'b':
	    EC_ERROR(ERROR_ANSCI_BINARY_MODE_NOT_SUPPORTED);
	    return FALSE;
	case '+':
	    EC_ERROR_IF(!(fm & (FM_OPENR | FM_OPENW)),
			ERROR_ANSCI_R_OR_W_MUST_PRECEDE_PLUS_SYMBOL);
	    f = (word) ((f & ~0x03) | FILE_ACCESS_RW);
	    fm |= FM_OPENW | FM_OPENR | FM_CREATE;
	    break;
	case 'E':
	    EC_ERROR_IF(f & 0x70, ERROR_ANSIC_MAY_ONLY_SET_ONE_DENY_MODE);
	    f |= FILE_DENY_RW;
	    fm |= FM_EXCL;
	    break;
	case 'N':
	    EC_ERROR_IF(f & 0x70, ERROR_ANSIC_MAY_ONLY_SET_ONE_DENY_MODE);
	    f |= FILE_DENY_NONE;
	    break;
	case 'R':
	    EC_ERROR_IF(f & 0x70, ERROR_ANSIC_MAY_ONLY_SET_ONE_DENY_MODE);
	    f |= FILE_DENY_R;
	    fm |= FM_DREAD;
	    break;
	case 'W':
	    EC_ERROR_IF(f & 0x70, ERROR_ANSIC_MAY_ONLY_SET_ONE_DENY_MODE);
	    f |= FILE_DENY_W;
	    fm |= FM_DWRITE;
	    break;
	case 'V':
	    f |= FCF_NATIVE;
	    break;
	default:
	    EC_ERROR(ERROR_ANSIC_ILLEGAL_MODE_CHARACTER);
	    break;		/* (the asm went on with garbage) */
	}
    }
    if (!(f & 0x70)) {			/* exclusive by default */
	f |= FILE_DENY_RW;
	fm |= FM_EXCL;
    }
    *flags = f;
    *mode = fm;
    return TRUE;
}

/* ---------------------------------------------------------------------
 * The C functions
 * ------------------------------------------------------------------- */

FILE *_pascal fopen(const char *filename, const char *modeStr)
{
    word flags, mode;
    FileHandle fh;

    /* (the asm: the access flags must not be 0; the deny mode is never) */
    if (!ParseModeString(modeStr, &flags, &mode) || !(flags & 0xff))
	return NULL;
    if (mode & FM_CREATE) {
	fh = FileCreate(filename, flags, FILE_ATTR_NORMAL);
	if (!fh && ThreadGetError() == ERROR_FILE_EXISTS)
	    fh = FileOpen(filename, (FileAccessFlags) flags);
    } else
	fh = FileOpen(filename, (FileAccessFlags) flags);
    if (!fh)
	return NULL;
    return (FILE *) (uintptr_t) StreamAlloc(fh, mode);
}

FILE *_pascal fdopen(FileHandle fileHan, const char *modeStr)
{
    word flags, mode;

    if (!ParseModeString(modeStr, &flags, &mode))
	return NULL;
    return (FILE *) (uintptr_t) StreamAlloc(fileHan, mode);
}

/* 0, or EOF if the flush or the close failed */
int _pascal fclose(FILE *stream)
{
    Boolean err;
    FileHandle fh = StreamFree(StreamOf(stream), &err);

    if (FileClose(fh, FALSE))
	err = TRUE;
    return err ? EOF : 0;
}

FileHandle _pascal fdclose(FILE *stream)
{
    Boolean err;

    return StreamFree(StreamOf(stream), &err);
}

/* 0, or -1 if the flush failed */
int _pascal fseek(FILE *stream, dword bOffset, word mode)
{
    MemHandle sh = StreamOf(stream);
    StreamHeader *s = StreamPLock(sh);
    int r = -1;

    if (!StreamFlush(s)) {
	/* relative while reading: from where the reader is */
	if (mode == FILE_POS_RELATIVE && (s->_mode & FM_READ))
	    bOffset -= (dword) (s->_bend - s->_next);
	(void) FilePos(s->_fileHandle, bOffset, (FilePosMode) mode);
	s->_next = s->_bend = BUF_START;
	s->_mode &= ~(FM_READ | FM_WRITE | FM_EOF);
	r = 0;
    }
    StreamUnlockV(sh);
    return r;
}

int _pascal feof(FILE *stream)
{
    MemHandle sh = StreamOf(stream);
    StreamHeader *s = StreamPLock(sh);
    int r = (s->_mode & FM_EOF) && s->_next >= s->_bend;

    StreamUnlockV(sh);
    return r;
}

dword _pascal ftell(FILE *stream)
{
    MemHandle sh = StreamOf(stream);
    StreamHeader *s = StreamPLock(sh);
    dword pos = FilePos(s->_fileHandle, 0, FILE_POS_RELATIVE);

    if (s->_mode & FM_READ)
	pos -= (dword) (s->_bend - s->_next);	/* read ahead */
    else if (s->_mode & FM_WRITE)
	pos += (dword) (s->_next - BUF_START);	/* not written yet */
    StreamUnlockV(sh);
    return pos;
}

/* the items written, or 0 on an error */
word _pascal fwrite(const void *buffer, word itSize, word nItems,
		    FILE *stream)
{
    MemHandle sh = StreamOf(stream);
    StreamHeader *s = StreamPLock(sh);
    dword n = (dword) itSize * nItems;
    word r = 0;

    EC_ERROR_IF(n > 0xffff, ERROR_ANSIC_CANT_WRITE_MORE_THAN_64K_BYTES_AT_ONCE);
    if ((s->_mode & FM_OPENW) &&
	(!(s->_mode & FM_READ) || (s->_mode & FM_EOF)) &&
	!StreamWrite(s, buffer, (word) n))
	r = nItems;
    StreamUnlockV(sh);
    return r;
}

/* the items read (0 for an item size of 0) */
word _pascal fread(void *buffer, word itSize, word nItems, FILE *stream)
{
    MemHandle sh = StreamOf(stream);
    StreamHeader *s = StreamPLock(sh);
    dword n = (dword) itSize * nItems;
    word got = 0;

    EC_ERROR_IF(n > 0xffff, ERROR_ANSIC_CANT_READ_MORE_THAN_64K_BYTES_AT_ONCE);
    if ((s->_mode & FM_OPENR) && !(s->_mode & FM_WRITE)) {
	s->_mode |= FM_READ;
	got = StreamRead(s, buffer, (word) n);
    }
    StreamUnlockV(sh);
    return itSize ? (word) (got / itSize) : 0;
}

/* a byte as an int, EOF at the end or on an error */
int _pascal fgetc(FILE *stream)
{
    MemHandle sh = StreamOf(stream);
    StreamHeader *s = StreamPLock(sh);
    int c = EOF;

    if (s->_mode & FM_OPENR) {
	s->_mode |= FM_READ;
	if (s->_next != s->_bend ||
	    (!StreamFill(s) && s->_next != s->_bend))
	    c = DATA(s)[s->_next++];
    }
    StreamUnlockV(sh);
    return c;
}

/* A line up to and with its newline, at most buflength - 1 bytes, then a
 * null.  As the asm, an EOF is stored as the byte 0xff before the null
 * (the asm stored the low byte of what fgetc returned). */
char *_pascal fgets(char *buffer, int buflength, FILE *stream)
{
    word n = (word) buflength;
    char *d = buffer;

    EC_ERROR_IF(n == 0, ERROR_BUFFER_SIZE_ZERO);
    if (!n)
	return NULL;
    while (--n) {
	int c = fgetc(stream);

	*d++ = (char) c;
	if (c == '\n' || c == EOF)
	    break;
    }
    *d = 0;
    return buffer;
}

/* 0, or EOF on an error; NULL flushes all streams of the geode */
int _pascal fflush(FILE *stream)
{
    MemHandle sh = StreamOf(stream);
    Boolean err;

    if (!sh) {
	err = StreamFlushAll();
    } else {
	err = StreamFlush(StreamPLock(sh));
	StreamUnlockV(sh);
    }
    return err ? EOF : 0;
}

/* 0, or the error */
int _pascal rename(const char *oldName, const char *newName)
{
    return FileRename(oldName, newName);
}
