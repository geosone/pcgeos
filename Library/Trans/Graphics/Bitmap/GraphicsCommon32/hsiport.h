/*
 * hsiport.h -- the porting header of Halcyon Software's conversion code
 * (GraphicsCommonH/hsiport.h) for Port32: the types of the 16-bit
 * build with their sizes (WORD 16 bits, DWORD and LONG 32, SHORT 16,
 * BOOL and INT as the 16-bit int: 16) and no far pointers.  This
 * directory comes before GraphicsCommonH in the include path of the
 * translation libraries; the 16-bit build does not see it.
 */
#ifndef __HSIPORT32_H
#define __HSIPORT32_H

#include <geos.h>

#define GEOSVERSION
#define NOPROFILER
#define INTEL		1
#define MAXREAD		8192
#define STRIPSIZE	4096

#define FAR
#define NEAR
#define _far
#define _near
#define PASCAL
#define VOID		void
#ifndef NULL
#define NULL		0
#endif
#ifndef FALSE
#define FALSE		0
#endif
#ifndef TRUE
#define TRUE		1
#endif

typedef sword		BOOL;
typedef sword		SHORT;
typedef sdword		LONG;
typedef byte		BYTE;
typedef word	WORD;
typedef dword	DWORD;
typedef char		*LPSTR;
typedef LPSTR		PSTR;
typedef LPSTR		NPSTR;
typedef BYTE		*PBYTE;
typedef BYTE		*LPBYTE;
typedef sword		*PINT;
typedef sword		*LPINT;
typedef SHORT		*PSHORT;
typedef SHORT		*LPSHORT;
typedef WORD		*PWORD;
typedef WORD		*LPWORD;
typedef LONG		*PLONG;
typedef LONG		*LPLONG;
typedef DWORD		*PDWORD;
typedef DWORD		*LPDWORD;
typedef void		*LPVOID;
typedef void		*PVOID;
typedef void		*FARPROC;

/* a callback through a movable resource (ProcCallFixedOrMovable_pascal(args,
 * routine)) is a plain call: the routine is the last argument; the
 * declaration of resource.h comes before the macro */
#include <geos.h>
#include <resource.h>
#define PCFM_SELECT(_1, _2, NAME, ...) NAME
#define PCFM_1(fn)	((fn)())
#define PCFM_2(a, fn)	((fn)(a))
#define ProcCallFixedOrMovable_pascal(...) \
    PCFM_SELECT(__VA_ARGS__, PCFM_2, PCFM_1)(__VA_ARGS__)

#endif /* __HSIPORT32_H */
