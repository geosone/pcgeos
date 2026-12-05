/*
 * string_asm.c -- after string_asm.asm: the string routines of GEOS's
 * ANSI C library (string.h, geoMisc.h): strlen, strchr, strrchr, strpos,
 * strrpos, strcpy, strncpy, strcmp, strncmp, strcat, strncat, strcspn,
 * strspn, strpbrk, strrpbrk and strstr.
 *
 * Strings are SBCS (TCHAR is char; the DBCS build and its *sbcs
 * variants are not ported).  This is GEOS's own C library: nothing is
 * passed on to the host's.
 *
 * As in the asm:
 *   - strchr and strrchr look at the null as well: a null `c' finds the
 *     end of the string; strpos and strrpos return the index of what
 *     strchr and strrchr find, 0xffff for nothing;
 *   - strncat appends at most `len' chars and then a null, nothing at
 *     all (not even the null) for len 0; the old export strncat_old
 *     is the same routine (the asm fell through to it);
 *   - strcspn with an empty set is strlen, strspn with one 0, strpbrk
 *     and strrpbrk NULL.
 * Port32 (Port32/ABI.md): strcmp and strncmp return the difference of the
 * first differing chars as unsigned chars (the asm subtracted them in 8
 * bits); strncpy returns dest (the asm returned nothing in particular).
 */
#include <geos.h>
#include <Ansi/string.h>
#include <geoMisc.h>

extern TCHAR *_pascal strrpbrk(const TCHAR *str1, const TCHAR *str2);

word _pascal strlen(const TCHAR *strPtr)
{
    const TCHAR *p = strPtr;

    while (*p)
	p++;
    return (word) (p - strPtr);
}

TCHAR *_pascal strchr(const TCHAR *str1, int theC)
{
    for (;; str1++) {
	if (*str1 == (TCHAR) theC)
	    return (TCHAR *) str1;
	if (!*str1)
	    return NULL;
    }
}

TCHAR *_pascal strrchr(const TCHAR *str1, int theC)
{
    const TCHAR *p = str1 + strlen(str1);

    for (;; p--) {
	if (*p == (TCHAR) theC)
	    return (TCHAR *) p;
	if (p == str1)
	    return NULL;
    }
}

word _pascal strpos(const TCHAR *str1, int theC)
{
    const TCHAR *p = strchr(str1, theC);

    return p ? (word) (p - str1) : 0xffff;
}

word _pascal strrpos(const TCHAR *str1, int theC)
{
    const TCHAR *p = strrchr(str1, theC);

    return p ? (word) (p - str1) : 0xffff;
}

TCHAR *_pascal strcpy(TCHAR *destPtr, const TCHAR *sourcePtr)
{
    TCHAR *d = destPtr;

    while ((*d++ = *sourcePtr++) != 0)
	;
    return destPtr;
}

/* at most len chars; a shorter source is padded with nulls to len */
TCHAR *_pascal strncpy(TCHAR *destPtr, const TCHAR *sourcePtr,
		       const size_t len)
{
    size_t i;

    for (i = 0; i < len && sourcePtr[i]; i++)
	destPtr[i] = sourcePtr[i];
    for (; i < len; i++)
	destPtr[i] = 0;
    return destPtr;
}

int _pascal strcmp(const TCHAR *str1, const TCHAR *str2)
{
    const byte *a = (const byte *) str1, *b = (const byte *) str2;

    while (*a && *a == *b)
	a++, b++;
    return (int) *a - (int) *b;
}

int _pascal strncmp(const TCHAR *str1, const TCHAR *str2, const size_t len)
{
    const byte *a = (const byte *) str1, *b = (const byte *) str2;
    size_t n = len;

    if (!n)
	return 0;
    while (--n && *a && *a == *b)
	a++, b++;
    return (int) *a - (int) *b;
}

TCHAR *_pascal strcat(TCHAR *str1, const TCHAR *str2)
{
    (void) strcpy(str1 + strlen(str1), str2);
    return str1;
}

TCHAR *_pascal strncat(TCHAR *str1, const TCHAR *str2, const size_t len)
{
    TCHAR *d = str1 + strlen(str1);
    size_t n;

    if (!len)
	return str1;
    for (n = len; n && *str2; n--)
	*d++ = *str2++;
    *d = 0;
    return str1;
}

/* is c (not null) one of the chars of set */
static Boolean InSet(TCHAR c, const TCHAR *set)
{
    for (; *set; set++)
	if (*set == c)
	    return TRUE;
    return FALSE;
}

word _pascal strcspn(const TCHAR *str1, const TCHAR *str2)
{
    word n = 0;

    while (str1[n] && !InSet(str1[n], str2))
	n++;
    return n;
}

word _pascal strspn(const TCHAR *str1, const TCHAR *str2)
{
    word n = 0;

    while (str1[n] && InSet(str1[n], str2))
	n++;
    return n;
}

TCHAR *_pascal strpbrk(const TCHAR *str1, const TCHAR *str2)
{
    for (; *str1; str1++)
	if (InSet(*str1, str2))
	    return (TCHAR *) str1;
    return NULL;
}

/* the last char of str1 that is in str2 */
TCHAR *_pascal strrpbrk(const TCHAR *str1, const TCHAR *str2)
{
    const TCHAR *p = str1 + strlen(str1);

    while (p != str1)
	if (InSet(*--p, str2))
	    return (TCHAR *) p;
    return NULL;
}

/* the first str2 in str1; str1 itself for an empty str2 */
TCHAR *_pascal strstr(const TCHAR *str1, const TCHAR *str2)
{
    word l1 = strlen(str1), l2 = strlen(str2), i, j;

    for (i = 0; i + l2 <= l1; i++) {
	for (j = 0; j < l2 && str1[i + j] == str2[j]; j++)
	    ;
	if (j == l2)
	    return (TCHAR *) str1 + i;
    }
    return NULL;
}
