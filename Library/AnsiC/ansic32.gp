#
# The ANSI C library (ansic.lib) in C, beside the asm (ansic.gp for the
# 16-bit build).  The entries keep the numbers of ansic.gp: each C
# routine is exported under the asm's name ("as"); a client that calls
# the C name finds the same routine (the C symbol of the export).
# The "publish"ed entries of ansic.gp are plain exports here.
#
# scanf (52, 53) takes its numbers from the math library
# (FloatAsciiToFloat, Port32/ABI.md section 13bg).  The DBCS entries
# (the second "skip 21" of a SBCS build) and the Watcom runtime
# (__U4M...) are not ported.
#
name ansic.lib

longname "ANSI C Library"
tokenchars "ANSI"
tokenid 0

type	library, single

entry	AnsiCEntry

library	geos
library	math

export	sprintf	as _sprintf
export	vsprintf as VSPRINTF
export	strlen	as STRLEN
export	strchr	as STRCHR
export	strrchr	as STRRCHR
export	strpos	as STRPOS
export	strrpos	as STRRPOS
export	strcpy	as STRCPY
export	strncpy	as STRNCPY
export	strcmp	as STRCMP
export	strncmp	as STRNCMP
export	strcat	as STRCAT
export	strncat	as strncat_old
export	strspn	as STRSPN
export	strcspn	as STRCSPN
export	strpbrk	as STRPBRK
export	strrpbrk as STRRPBRK
export	strstr	as STRSTR
export	strrev	as STRREV
export	atoi	as ATOI
export	itoa	as ITOA
export	memccpy	as MEMCCPY_OLD
export	memcpy	as MEMCPY_OLD
export	memset	as MEMSET_OLD
export	memchr	as MEMCHR_OLD
export	memcmp	as MEMCMP_OLD
export	_Malloc	as _MALLOC
export	_Free	as _FREE
export	_ReAlloc as _REALLOC
export	fseek	as FSEEK
export	fopen	as FOPEN
export	fclose	as FCLOSE
export	ftell	as FTELL
export	fwrite	as FWRITE
export	fread	as FREAD
export	fgetc	as FGETC_OLD
export	fflush	as FFLUSH
export	rename	as RENAME
export	fdopen	as FDOPEN
export	fdclose	as FDCLOSE
export	qsort	as QSORT
export	bsearch	as BSEARCH

# incminor
export	memchr	as MEMCHR
export	memcmp	as MEMCMP
export	memcpy	as MEMCPY
export	memmove	as MEMMOVE
export	memset	as MEMSET
export	memccpy	as MEMCCPY

# incminor
export	strncat	as STRNCAT

# incminor
export	feof	as FEOF
export	fgets	as FGETS

# incminor
export	fgetc	as FGETC

# incminor
export	sscanf	as _sscanf
export	fscanf	as _fscanf

# incminor: the second skip of ansic.gp is the DBCS one
skip 19
skip 21

# incminor: ctype.h (the 16-bit C compilers linked their own table; a
# geode of the port imports these like any other routine)
export	isalnum
export	isalpha
export	iscntrl
export	isdigit
export	isgraph
export	islower
export	isprint
export	ispunct
export	isspace
export	isupper
export	isxdigit
export	toupper
export	tolower
