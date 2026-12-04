/*
 * compressIO.c -- after compressIO.asm: ReadData and WriteData, the
 * routines through which implode and explode (the PKWARE Data
 * Compression Library, implode.c and explode.c) read their input and
 * write their output, from and to a buffer or a file (the CompLibFlags
 * of the call).
 */
#include "compressConstant.h"
#include "compressVariable.h"
#include <string.h>

/*
 * ReadData: up to *size bytes into buf; the number read (0: the end, or
 * a file error other than a short read)
 */
unsigned int ReadData(char *buf, unsigned int *size, void *param)
{
    CompressState *s = param;
    unsigned int n = *size;

    if (s->CS_flags & CLF_SOURCE_IS_BUFFER) {
	if (!s->CS_bytesTotal)
	    return 0;
	if (n > s->CS_bytesTotal)
	    n = s->CS_bytesTotal;
	s->CS_bytesTotal = (word) (s->CS_bytesTotal - n);
	memcpy(buf, s->CS_sourceBuffer, n);
	s->CS_sourceBuffer += n;
	return n;
    }
    if (n > 0xffff)
	n = 0xffff;
    n = FileRead(s->CS_sourceFile, buf, (word) n, FALSE);
    if (ThreadGetError() && ThreadGetError() != ERROR_SHORT_READ_WRITE)
	n = 0;		/* some other error: PKWARE is told it is done */
    return n;
}

/* WriteData: *size bytes of buf out (a file error is not reported: the
 * count of bytes written goes on) */
void WriteData(char *buf, unsigned int *size, void *param)
{
    CompressState *s = param;
    unsigned int n = *size;

    s->CS_bytesWritten = (word) (s->CS_bytesWritten + n);
    if (s->CS_flags & CLF_DEST_IS_BUFFER) {
	memcpy(s->CS_destBuffer, buf, n);
	s->CS_destBuffer += n;
	return;
    }
    (void) FileWrite(s->CS_destFile, buf, (word) n, FALSE);
}
