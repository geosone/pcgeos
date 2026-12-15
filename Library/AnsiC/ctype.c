/***********************************************************************
 *
 * PROJECT:	PC GEOS
 * MODULE:	AnsiC
 * FILE:	ctype.c
 *
 * DECLARER:	Kernel
 *
 * DESCRIPTION:
 *	The routines of ctype.h, for the C locale (the 7-bit ASCII
 *	characters; a larger value is none of the classes).  The 16-bit
 *	build has no routines for them: its C compiler links its own
 *	table into the geode.  A geode of Port32 imports these like any
 *	other routine of the C library.
 *
 ***********************************************************************/

#include <geos.h>
#include <Ansi/ctype.h>

#ifdef GEOS_PORT32

int isupper(int c)  { return c >= 'A' && c <= 'Z'; }
int islower(int c)  { return c >= 'a' && c <= 'z'; }
int isdigit(int c)  { return c >= '0' && c <= '9'; }
int isalpha(int c)  { return isupper(c) || islower(c); }
int isalnum(int c)  { return isalpha(c) || isdigit(c); }
int isxdigit(int c)
{
    return isdigit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}
int isspace(int c)  { return c == ' ' || (c >= '\t' && c <= '\r'); }
int iscntrl(int c)  { return (c >= 0 && c < ' ') || c == 0x7f; }
int isprint(int c)  { return c >= ' ' && c < 0x7f; }
int isgraph(int c)  { return c > ' ' && c < 0x7f; }
int ispunct(int c)  { return isgraph(c) && !isalnum(c); }
int toupper(int c)  { return islower(c) ? c - 'a' + 'A' : c; }
int tolower(int c)  { return isupper(c) ? c - 'A' + 'a' : c; }

#endif /* GEOS_PORT32 */
