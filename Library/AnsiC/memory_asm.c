/*
 * memory_asm.c -- after memory_asm.asm: memchr, memcmp, memcpy, memmove,
 * memset and memccpy of GEOS's ANSI C library (string.h), and the
 * entries for the old buggy versions (MEMCHR_OLD..., the asm fell
 * through to the new ones; ansic32.gp exports the same routines under
 * those names).
 *
 * This is GEOS's own C library: the loops are written out, nothing is
 * passed on to the host's C library (CMakeLists.txt keeps the compiler
 * from turning them into calls of memcpy and memset).
 *
 * Port32 (Port32/ABI.md): counts are size_t, as string.h declares them
 * (memccpy's stays a word, geoMisc.h); memcmp returns the difference of
 * the two bytes as unsigned chars (the asm subtracted them in 8 bits, so
 * a difference above 127 changed its sign).
 */
#include <geos.h>
#include <Ansi/string.h>
#include <geoMisc.h>

void *_pascal memchr(const void *source, int value, size_t count)
{
    const byte *s = source;

    for (; count; count--, s++)
	if (*s == (byte) value)
	    return (void *) s;
    return NULL;
}

int _pascal memcmp(const void *strOne, const void *strTwo, size_t count)
{
    const byte *a = strOne, *b = strTwo;

    for (; count; count--, a++, b++)
	if (*a != *b)
	    return (int) *a - (int) *b;
    return 0;
}

void *_pascal memcpy(void *dest, const void *source, size_t count)
{
    byte *d = dest;
    const byte *s = source;

    while (count--)
	*d++ = *s++;
    return dest;
}

/* copies right even if the two overlap */
void *_pascal memmove(void *destin, const void *source, size_t count)
{
    byte *d = destin;
    const byte *s = source;

    if (d <= s || d >= s + count) {
	while (count--)
	    *d++ = *s++;
    } else {
	d += count;
	s += count;
	while (count--)
	    *--d = *--s;
    }
    return destin;
}

void *_pascal memset(void *target, int value, size_t count)
{
    byte *d = target;

    while (count--)
	*d++ = (byte) value;
    return target;
}

/* Copy up to and including the first byte `value' of source, at most
 * `count' bytes.  As the asm, it returns destin (not the byte after the
 * copied `value', as other C libraries do). */
void *_pascal memccpy(void *destin, void *source, word value, word count)
{
    const byte *s = source;
    word n;

    for (n = 0; n < count; )
	if (s[n++] == (byte) value)
	    break;
    return memmove(destin, source, n);
}
