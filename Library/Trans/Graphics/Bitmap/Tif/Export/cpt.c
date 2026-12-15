/*
 * cpt.c -- after cpt.asm: the two bit scanners of the CCITT T4
 * compression (ExportC/cpt4.c), which look in a bit buffer, the most
 * significant bit of a byte first, for the next bit that is clear or set.
 * (The asm's _rPutBits is commented out there.)
 */
#include <geos.h>

/*
 *	int	_NextWhite( src, startpos, totalbits )
 *
 *	char	*src		; bit buffer
 *	int	startpos	; start bit position
 *	int	totalbits	; number of bits in the src
 *
 *	return bit position of the first white (clear) bit from startpos on,
 *	or totalbits
 */
int
_NextWhite(const char *src, int startpos, int totalbits)
{
    const byte *p = (const byte *) src;
    int pos = startpos;

    while (pos < totalbits && (p[pos >> 3] & (0x80 >> (pos & 7))))
	pos++;
    return pos;
}

/*
 *	int	_NextBlack( LPSTR src, startpos, totalbits )
 *
 *	return bit position of the first black (set) bit from startpos on,
 *	or totalbits
 */
int
_NextBlack(const char *src, int startpos, int totalbits)
{
    const byte *p = (const byte *) src;
    int pos = startpos;

    while (pos < totalbits && !(p[pos >> 3] & (0x80 >> (pos & 7))))
	pos++;
    return pos;
}
