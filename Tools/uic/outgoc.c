/***********************************************************************
 * PROJECT:	  PCGEOS
 * MODULE:	  UIC -- output as goc source
 * FILE:	  outgoc.c
 *
 * DESCRIPTION:
 *	uic -g: the objects, monikers and chunks of a .ui file as goc
 *	source, for the C port (Port32).  The output is a piece of a
 *	.goc file: the geode's own .goc file @includes it, as its asm
 *	included the .rdef file.  goc -cg then lays the resources out,
 *	so the two tools share one description of the object blocks.
 *
 *	Where a .ui file passes Esp source through (values of byte, word
 *	and dword components, the data of hints and chunks), it is
 *	translated to C: the expressions (EspExpr) and the data
 *	directives (EspData).
 *
 *	The classes of a .uih file know instance data only in its order,
 *	goc by its names: an instance variable is written as
 *	__uic_<index>_<count>_<class>Class, which goc's scanner turns
 *	into the name of the <index>th instance variable the class
 *	defines after checking that there are <count> of them.
 *
 *	Options with -g:
 *	-G <resource>	write this resource only (repeated: these); for
 *			the time a geode has not all its classes in C yet
 *	-x <file>	write "@extern" declarations of everything
 *			written to <file>, for the .goc files that use it
 *	-i <file>	begin the output with @include <<file>> (repeated:
 *			in this order): the headers of the classes
 *	-H <resource>:<type>[=<init>]
 *			the resource's block header is a <type> (goc's
 *			@header), whose own fields after the LMem or
 *			object block header <init> gives (else 0): the
 *			header an asm .rdef user wrote after uic's
 *
 ***********************************************************************/
#include    <config.h>
#include    "uic.h"
#include    "parse.h"
#include    "map.h"
#include    "sttab.h"

#include    <ctype.h>
#include    <stdio.h>
#include    <stdlib.h>
#include    <compat/string.h>

extern Symbol *curResource;

/* a moniker that is written with its object (a flag of the symbol) */
#define SYM_GOC_INLINE	0x40000000

static void OutputGocVisMonikerDef(Symbol *sym);

#define MAX_GOC_OPTIONS	64
static char *onlyResources[MAX_GOC_OPTIONS];
static int  numOnlyResources = 0;
static char *includes[MAX_GOC_OPTIONS];
static int  numIncludes = 0;
static char *externFile = NULL;
/* -H: <resource>:<type>[=<init>], the header of a resource */
static char *headers[MAX_GOC_OPTIONS];
static int  numHeaders = 0;
/* -N: vardata not written (goc takes no vardata of another class, such
 * as a specific UI's on a generic object: the code adds it).  As
 * <class>:<vardata> (the class as the .ui names it) only on objects of
 * that class: a .ui that gives one class's vardata to an object of
 * another, where esp's number meant something else; as
 * <object>:<vardata> only on that object (data C cannot take as it is:
 * a trigger's action data of bytes) */
static char *omitVarData[MAX_GOC_OPTIONS];
/* the .ui file (uic -g: the directory of Esp's "include" in data) */
static const char *sourceFile = NULL;
static int  numOmitVarData = 0;
/* -I: the include directories (char.def for monikers of data) */
static char *incDirs[MAX_GOC_OPTIONS];
static int  numIncDirs = 0;
/* -C: data chunks the prolog has in C (GOC_CHUNK_TYPE_<chunk>, the
 * type, and GOC_CHUNK_<chunk>, the initializer): data C cannot be made
 * of as the .ui writes it (label arithmetic across a structure's macro,
 * a structure whose C size is not the DOS16 one) */
static char *prologChunks[MAX_GOC_OPTIONS];
static int  numPrologChunks = 0;

static int
VarDataOmitted(const char *name, const char *className,
	       const char *objectName)
{
    int	i;

    for (i = 0; i < numOmitVarData; i++) {
	const char  *o = omitVarData[i];
	const char  *colon = strchr(o, ':');

	if (colon == NULL) {
	    if (strcmp(name, o) == 0) {
		return 1;
	    }
	} else if (strcmp(name, colon + 1) == 0 &&
		   ((strlen(className) == (size_t)(colon - o) &&
		     strncmp(className, o, colon - o) == 0) ||
		    (objectName != NULL &&
		     strlen(objectName) == (size_t)(colon - o) &&
		     strncmp(objectName, o, colon - o) == 0))) {
	    /* <class>:<vardata> for all objects of the class,
	     * <object>:<vardata> for the one object */
	    return 1;
	}
    }
    return 0;
}

void
GocOption(int option, char *arg)
{
    if (option == 'G' && numOnlyResources < MAX_GOC_OPTIONS) {
	onlyResources[numOnlyResources++] = arg;
    } else if (option == 'i' && numIncludes < MAX_GOC_OPTIONS) {
	includes[numIncludes++] = arg;
    } else if (option == 'x') {
	externFile = arg;
    } else if (option == 'H' && numHeaders < MAX_GOC_OPTIONS) {
	headers[numHeaders++] = arg;
    } else if (option == 'N' && numOmitVarData < MAX_GOC_OPTIONS) {
	omitVarData[numOmitVarData++] = arg;
    } else if (option == 'S') {
	sourceFile = arg;
    } else if (option == 'I' && numIncDirs < MAX_GOC_OPTIONS) {
	incDirs[numIncDirs++] = arg;
    } else if (option == 'C' && numPrologChunks < MAX_GOC_OPTIONS) {
	prologChunks[numPrologChunks++] = arg;
    }
}

static int
PrologChunk(const char *name)
{
    int i;

    for (i = 0; i < numPrologChunks; i++) {
	if (strcmp(name, prologChunks[i]) == 0) {
	    return 1;
	}
    }
    return 0;
}

static int
ResourceWanted(Symbol *resource)
{
    int i;

    for (i = 0; i < numOnlyResources; i++) {
	if (strcmp(resource->name, onlyResources[i]) == 0) {
	    return 1;
	}
    }
    return numOnlyResources == 0;
}
extern char *Scan_KbdKeyName(int key);

/*
 * A growing string.
 */
typedef struct {
    char    *text;
    int	    len, max;
} Str;

static void
StrAdd(Str *s, const char *text, int len)
{
    if (len < 0) {
	len = strlen(text);
    }
    if (s->len + len + 1 > s->max) {
	s->max = (s->len + len + 1) * 2 + 64;
	s->text = (char *)realloc(s->text, s->max);
    }
    memcpy(s->text + s->len, text, len);
    s->len += len;
    s->text[s->len] = '\0';
}


/*
 * The length of the C escape at text[0] ('\\'), within n characters:
 * \xNN (hex digits), \NNN (up to three octal digits), else one
 * character after the backslash.  Esp reads each as one byte.
 */
static int
EscapeLen(const char *text, int n)
{
    int l = 2;

    if (n < 2) {
	return n;
    }
    if (text[1] == 'x') {
	while (l < n && isxdigit((unsigned char)text[l])) {
	    l++;
	}
    } else if (text[1] >= '0' && text[1] <= '7') {
	while (l < n && l < 4 && text[l] >= '0' && text[l] <= '7') {
	    l++;
	}
    }
    return l;
}

/*
 * The characters of a quoted string (text without its quotes, n long)
 * as C character constants, separated by ", ": a C escape one
 * character (EscapeLen), a quote of the other kind escaped.  Returns
 * the number of characters.
 */
static int
StrAddChars(Str *s, const char *text, int n)
{
    int i, l, m = 0;

    for (i = 0; i < n; i += l) {
	if (m++ > 0) {
	    StrAdd(s, ", ", 2);
	}
	StrAdd(s, "'", 1);
	if (text[i] == '\\') {
	    l = EscapeLen(text + i, n - i);
	    StrAdd(s, text + i, l);
	} else {
	    l = 1;
	    if (text[i] == '\'') {
		StrAdd(s, "\\'", 2);
	    } else {
		StrAdd(s, text + i, 1);
	    }
	}
	StrAdd(s, "'", 1);
    }
    return m;
}
static int
WordIs(const char *word, int len, const char *is)
{
    int i;

    for (i = 0; i < len; i++) {
	if (is[i] == '\0' || tolower((unsigned char)word[i]) != is[i]) {
	    return 0;
	}
    }
    return is[len] == '\0';
}

/*
 * A symbol of this .ui file that is a chunk (an object, a moniker, ...)
 */
static Symbol *
ChunkSym(const char *name, int len)
{
    char    buf[256];
    Symbol  *sym;

    if (len >= (int)sizeof(buf)) {
	return NullSymbol;
    }
    memcpy(buf, name, len);
    buf[len] = '\0';
    /* (symbols are found by their address in the string table) */
    sym = Symbol_Find(String_Enter(buf, len), ALL_SCOPES);
    if (sym != NullSymbol) {
	switch (sym->type) {
	    case OBJECT_SYM: case VIS_MONIKER_SYM: case CHUNK_SYM:
	    case HINT_LIST_SYM: case HELP_ENTRY_SYM: case ACTIVE_LIST_SYM:
	    case GCN_LIST_SYM: case GCN_LIST_OF_LISTS_SYM:
		return sym;
	}
    }
    return NullSymbol;
}

static void EspExprTo(Str *out, const char *in, int len);

/*
 * GfpBackslashPath: a GenFilePath <disk, <C_BACKSLASH, "NAME", 0>> (the
 * path "\NAME", a backslash character, the name string and the null
 * written one after the other as the asm's db) is written as
 * {disk, "\\NAME"}.  Returns 0 (and writes nothing) for other operands.
 */
static int
GfpBackslashPath(const char *args, int alen, Str *out)
{
    char buf[256], disk[128], name[128];
    char *comma, *q1, *q2, *p;
    int n;

    if (alen <= 0 || alen >= (int) sizeof(buf)) {
	return 0;
    }
    memcpy(buf, args, alen);
    buf[alen] = 0;
    p = strstr(buf, "C_BACKSLASH");
    if (p == NULL) {
	return 0;
    }
    q1 = strchr(p, '"');
    q2 = q1 ? strchr(q1 + 1, '"') : NULL;
    comma = strchr(buf, ',');
    if (q2 == NULL || comma == NULL || comma > p ||
	q2 - q1 - 1 >= (int) sizeof(name)) {
	return 0;
    }
    memcpy(name, q1 + 1, q2 - q1 - 1);
    name[q2 - q1 - 1] = 0;
    p = buf;
    while (*p == '<' || isspace((unsigned char) *p)) {
	p++;
    }
    n = comma - p;
    if (n <= 0 || n >= (int) sizeof(disk)) {
	return 0;
    }
    memcpy(disk, p, n);
    disk[n] = 0;
    StrAdd(out, "{", 1);
    EspExprTo(out, disk, -1);
    StrAdd(out, ", \"\\\\", -1);
    StrAdd(out, name, -1);
    StrAdd(out, "\"}", 2);
    return 1;
}

/* the operands of a GenFilePath: only the disk, as <disk> or <disk,>
 * (or <disk, 0>: the path an empty string) */
static int
GfpDiskOnly(const char *args, int alen)
{
    const char *comma = memchr(args, ',', alen);

    if (comma == NULL) {
	return 1;
    }
    for (comma++; comma < args + alen; comma++) {
	if (!isspace((unsigned char)*comma) && *comma != '>' &&
	    *comma != '0') {
	    return 0;
	}
    }
    return 1;
}

/***********************************************************************
 *				EspExpr
 ***********************************************************************
 * SYNOPSIS:	    An Esp expression in C.
 * RETURN:	    the C text (allocated)
 *
 * STRATEGY:	    Token by token:
 *		    mask X	    X (the C headers name the mask)
 *		    offset X	    OptrToChunk(@X) for a chunk of this
 *				    file, else X_OFFSET (a record field)
 *		    size X	    sizeof(X)
 *		    BM_MASK ...	    BMT_MASK ... (graphics.def's old names)
 *		    or and xor not shl shr mod	the C operators
 *		    eq ne lt le gt ge		the C operators
 *		    12h 0ffh 101b 10d		C numbers (101b in hex)
 *		    'scbk'	    's', 'c', 'b', 'k' (a char array's)
 *		    < a, b >	    { a, b } (a structure's values)
 *		    the rest as it is
 ***********************************************************************/
/* set while a data chunk's structure macro is made (GOC_X(...)): its
 * chunks stay bare names, which the macro takes (GOCR_SCHUNK) */
static int espDataMacro = 0;

static void
EspExprTo(Str *out, const char *in, int len)
{
    static const struct { const char *esp, *c; } ops[] = {
	{"or", "|"}, {"and", "&"}, {"xor", "^"}, {"not", "~"},
	{"shl", "<<"}, {"shr", ">>"}, {"mod", "%"}, {"eq", "=="},
	{"ne", "!="}, {"lt", "<"}, {"le", "<="}, {"gt", ">"}, {"ge", ">="},
	{NULL, NULL}
    };
    const char	*p = in, *end = in + (len < 0 ? (int)strlen(in) : len);
    int	    	pending = 0;	/* 1: after "offset", 2: after "size",
				 * 3: after "length" (of an array type) */
    int	    	angles = 0;	/* the "<" not yet closed: in a structure
				 * value, a chunk of this file is its handle */

    while (p < end) {
	unsigned char c = *p;

	if (isalpha(c) || c == '_' || c == '@' || c == '?') {
	    const char	*start = p;
	    int	    	n, i;

	    while (p < end && (isalnum((unsigned char)*p) || *p == '_' ||
			       *p == '@' || *p == '?')) {
		p++;
	    }
	    n = p - start;
	    if (WordIs(start, n, "mask")) {
		continue;
	    } else if (WordIs(start, n, "offset")) {
		pending = 1;
		continue;
	    } else if (WordIs(start, n, "size")) {
		pending = 2;
		continue;
	    } else if (WordIs(start, n, "length")) {
		pending = 3;
		continue;
	    }
	    for (i = 0; ops[i].esp != NULL; i++) {
		if (WordIs(start, n, ops[i].esp)) {
		    StrAdd(out, ops[i].c, -1);
		    break;
		}
	    }
	    if (ops[i].esp != NULL) {
		continue;
	    }
	    if (pending == 0 && n >= 6 && strncmp(start, "BM_", 3) == 0 &&
		(WordIs(start + 3, n - 3, "palette") ||
		 WordIs(start + 3, n - 3, "huge") ||
		 WordIs(start + 3, n - 3, "mask") ||
		 WordIs(start + 3, n - 3, "complex"))) {
		/* BMTypeOld's names (graphics.def): BMType's in C */
		StrAdd(out, "BMT_", 4);
		StrAdd(out, start + 3, n - 3);
		continue;
	    }
	    if (pending == 0 && WordIs(start, n, "bb_false")) {
		/* BooleanByte (geos.def) */
		StrAdd(out, "FALSE", -1);
		continue;
	    }
	    if (pending == 0 && WordIs(start, n, "bb_true")) {
		StrAdd(out, "0xff", -1);
		continue;
	    }
	    if (pending == 0 && WordIs(start, n, "bw_false")) {
		/* BooleanWord (geos.def) */
		StrAdd(out, "FALSE", -1);
		continue;
	    }
	    if (pending == 0 && WordIs(start, n, "bw_true")) {
		StrAdd(out, "0xffff", -1);
		continue;
	    }
	    if (pending == 1) {
		if (ChunkSym(start, n) != NullSymbol) {
		    StrAdd(out, "OptrToChunk(@", -1);
		    StrAdd(out, start, n);
		    StrAdd(out, ")", 1);
		} else {
		    StrAdd(out, start, n);
		    StrAdd(out, "_OFFSET", -1);
		}
	    } else if (pending == 2) {
		StrAdd(out, "sizeof(", -1);
		StrAdd(out, start, n);
		StrAdd(out, ")", 1);
	    } else if (pending == 3) {
		/* the elements of an array type */
		StrAdd(out, "(sizeof(", -1);
		StrAdd(out, start, n);
		StrAdd(out, ") / sizeof(**(", -1);
		StrAdd(out, start, n);
		StrAdd(out, " *) 0))", -1);
	    } else if (angles > 0 && !espDataMacro &&
		       ChunkSym(start, n) != NullSymbol) {
		/* (in a structure value, as PrefEnableData <TRUE, X>:
		 * Esp's value of a chunk is its handle) */
		StrAdd(out, "OptrToChunk(@", -1);
		StrAdd(out, start, n);
		StrAdd(out, ")", 1);
	    } else {
		StrAdd(out, start, n);
	    }
	    pending = 0;
	} else if (isdigit(c)) {
	    const char	*start = p;
	    int	    	n;
	    char    	last;

	    while (p < end && isalnum((unsigned char)*p)) {
		p++;
	    }
	    n = p - start;
	    last = tolower((unsigned char)start[n - 1]);
	    if (n > 1 && start[0] == '0' &&
		tolower((unsigned char)start[1]) == 'x') {
		StrAdd(out, start, n);
	    } else if (last == 'h') {
		StrAdd(out, "0x", 2);
		StrAdd(out, start, n - 1);
	    } else if (last == 'b' && strspn(start, "01") == (size_t)(n - 1)) {
		/* in hex: goc does not read 0b */
		unsigned long v = strtoul(start, NULL, 2);
		char	      hex[24];

		sprintf(hex, "0x%02lx", v);
		StrAdd(out, hex, -1);
	    } else if (last == 'd' && n > 1) {
		StrAdd(out, start, n - 1);
	    } else {
		/* decimal: no leading zeros, C would read octal */
		while (n > 1 && *start == '0' && isdigit((unsigned char)start[1])) {
		    start++, n--;
		}
		StrAdd(out, start, n);
	    }
	} else if (c == '"' || c == '\'') {
	    const char	*start = p++;

	    while (p < end && *p != (char)c) {
		if (*p == '\\' && p + 1 < end) {
		    p++;
		}
		p++;
	    }
	    if (p < end) {
		p++;
	    }
	    if (c == '\'' && p - start >= 8 && p[-1] == '\'' &&
		memchr(start, '\\', p - start) != NULL &&
		memchr(start + 1, '"', p - start - 2) == NULL) {
		/* 'CINI\\METAPHOR': a path, a long text with C escapes: the
		 * string (goc's char array takes no list of characters) */
		StrAdd(out, "\"", 1);
		StrAdd(out, start + 1, p - start - 2);
		StrAdd(out, "\"", 1);
		continue;
	    }
	    if (c == '\'' && p - start > 3 &&
		memchr(start, '\\', p - start) == NULL) {
		/* 'scbk': Esp's characters, one by one in C */
		const char *q;

		for (q = start + 1; q < p - 1; q++) {
		    char ch[8];

		    sprintf(ch, "%s'%c'", q == start + 1 ? "" : ", ", *q);
		    StrAdd(out, ch, -1);
		}
		continue;
	    }
	    StrAdd(out, start, p - start);
	} else if (c == '<') {
	    StrAdd(out, "{", 1);
	    angles++;
	    p++;
	} else if (c == '>') {
	    StrAdd(out, "}", 1);
	    if (angles > 0) {
		angles--;
	    }
	    p++;
	} else {
	    StrAdd(out, (const char *)p, 1);
	    p++;
	}
    }
}

static char *
EspExpr(const char *in)
{
    Str s = {NULL, 0, 0};

    StrAdd(&s, "", 0);
    EspExprTo(&s, in, -1);
    return s.text;
}

/***********************************************************************
 *				EspData
 ***********************************************************************
 * SYNOPSIS:	    Esp data directives as the values of a C initializer.
 * RETURN:	    the C text (allocated); *count the number of values
 *
 * STRATEGY:	    A directive a line (a ';' starts a comment):
 *		    byte word dword db dw dd sbyte sword sdword
 *				    the expressions
 *		    char wchar TCHAR the strings and characters; a 0 that
 *				    ends a string is C's
 *		    lptr nptr	    OptrToChunk(@X)
 *		    optr I_OPTR UN_OPTR	    @X
 *		    hptr I_HPTR UN_HPTR	    not yet (an object's hptr: GOCR_UNRELOC_HPTR)
 *		    UN_DD fptr	    a class, else the expression
 *		    <Type> <...>    { ... }
 *		    "bytes": for a gstring or a chunk of data, which goc
 *		    takes as an array of bytes.  Then:
 *		    word a	    GOC_WORD(a)	    (dword: GOC_SDW)
 *		    char "ab"	    'a', 'b'
 *		    lptr A	    GOC_WORD(GOCR_SCHUNK(A))
 *		    optr A	    GOC_SOPTR(A), the 8 bytes of the optr
 *		    GSBeginString   nothing (goc's gstring starts one)
 *		    GS<Name> a, b   GS<Name>(a, b), the macro of gstring.h
 *		    Bitmap <a, b>   Bitmap(a, b), the same
 *		    <Type> <a, <b>> GOC_<Type>(a, b), a macro to be had
 *				    (alone in a chunk: see OutputGocChunk)
 *		    if elif else endif	Esp's conditions, decided here
 *				    (EspCondition): the lines of the
 *				    branch had, the others not
 *		    X label byte    nothing: X is the number of bytes
 *				    before it (EspLabels), for the size of
 *				    a bitmap of the gstring, (EndX-StartX)
 *		    A "|" ends a line (macros of .ui files use it).
 *		    espDataError: why the data cannot be written (else
 *		    NULL), for the caller to report.
 ***********************************************************************/
/*
 * The labels of a gstring: the bytes before them.  The size of a macro
 * of gstring.h is not known here: after one the bytes are counted anew
 * (part), and a difference of labels across one cannot be had.
 */
#define ESP_MAX_LABELS	64
static struct {
    char    *name;
    int	    part, off;
} espLabels[ESP_MAX_LABELS];
static int  	espNumLabels;
static const char *espDataError;

static int
EspLabel(const char *name, int len)
{
    int	i;

    for (i = 0; i < espNumLabels; i++) {
	if ((int)strlen(espLabels[i].name) == len &&
	    strncmp(espLabels[i].name, name, len) == 0) {
	    return i;
	}
    }
    return -1;
}

/*
 * The labels in the text (made by EspData) replaced by their numbers of
 * bytes; the labels of an operand must be of the same part.
 */
static char *
EspLabels(char *text)
{
    Str	    	s = {NULL, 0, 0};
    const char	*p = text;
    int	    	depth = 0, part = -1;

    StrAdd(&s, "", 0);
    while (*p != '\0') {
	if (isalpha((unsigned char)*p) || *p == '_') {
	    const char	*start = p;
	    int	    	i;

	    while (isalnum((unsigned char)*p) || *p == '_') {
		p++;
	    }
	    i = EspLabel(start, p - start);
	    if (i < 0) {
		StrAdd(&s, start, p - start);
	    } else {
		char	num[16];

		if (part >= 0 && part != espLabels[i].part) {
		    espDataError = "uic -g: a difference of labels across a "
			"macro of gstring.h (its size is not known)";
		}
		part = espLabels[i].part;
		sprintf(num, "%d", espLabels[i].off);
		StrAdd(&s, num, -1);
	    }
	    continue;
	}
	if (*p == '(') {
	    depth++;
	} else if (*p == ')') {
	    depth--;
	} else if (*p == ',' && depth == 0) {
	    part = -1;
	}
	StrAdd(&s, p, 1);
	p++;
    }
    free(text);
    return s.text;
}

/*
 * The value of the expression of an Esp condition (if, elif), in C
 * (EspExprTo): numbers, TRUE and FALSE, ( ), the unary - ~ ! and the
 * binary operators of C.  A name with no value (not given with -D, which
 * uicpp puts in) sets espDataError.
 */
static const char *espEvalP;

static long EspEvalBinary(int prec);

static void
EspEvalSpace(void)
{
    while (isspace((unsigned char)*espEvalP)) {
	espEvalP++;
    }
}

static long
EspEvalUnary(void)
{
    EspEvalSpace();
    if (*espEvalP == '(') {
	long	v;

	espEvalP++;
	v = EspEvalBinary(0);
	EspEvalSpace();
	if (*espEvalP == ')') {
	    espEvalP++;
	}
	return v;
    } else if (*espEvalP == '-' || *espEvalP == '~' || *espEvalP == '!' ||
	       *espEvalP == '+') {
	char	op = *espEvalP++;
	long	v = EspEvalUnary();

	return op == '-' ? -v : op == '~' ? ~v : op == '!' ? !v : v;
    } else if (isdigit((unsigned char)*espEvalP)) {
	return strtol(espEvalP, (char **)&espEvalP, 0);
    } else if (isalpha((unsigned char)*espEvalP) || *espEvalP == '_') {
	const char	*start = espEvalP;

	while (isalnum((unsigned char)*espEvalP) || *espEvalP == '_') {
	    espEvalP++;
	}
	if (WordIs(start, espEvalP - start, "true")) {
	    return -1;
	} else if (WordIs(start, espEvalP - start, "false")) {
	    return 0;
	}
	espDataError = "uic -g: a name with no value in a condition of the "
	    "data (an Esp constant: give it with -D)";
	return 0;
    }
    espDataError = "uic -g: a condition of the data not understood";
    return 0;
}

static long
EspEvalBinary(int prec)
{
    static const struct { const char *op; int prec; } ops[] = {
	{"||", 1}, {"&&", 2}, {"|", 3}, {"^", 4}, {"&", 5},
	{"==", 6}, {"!=", 6}, {"<=", 7}, {">=", 7}, {"<<", 8}, {">>", 8},
	{"<", 7}, {">", 7}, {"+", 9}, {"-", 9}, {"*", 10}, {"/", 10},
	{"%", 10}, {NULL, 0}
    };
    long    v = EspEvalUnary();

    for (;;) {
	int	i;
	long	w;

	EspEvalSpace();
	for (i = 0; ops[i].op != NULL; i++) {
	    size_t  n = strlen(ops[i].op);

	    if (strncmp(espEvalP, ops[i].op, n) == 0 &&
		!(n == 1 && (espEvalP[1] == '|' || espEvalP[1] == '&') &&
		  espEvalP[1] == *espEvalP)) {
		break;
	    }
	}
	if (ops[i].op == NULL || ops[i].prec <= prec) {
	    return v;
	}
	espEvalP += strlen(ops[i].op);
	w = EspEvalBinary(ops[i].prec);
	switch (ops[i].op[0] * 256 + ops[i].op[1]) {
	    case '|' * 256 + '|': v = v || w; break;
	    case '&' * 256 + '&': v = v && w; break;
	    case '|' * 256: v |= w; break;
	    case '^' * 256: v ^= w; break;
	    case '&' * 256: v &= w; break;
	    case '=' * 256 + '=': v = v == w; break;
	    case '!' * 256 + '=': v = v != w; break;
	    case '<' * 256 + '=': v = v <= w; break;
	    case '>' * 256 + '=': v = v >= w; break;
	    case '<' * 256 + '<': v <<= w; break;
	    case '>' * 256 + '>': v >>= w; break;
	    case '<' * 256: v = v < w; break;
	    case '>' * 256: v = v > w; break;
	    case '+' * 256: v += w; break;
	    case '-' * 256: v -= w; break;
	    case '*' * 256: v *= w; break;
	    case '/' * 256: v = w ? v / w : 0; break;
	    case '%' * 256: v = w ? v % w : 0; break;
	}
    }
}

static int
EspCondition(const char *args, int alen)
{
    Str	    c = {NULL, 0, 0};
    long    v;

    StrAdd(&c, "", 0);
    EspExprTo(&c, args, alen);
    espEvalP = c.text;
    v = EspEvalBinary(0);
    free(c.text);
    return v != 0;
}

/*
 * The '<' not yet closed by a '>' in text (outside of quotes): a
 * structure that goes on on the next line
 */
static int
AngleDepth(const char *text, int len)
{
    int	 d = 0, i;
    char q = 0;

    for (i = 0; i < len; i++) {
	if (q) {
	    if (text[i] == '\\' && i + 1 < len) {
		i++;
	    } else if (text[i] == q) {
		q = 0;
	    }
	} else if (text[i] == '"' || text[i] == '\'') {
	    q = text[i];
	} else if (text[i] == '<') {
	    d++;
	} else if (text[i] == '>') {
	    d--;
	}
    }
    return d;
}

/***********************************************************************
 *				EspIncludes
 ***********************************************************************
 * SYNOPSIS:	    Esp's "include <file>" lines of data replaced by the
 *		    file's lines (the art of a gstring: INCLUDE_ART of
 *		    Library/Text/UI/uiSearchReplace.ui), the file's name
 *		    relative to the directory of the .ui file.
 * RETURN:	    the data (allocated), or NULL if there is no include
 ***********************************************************************/
static char *
EspIncludes(const char *in, int depth)
{
    Str		s = {NULL, 0, 0};
    const char	*p = in, *eol;
    int		found = 0;

    StrAdd(&s, "", 0);
    for (; *p != '\0'; p = *eol ? eol + 1 : eol) {
	const char *w = p, *e;

	for (eol = p; *eol != '\0' && *eol != '\n'; eol++) {
	}
	while (w < eol && isspace((unsigned char)*w)) {
	    w++;
	}
	if (eol - w > 8 && strncmp(w, "include", 7) == 0 &&
	    isspace((unsigned char)w[7]) && depth < 8) {
	    char	path[1024];
	    const char	*slash = sourceFile ? strrchr(sourceFile, '/') : NULL;
	    int		dlen = slash ? (int)(slash - sourceFile) + 1 : 0;
	    FILE	*f;

	    for (w += 8; w < eol && isspace((unsigned char)*w); w++) {
	    }
	    for (e = eol; e > w && isspace((unsigned char)e[-1]); e--) {
	    }
	    if (dlen + (e - w) + 1 > (int)sizeof(path)) {
		espDataError = "uic -g: an include's name too long";
		continue;
	    }
	    memcpy(path, sourceFile, dlen);
	    memcpy(path + dlen, w, e - w);
	    path[dlen + (e - w)] = '\0';
	    f = fopen(path, "r");
	    if (f == NULL) {
		espDataError = "uic -g: an include not found";
		continue;
	    } else {
		Str	file = {NULL, 0, 0};
		char	buf[512];
		size_t	n;
		char	*inner;

		StrAdd(&file, "", 0);
		while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
		    StrAdd(&file, buf, n);
		}
		fclose(f);
		inner = EspIncludes(file.text, depth + 1);
		StrAdd(&s, inner ? inner : file.text, -1);
		StrAdd(&s, "\n", 1);
		free(inner);
		free(file.text);
		found = 1;
	    }
	} else {
	    StrAdd(&s, p, eol - p);
	    StrAdd(&s, "\n", 1);
	}
    }
    if (!found) {
	free(s.text);
	return NULL;
    }
    return s.text;
}

static char *
EspData(const char *in, int *count, int bytes)
{
    Str	    	s = {NULL, 0, 0};
    Str	    	joined = {NULL, 0, 0};	/* a structure over more lines */
    const char	*p = in;
    int	    	n = 0;
    const char	*lastWord = NULL;
    int	    	lastWlen = 0;
    int		lastComma = 0;	/* the line before ended with a comma */
    int		afterHandle = 0;	/* the word before was "handle X" */
    int	    	off = 0, part = 0;	/* the bytes (bytes != 0) */
    int	    	i;
    /* Esp's if/elif/else/endif: for each level, whether its lines are
     * had (1), not yet (0), or no more (2: a branch was had) */
    int	    	cond[32], ncond = 0, skip = 0;
    char	*included;		/* the data with its includes */

    for (i = 0; i < espNumLabels; i++) {
	free(espLabels[i].name);
    }
    espNumLabels = 0;
    espDataError = NULL;
    included = EspIncludes(in, 0);
    if (included != NULL) {
	p = included;
    }
    StrAdd(&s, "", 0);
    while (*p != '\0') {
	const char  *word, *args, *eol, *q;
	int 	    wlen, depth, alen;
	char	    quote;

	while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
	    p++;
	}
	if (*p == '\0') {
	    break;
	}
	/* the line, without a comment */
	for (eol = p, quote = 0; *eol != '\0' && *eol != '\n'; eol++) {
	    if (quote) {
		if (*eol == '\\' && eol[1] != '\0') {
		    eol++;
		} else if (*eol == quote) {
		    quote = 0;
		}
	    } else if (*eol == '"' || *eol == '\'') {
		quote = *eol;
	    } else if (*eol == ';' || *eol == '|') {
		break;
	    }
	}
	{
	    /* "EC <...>", "NEC <...>": a line of the error-checking or
	     * of the non-EC build (Esp's macros); Port32 builds the
	     * non-EC geodes: NEC's text is the line, an EC line none */
	    const char *t = p, *e = eol;
	    int ec = 0;

	    if (e - t > 2 && t[0] == 'E' && t[1] == 'C' &&
		(isspace((unsigned char)t[2]) || t[2] == '<')) {
		ec = 1, t += 2;
	    } else if (e - t > 3 && strncmp(t, "NEC", 3) == 0 &&
		       (isspace((unsigned char)t[3]) || t[3] == '<')) {
		ec = 2, t += 3;
	    } else if (e - t > 4 && strncmp(t, "DBCS", 4) == 0 &&
		       (isspace((unsigned char)t[4]) || t[4] == '<')) {
		/* "DBCS <...>", "SBCS <...>": Port32 is SBCS (prefmgr.ui's
		 * parameterChangeConfirmation) */
		ec = 1, t += 4;
	    } else if (e - t > 4 && strncmp(t, "SBCS", 4) == 0 &&
		       (isspace((unsigned char)t[4]) || t[4] == '<')) {
		ec = 2, t += 4;
	    }
	    while (ec && t < e && isspace((unsigned char)*t)) {
		t++;
	    }
	    while (ec && e > t && isspace((unsigned char)e[-1])) {
		e--;
	    }
	    if (ec && e - t >= 2 && *t == '<' && e[-1] == '>') {
		if (ec == 1) {
		    for (p = eol; *p != '\0' && *p != '\n'; p++) {
		    }
		    continue;
		}
		for (p = t + 1; p < e - 1 && isspace((unsigned char)*p); p++) {
		}
		eol = e - 1;
	    }
	}
	word = p;
	while (p < eol && !isspace((unsigned char)*p) && *p != '<') {
	    p++;
	}
	wlen = p - word;
	q = p;
	while (q < eol && isspace((unsigned char)*q)) {
	    q++;
	}
	if (lastWord != NULL && !(lastComma && wlen > 0 && q < eol && *q == '<' &&
				  isalpha((unsigned char)*word)) &&
	    (lastComma || isdigit((unsigned char)*word) || *word == '"' ||
	     *word == '\'' || *word == '-' || *word == '(')) {
	    /* more operands of the line before (it ended with a comma:
	     * also a name, "word FALSE,\n MSG_X"); <...>: more structures
	     * of its type */
	    p = word;
	    word = lastWord;
	    wlen = lastWlen;
	} else {
	    lastWord = word;
	    lastWlen = wlen;
	}
	while (p < eol && isspace((unsigned char)*p)) {
	    p++;
	}
	args = p;
	alen = eol - args;
	while (alen > 0 && isspace((unsigned char)args[alen - 1])) {
	    alen--;
	}
	if (bytes && wlen > 0 && alen > 0 && *args == '=' &&
	    (isalpha((unsigned char)*word) || *word == '_')) {
	    /* an equate in the data (CHAR_ATTR_NORMAL = 0, the number of the
	     * element after it): no bytes */
	    for (p = eol; *p != '\0' && *p != '\n'; p++) {
	    }
	    lastWord = NULL;
	    continue;
	}
	if (wlen > 0 && (WordIs(word, wlen, "word") ||
			 WordIs(word, wlen, "dw"))) {
	    /* word SpecWidth <...>: the record (a word) is the type */
	    const char *t = args;

	    while (t < args + alen && !isspace((unsigned char)*t) &&
		   *t != '<') {
		t++;
	    }
	    if (WordIs(args, t - args, "specwidth") ||
		WordIs(args, t - args, "specheight") ||
		WordIs(args, t - args, "specsizespec")) {
		word = args;
		wlen = t - args;
		lastWord = word;
		lastWlen = wlen;
		while (t < args + alen && isspace((unsigned char)*t)) {
		    t++;
		}
		alen -= t - args;
		args = t;
	    }
	}
	if (bytes && wlen > 2 && strncmp(word, "GS", 2) == 0 &&
	    alen > 0 && *args == '<' && AngleDepth(args, alen) > 0) {
	    /* a gstring macro's argument that the line does not close
	     * (GeoDex's "GSFillBitmapAtCP <(EndX-StartX)"): Esp ends it
	     * at the end of the line */
	    joined.len = 0;
	    StrAdd(&joined, args, alen);
	    while (AngleDepth(joined.text, joined.len) > 0) {
		StrAdd(&joined, ">", 1);
	    }
	    args = joined.text;
	    alen = joined.len;
	} else if (alen > 0 && *args == '<' && AngleDepth(args, alen) > 0) {
	    /* a structure over more lines (PointerDef <...> with a
	     * comment a field; a list of them, "<a,\n b>,<\n c, d>"):
	     * its lines joined, without the comments, up to the line that
	     * closes the last '<' */
	    const char *l = eol, *ls, *le;
	    int more = 1;

	    joined.len = 0;
	    StrAdd(&joined, args, alen);
	    while (*l != '\0' && *l != '\n') {
		l++;
	    }
	    while (more && *l == '\n') {
		ls = l + 1;
		/* (Esp's '|' ends a line as well: "<a,\n b>|\n c") */
		for (le = ls; *le != '\0' && *le != '\n' && *le != ';' &&
			 *le != '|'; le++) {
		}
		StrAdd(&joined, " ", 1);
		StrAdd(&joined, ls, le - ls);
		more = AngleDepth(joined.text, joined.len) > 0;
		eol = le;
		for (l = le; *l != '\0' && *l != '\n'; l++) {
		}
	    }
	    args = joined.text;
	    alen = joined.len;
	    while (alen > 0 && isspace((unsigned char)args[alen - 1])) {
		alen--;
	    }
	}
	lastComma = alen > 0 && args[alen - 1] == ',';
	if (lastComma) {
	    /* (the comma goes between this line's data and the next's) */
	    alen--;
	    while (alen > 0 && isspace((unsigned char)args[alen - 1])) {
		alen--;
	    }
	}
	if (wlen > 0 && (WordIs(word, wlen, "if") || WordIs(word, wlen, "elif") ||
			 WordIs(word, wlen, "else") ||
			 WordIs(word, wlen, "endif"))) {
	    /* a condition of Esp (cpp's #if is uicpp's) */
	    if (WordIs(word, wlen, "if")) {
		if (ncond == 32) {
		    espDataError = "uic -g: conditions too deep in the data";
		} else {
		    cond[ncond++] = skip ? 2 : EspCondition(args, alen);
		}
	    } else if (ncond == 0) {
		espDataError = "uic -g: an elif, else or endif without if";
	    } else if (WordIs(word, wlen, "endif")) {
		ncond--;
	    } else if (cond[ncond - 1] == 1) {
		cond[ncond - 1] = 2;
	    } else if (cond[ncond - 1] == 0) {
		cond[ncond - 1] = WordIs(word, wlen, "else") ? 1 :
		    EspCondition(args, alen);
	    }
	    for (skip = 0, i = 0; i < ncond; i++) {
		if (cond[i] != 1) {
		    skip = 1;
		}
	    }
	    lastWord = NULL;
	    wlen = 0;
	} else if (skip) {
	    lastWord = NULL;
	    wlen = 0;
	}
	if (bytes && wlen > 0 && alen >= 5 && WordIs(args, 5, "label") &&
	    (alen == 5 || isspace((unsigned char)args[5]))) {
	    /* X label byte: the bytes before it */
	    if (EspLabel(word, wlen) >= 0) {
		espDataError = "uic -g: a label twice in a gstring";
	    } else if (espNumLabels == ESP_MAX_LABELS) {
		espDataError = "uic -g: too many labels in a gstring";
	    } else {
		espLabels[espNumLabels].name = malloc(wlen + 1);
		memcpy(espLabels[espNumLabels].name, word, wlen);
		espLabels[espNumLabels].name[wlen] = '\0';
		espLabels[espNumLabels].part = part;
		espLabels[espNumLabels].off = off;
		espNumLabels++;
	    }
	    lastWord = NULL;
	    wlen = 0;
	}
	if (wlen > 0) {
	    int	isChar = WordIs(word, wlen, "char") ||
			 WordIs(word, wlen, "wchar") ||
			 WordIs(word, wlen, "tchar");	/* TCHAR: SBCS */
	    int	isChunk = WordIs(word, wlen, "lptr") ||
			  WordIs(word, wlen, "nptr");
	    int	isOptr = WordIs(word, wlen, "optr") ||
			 WordIs(word, wlen, "i_optr") ||
			 WordIs(word, wlen, "un_optr");
	    int	isClass = WordIs(word, wlen, "un_dd") ||
			  WordIs(word, wlen, "fptr");
	    int isPlain = WordIs(word, wlen, "byte") ||
			  WordIs(word, wlen, "word") ||
			  WordIs(word, wlen, "dword") ||
			  WordIs(word, wlen, "sbyte") ||
			  WordIs(word, wlen, "sword") ||
			  WordIs(word, wlen, "sdword") ||
			  WordIs(word, wlen, "db") ||
			  WordIs(word, wlen, "dw") ||
			  WordIs(word, wlen, "dd");

	    int width = (WordIs(word, wlen, "word") ||
			 WordIs(word, wlen, "sword") ||
			 WordIs(word, wlen, "dw")) ? 2 :
			(WordIs(word, wlen, "dword") ||
			 WordIs(word, wlen, "sdword") ||
			 WordIs(word, wlen, "dd")) ? 4 : 1;

	    if (bytes && WordIs(word, wlen, "gsbeginstring")) {
		/* nothing */
	    } else if (bytes && (WordIs(word, wlen, "gsdrawtextatcp") ||
				 WordIs(word, wlen, "gsdrawtext"))) {
		/* GSDrawText x, y, <text> / GSDrawTextAtCP <text>: goc
		 * has the macro with the coordinates, the text follows
		 * as a string */
		const char *t = args, *e = args + alen;
		int i;

		if (wlen == 10) {	/* (GSDrawText: past "x, y,") */
		    for (i = 0; i < 2 && t < e; t++) {
			if (*t == ',') {
			    i++;
			}
		    }
		}
		if (n++ > 0) {
		    StrAdd(&s, ",\n\t", 3);
		}
		StrAdd(&s, word, wlen);
		StrAdd(&s, "(", 1);
		if (wlen == 10 && t > args) {
		    EspExprTo(&s, args, t - 1 - args);
		}
		StrAdd(&s, "),\n\t\"", 5);
		while (t < e && isspace((unsigned char)*t)) {
		    t++;
		}
		while (e > t && isspace((unsigned char)e[-1])) {
		    e--;
		}
		if (t < e && *t == '<' && e[-1] == '>') {
		    t++, e--;
		}
		for (; t < e; t++) {
		    if (*t == '"' || *t == '\\') {
			StrAdd(&s, "\\", 1);
		    }
		    StrAdd(&s, t, 1);
		}
		StrAdd(&s, "\"", 1);
	    } else if (bytes && !(isChar || isChunk || isOptr || isClass ||
				  isPlain) &&
		       strncmp(word, "GS", 2) != 0 &&
		       !(wlen == 6 && strncmp(word, "Bitmap", 6) == 0) &&
		       alen > 0 && *args == '<') {
		/* structures (<Type> <values>[, <values>...], over more
		 * lines too): GOC_<Type>(values) each */
		const char *q = args, *e = args + alen;

		while (q < e) {
		    const char *op = q;
		    int		olen, d = 0, i;
		    Str		a = {NULL, 0, 0};

		    for (; q < e; q++) {
			if (*q == '<') {
			    d++;
			} else if (*q == '>') {
			    d--;
			} else if (*q == ',' && d == 0) {
			    break;
			}
		    }
		    olen = q - op;
		    if (q < e) {
			q++;
		    }
		    while (olen > 0 && isspace((unsigned char)*op)) {
			op++, olen--;
		    }
		    while (olen > 0 && isspace((unsigned char)op[olen - 1])) {
			olen--;
		    }
		    if (olen == 0) {
			continue;
		    }
		    /* the structures of gstring.h whose bytes are known
		     * (GOC_CBitmap: a Bitmap and 7 words; GOC_RGBValue: 3
		     * bytes), else the bytes are counted anew */
		    if (wlen == 7 && strncmp(word, "CBitmap", 7) == 0) {
			off += 20;
		    } else if (wlen == 8 && strncmp(word, "RGBValue", 8) == 0) {
			off += 3;
		    } else {
			part++, off = 0;
		    }
		    if (n++ > 0) {
			StrAdd(&s, ",\n\t", 3);
		    }
		    StrAdd(&s, "GOC_", 4);
		    StrAdd(&s, word, wlen);
		    StrAdd(&s, "(", 1);
		    StrAdd(&a, "", 0);
		    espDataMacro = 1;
		    EspExprTo(&a, op, olen);
		    espDataMacro = 0;
		    /* (a structure's values are the macro's arguments) */
		    for (i = 0; i < a.len; i++) {
			if (a.text[i] == '{' || a.text[i] == '}') {
			    a.text[i] = ' ';
			}
		    }
		    StrAdd(&s, a.text, a.len);
		    free(a.text);
		    StrAdd(&s, ")", 1);
		}
	    } else if (bytes && !(isChar || isChunk || isOptr || isClass ||
				  isPlain)) {
		/* a macro of gstring.h */
		Str a = {NULL, 0, 0};
		int i;

		if (wlen == 6 && strncmp(word, "Bitmap", 6) == 0) {
		    off += 6;	/* (Bitmap: 2 words, 2 bytes) */
		} else {
		    part++, off = 0;
		}

		if (n++ > 0) {
		    StrAdd(&s, ",\n\t", 3);
		}
		if (strncmp(word, "GS", 2) != 0 &&
		    !(wlen == 6 && strncmp(word, "Bitmap", 6) == 0)) {
		    StrAdd(&s, "GOC_", 4);
		}
		StrAdd(&s, word, wlen);
		StrAdd(&s, "(", 1);
		StrAdd(&a, "", 0);
		espDataMacro = 1;
		EspExprTo(&a, args, alen);
		espDataMacro = 0;
		if (wlen > 7 && strncmp(word, "GS", 2) == 0 &&
		    strncmp(word + wlen - 7, "Pattern", 7) == 0 &&
		    memchr(a.text, ',', a.len) != NULL) {
		    /* GSSet<X>Pattern <<type, data>>: GOC_PATTERN takes
		     * the GraphicPattern as a word, the type in its low
		     * byte */
		    Str	 w = {NULL, 0, 0};
		    char *c;

		    for (i = 0; i < a.len; i++) {
			if (a.text[i] == '{' || a.text[i] == '}') {
			    a.text[i] = ' ';
			}
		    }
		    c = memchr(a.text, ',', a.len);
		    StrAdd(&w, "(", 1);
		    StrAdd(&w, a.text, c - a.text);
		    StrAdd(&w, ") | ((", 6);
		    StrAdd(&w, c + 1, a.len - (c + 1 - a.text));
		    StrAdd(&w, ") << 8)", 7);
		    free(a.text);
		    a = w;
		}
		for (i = 0; i < a.len; i++) {
		    /* <x> or <(x)>: a value of its own, wherever it is
		     * among the arguments */
		    int j;

		    if (a.text[i] != '{') {
			continue;
		    }
		    for (j = i + 1; j < a.len && a.text[j] != '}' &&
				    a.text[j] != '{' && a.text[j] != ','; j++) {
		    }
		    if (j < a.len && a.text[j] == '}') {
			a.text[i] = ' ';
			a.text[j] = ' ';
		    }
		}
		if (strncmp(word, "GS", 2) != 0) {
		    /* (a structure's values are the macro's arguments) */
		    for (i = 0; i < a.len; i++) {
			if (a.text[i] == '{' || a.text[i] == '}') {
			    a.text[i] = ' ';
			}
		    }
		}
		if (WordIs(word, wlen, "gssetfont")) {
		    /* GSSetFont id, size, fraction (Esp's WBFixed as two
		     * values): gstring.h takes the size as one number */
		    char *c1 = memchr(a.text, ',', a.len);
		    char *c2 = c1 ? memchr(c1 + 1, ',',
					   a.len - (c1 + 1 - a.text)) : NULL;

		    if (c2) {
			Str w = {NULL, 0, 0};

			StrAdd(&w, a.text, c1 + 1 - a.text);
			StrAdd(&w, " (", 2);
			StrAdd(&w, c1 + 1, c2 - (c1 + 1));
			StrAdd(&w, ") + (", 5);
			StrAdd(&w, c2 + 1, a.len - (c2 + 1 - a.text));
			StrAdd(&w, ") / 256.0", 9);
			free(a.text);
			a = w;
		    }
		}
		StrAdd(&s, a.text, a.len);
		if (WordIs(word, wlen, "gssetlinestyle") &&
		    memchr(a.text, ',', a.len) == NULL) {
		    /* (Esp's GSSetLineStyle style: the index left 0) */
		    StrAdd(&s, ", 0", 3);
		}
		free(a.text);
		StrAdd(&s, ")", 1);
	    } else if (!(isChar || isChunk || isOptr || isClass || isPlain)) {
		/* a structure: <Type> <values> */
		if (n++ > 0) {
		    StrAdd(&s, ", ", 2);
		}
		if (WordIs(word, wlen, "specwidth") ||
		    WordIs(word, wlen, "specheight") ||
		    WordIs(word, wlen, "specsizespec") ||
		    WordIs(word, wlen, "specchildcount")) {
		    /* a record that is a word in C: its fields or'ed */
		    const char *a = args, *e = args + alen;
		    int	       parts = 0;

		    if (a < e && *a == '<') {
			a++;
		    }
		    if (e > a && e[-1] == '>') {
			e--;
		    }
		    StrAdd(&s, "(", 1);
		    while (a < e) {
			const char *c = a;

			while (c < e && *c != ',') {
			    c++;
			}
			while (a < c && isspace((unsigned char)*a)) {
			    a++;
			}
			if (a < c) {
			    if (parts++ > 0) {
				StrAdd(&s, " | ", 3);
			    }
			    StrAdd(&s, "(", 1);
			    EspExprTo(&s, a, c - a);
			    StrAdd(&s, ")", 1);
			}
			a = c < e ? c + 1 : e;
		    }
		    if (parts == 0) {
			StrAdd(&s, "0", 1);
		    }
		    StrAdd(&s, ")", 1);
		} else if ((WordIs(word, wlen, "keyboardshortcut") ||
			    WordIs(word, wlen, "vistextdefaultcharattr") ||
			    WordIs(word, wlen, "vistextdefaultparaattr") ||
			    WordIs(word, wlen, "tscfeatures")) &&
			   alen > 0) {
		    /* a record that is a word in C, of fields of several
		     * widths: GOC_<Type> puts them together
		     * (GOC_KeyboardShortcut in input.h,
		     * GOC_VisTextDefaultCharAttr and GOC_VisTextDefaultParaAttr in
		     * Objects/Text/tCommon.h,
		     * GOC_TSCFeatures in Objects/Text/tCtrlC.goh) */
		    const char *a = args, *e = args + alen;

		    if (a < e && *a == '<') {
			a++;
		    }
		    if (e > a && e[-1] == '>') {
			e--;
		    }
		    StrAdd(&s, "GOC_", 4);
		    StrAdd(&s, word, wlen);
		    StrAdd(&s, "(", 1);
		    EspExprTo(&s, a, e - a);
		    StrAdd(&s, ")", 1);
		} else if (WordIs(word, wlen, "wwfix") && alen > 0) {
		    /* WWFix 1.5: a WWFixed, { fraction, integer } (the
		     * fraction rounded to 1/65536) */
		    char   num[64];
		    char   wbuf[48];
		    double d;
		    long   v;

		    snprintf(num, sizeof(num), "%.*s", alen < 63 ? alen : 63,
			     args);
		    d = strtod(num, NULL) * 65536.0;
		    v = (long) (d < 0 ? d - 0.5 : d + 0.5);
		    snprintf(wbuf, sizeof(wbuf), "{ %lu, %ld }",
			     (unsigned long) (v & 0xffff), v >> 16);
		    StrAdd(&s, wbuf, -1);
		} else if (alen == 0) {
		    StrAdd(&s, "{0}", 3);
		} else if (WordIs(word, wlen, "genfilepath") &&
			   GfpBackslashPath(args, alen, &s)) {
		    /* GenFilePath <disk, <C_BACKSLASH, "NAME", 0>>: the
		     * path "\NAME" (a character and a string in a
		     * structure of the asm), written by
		     * GfpBackslashPath as {disk, "\\NAME"} */
		} else if (WordIs(word, wlen, "genfilepath") &&
			   GfpDiskOnly(args, alen)) {
		    /* GenFilePath <disk> or <disk,>: the path left empty,
		     * as the asm's default (C would warn of the missing
		     * field) */
		    int start = s.len;
		    const char *comma = memchr(args, ',', alen);

		    if (comma) {
			/* <disk,>: as <disk> */
			Str d = {0};

			StrAdd(&d, args, comma - args);
			if (args[0] == '<') {
			    StrAdd(&d, ">", 1);
			}
			EspExprTo(&s, d.text, d.len);
			free(d.text);
		    } else {
			EspExprTo(&s, args, alen);
		    }
		    if (s.len > start && s.text[s.len - 1] == '}') {
			s.len--;
			StrAdd(&s, ", \"\"}", 5);
		    }
		} else {
		    /* one structure or a list of them (<a>, <b>): each
		     * its own initializer, the commas between them as the
		     * other operands' (a trailing comma continues the data
		     * on the next line) */
		    const char *a = args, *e = args + alen;
		    int	       first = 1;

		    while (a < e) {
			const char *c = a;
			int	   d = 0;
			char	   qc = 0;

			for (; c < e; c++) {
			    if (qc) {
				if (*c == '\\' && c + 1 < e) {
				    c++;
				} else if (*c == qc) {
				    qc = 0;
				}
			    } else if (*c == '"' || *c == '\'') {
				qc = *c;
			    } else if (*c == '<' || *c == '(') {
				d++;
			    } else if (*c == '>' || *c == ')') {
				d--;
			    } else if (*c == ',' && d == 0) {
				break;
			    }
			}
			{
			    const char *b = a, *f = c;

			    while (b < f && isspace((unsigned char)*b)) {
				b++;
			    }
			    while (f > b && isspace((unsigned char)f[-1])) {
				f--;
			    }
			    if (f > b) {
				if (!first) {
				    StrAdd(&s, ", ", 2);
				    n++;
				}
				first = 0;
				EspExprTo(&s, b, f - b);
			    }
			}
			a = c < e ? c + 1 : e;
		    }
		}
	    } else {
		/* the operands, at the commas outside of <>, () and quotes */
		int	afterProcess = 0;

		q = args;
		while (q < args + alen) {
		    const char	*op = q;
		    int	    	olen;

		    for (depth = 0, quote = 0; q < args + alen; q++) {
			if (quote) {
			    if (*q == '\\') {
				q++;
			    } else if (*q == quote) {
				quote = 0;
			    }
			} else if (*q == '"' || *q == '\'') {
			    quote = *q;
			} else if (*q == '<' || *q == '(') {
			    depth++;
			} else if (*q == '>' || *q == ')') {
			    depth--;
			} else if (*q == ',' && depth == 0) {
			    break;
			}
		    }
		    olen = q - op;
		    if (q < args + alen) {
			q++;
		    }
		    while (olen > 0 && isspace((unsigned char)*op)) {
			op++, olen--;
		    }
		    while (olen > 0 && isspace((unsigned char)op[olen - 1])) {
			olen--;
		    }
		    if (olen == 0) {
			continue;
		    }
		    if (isChar && olen == 1 && *op == '0' && n > 0 &&
			s.len > 0 && s.text[s.len - 1] == '"') {
			/* the 0 after a string */
			continue;
		    }
		    if (!bytes && (WordIs(word, wlen, "word") ||
				   WordIs(word, wlen, "dw")) &&
			olen > 12 && strncmp(op, "offset", 6) == 0 &&
			isspace((unsigned char)op[6]) &&
			strncmp(op + olen - 5, "Class", 5) == 0) {
			/* word segment XClass, word offset XClass: the
			 * class's far pointer, one ClassStruct * in C (had
			 * with the segment) */
			continue;
		    }
		    if (!bytes && WordIs(word, wlen, "word") && olen > 7 &&
			strncmp(op, "handle", 6) == 0 &&
			isspace((unsigned char)op[6])) {
			/* word handle X, word offset X: the optr of X (one
			 * optr in C, OptrWordArgs and the like) */
			const char *c = op + 7;

			while (isspace((unsigned char)*c)) {
			    c++;
			}
			if (n++ > 0) {
			    StrAdd(&s, ", ", 2);
			}
			StrAdd(&s, "@", 1);
			StrAdd(&s, c, op + olen - c);
			afterHandle = 1;
			afterProcess = 0;
			continue;
		    }
		    if (!bytes && isOptr && olen == 7 &&
			strncmp(op, "process", 7) == 0) {
			/* (UN_OPTR process[, 0]: the geode's process) */
			if (n++ > 0) {
			    StrAdd(&s, ", ", 2);
			}
			StrAdd(&s, "GOCR_PROCESS_OPTR", -1);
			afterProcess = 1;
			continue;
		    }
		    if (afterProcess && olen == 1 && *op == '0') {
			afterProcess = 0;	/* (its chunk) */
			continue;
		    }
		    if (afterHandle && !bytes && olen > 7 &&
			strncmp(op, "offset", 6) == 0 &&
			isspace((unsigned char)op[6])) {
			/* (word handle X, word offset X: had as the optr) */
			afterHandle = 0;
			continue;
		    }
		    afterHandle = 0;
		    afterProcess = 0;
		    if (n++ > 0) {
			StrAdd(&s, ", ", 2);
		    }
		    if (bytes) {
			if (isChunk) {
			    off += 2;
			} else if (isOptr) {
			    off += 8;
			} else if (isChar && olen >= 2 && *op == '"') {
			    off += olen - 2;	/* (near enough: a label
						 * after a string with \ is
						 * not had) */
			} else if (isChar) {
			    off += WordIs(word, wlen, "wchar") ? 2 : 1;
			} else if (isPlain) {
			    off += width;
			} else {
			    part++, off = 0;
			}
		    }
		    if (bytes && (isChunk || isOptr)) {
			if (olen == 1 && *op == '0') {
			    StrAdd(&s, isChunk ? "0, 0" :
				   "0, 0, 0, 0, 0, 0, 0, 0", -1);
			} else {
			    StrAdd(&s, isChunk ? "GOC_WORD(GOCR_SCHUNK(" :
				   "GOC_SOPTR(", -1);
			    StrAdd(&s, op, olen);
			    StrAdd(&s, isChunk ? "))" : ")", -1);
			}
		    } else if (bytes && (isChar || (isPlain && width == 1)) &&
			       olen >= 2 &&
			       (*op == '"' || (isChar && *op == '\'')) &&
			       op[olen - 1] == *op) {
			/* (byte "text": Esp's bytes of the characters too,
			 * GeoComm's termcapErr) */
			/* a string ("" or Esp's ''), character by character */
			int m = StrAddChars(&s, op + 1, olen - 2);

			if (!isChar) {
			    off += olen - 3;	/* (one counted above) */
			}

			if (m == 0) {
			    n--;
			    if (s.len >= 2 && n > 0) {
				s.len -= 2;	/* (the ", ") */
				s.text[s.len] = '\0';
			    }
			}
		    } else if (!bytes && isChar && olen > 3 && *op == '\'' &&
			       op[olen - 1] == '\'' &&
			       memchr(op + 1, '"', olen - 2) == NULL &&
			       memchr(op + 1, '\'', olen - 2) == NULL) {
			/* char 'text': Esp's string as "text" (goc takes no
			 * braced list for a char[] variable) */
			StrAdd(&s, "\"", 1);
			StrAdd(&s, op + 1, olen - 2);
			StrAdd(&s, "\"", 1);
		    } else if (isPlain && width == 1 && olen > 3 &&
			       *op == '\'' && op[olen - 1] == '\'' &&
			       memchr(op + 1, '\'', olen - 2) == NULL &&
			       (op[olen - 2] != '\\' ||
				(olen > 3 && op[olen - 3] == '\\'))) {
			/*
			 * byte 'LAUN': Esp's bytes of the characters; a
			 * C escape (\r, \") one byte, as Esp reads it
			 */
			int m = StrAddChars(&s, op + 1, olen - 2);

			if (bytes) {
			    off += m - 1;	/* (one counted above) */
			}
		    } else if (bytes && isPlain && width == 2 &&
			       ChunkSym(op, olen) != NullSymbol) {
			/* (a word that names a chunk is its handle, as
			 * "offset X": BigCalc's "word CarMilageDescription") */
			StrAdd(&s, "GOC_WORD(OptrToChunk(@", -1);
			StrAdd(&s, op, olen);
			StrAdd(&s, "))", 2);
		    } else if (bytes && isPlain && width > 1) {
			StrAdd(&s, width == 2 ? "GOC_WORD(" : "GOC_SDW(", -1);
			EspExprTo(&s, op, olen);
			StrAdd(&s, ")", 1);
		    } else if (isChunk || (isOptr && ChunkSym(op, olen)) ||
			       (WordIs(word, wlen, "word") &&
				ChunkSym(op, olen))) {
			/* (a word that names a chunk is its handle) */
			int ch = isChunk || !isOptr;

			if (ch && olen > 7 && strncmp(op, "offset", 6) == 0 &&
			    isspace((unsigned char)op[6])) {
			    /* (lptr offset X: the chunk X) */
			    op += 7, olen -= 7;
			    while (olen > 0 && isspace((unsigned char)*op)) {
				op++, olen--;
			    }
			}
			if (olen == 1 && *op == '0') {
			    StrAdd(&s, "0", 1);
			} else {
			    StrAdd(&s, ch ? "OptrToChunk(@" : "@", -1);
			    StrAdd(&s, op, olen);
			    if (ch) {
				StrAdd(&s, ")", 1);
			    }
			}
		    } else if (isClass && olen > 5 &&
			       strncmp(op + olen - 5, "Class", 5) == 0) {
			StrAdd(&s, "(ClassStruct *) &", -1);
			StrAdd(&s, op, olen);
		    } else if (!bytes && (WordIs(word, wlen, "word") ||
					  WordIs(word, wlen, "dw")) &&
			       olen > 13 && strncmp(op, "segment", 7) == 0 &&
			       isspace((unsigned char)op[7]) &&
			       strncmp(op + olen - 5, "Class", 5) == 0) {
			const char *c = op + 8;

			while (isspace((unsigned char)*c)) {
			    c++;
			}
			StrAdd(&s, "(ClassStruct *) &", -1);
			StrAdd(&s, c, op + olen - c);
		    } else if (!bytes && olen == 4 && op[0] == '\'' &&
			       op[3] == '\'' && op[1] != '\\' &&
			       op[1] != '\'' && op[2] != '\'') {
			/* a word of two characters: Esp stores them as a
			 * string, the first in the low byte (C's 'XY' has
			 * it in the high one) */
			StrAdd(&s, "('", 2);
			StrAdd(&s, op + 1, 1);
			StrAdd(&s, "' | '", 5);
			StrAdd(&s, op + 2, 1);
			StrAdd(&s, "' << 8)", 7);
		    } else {
			EspExprTo(&s, op, olen);
		    }
		}
	    }
	}
	p = eol;
	if (*p == '|') {
	    p++;
	} else {
	    while (*p != '\0' && *p != '\n') {
		p++;
	    }
	}
    }
    if (ncond != 0) {
	espDataError = "uic -g: an if without endif in the data";
    }
    free(joined.text);
    free(included);
    *count = n;
    return espNumLabels > 0 ? EspLabels(s.text) : s.text;
}

static int AllBraced(const char *c);

/*
 * Whether c has a comma outside of braces, parentheses and quotes
 */
static int
TopLevelComma(const char *c)
{
    int	 d = 0;
    char q = 0;

    for (; *c != '\0'; c++) {
	if (q) {
	    if (*c == '\\' && c[1] != '\0') {
		c++;
	    } else if (*c == q) {
		q = 0;
	    }
	} else if (*c == '"' || *c == '\'') {
	    q = *c;
	} else if (*c == '{' || *c == '(') {
	    d++;
	} else if (*c == '}' || *c == ')') {
	    d--;
	} else if (*c == ',' && d == 0) {
	    return 1;
	}
    }
    return 0;
}

/*
 * The name of the .ui component the instance variable written next is the
 * variable of (NULL: none to check: a static component, one that is part
 * of a structure, or the second variable of a component)
 */
static const char *curCompName;
static char curCompBuf[300];

/*
 * The name of an instance variable for goc: by its position, and by the
 * name of its component where there is one: goc checks that the variable
 * at that position is the one of that name (the .goh orders its variables
 * as the .ui its components, or the values go to the wrong variables)
 */
static void
OutputFieldName(Symbol *class, int index, int count)
{
    if (curCompName != NULL) {
	Output("    __uic_%d_%d_%sClass__%s = ", index, count, class->name,
	       curCompName);
    } else {
	Output("    __uic_%d_%d_%sClass = ", index, count, class->name);
    }
}

/*
 * The number of instance variables a component stands for
 */
static int
CompFields(Symbol *comp)
{
    return comp->type == ACTION_COMP_SYM ? 2 : 1;
}

/*
 * A word component <x>Frac followed by the word component <x>: the
 * fraction and the integer of a WWFixed, which goc has as one instance
 * variable (GenValue's valueFrac/value: GVLI_value, a WWFixedAsDWord).
 * The pair stands for one field.
 */
static int
IsFracPair(Symbol *comp)
{
    Symbol *next = comp->data.symByteComp.next;
    size_t len = strlen(comp->name);

    return comp->type == WORD_COMP_SYM && len > 4 &&
	strcmp(comp->name + len - 4, "Frac") == 0 && next != NullSymbol &&
	next->type == WORD_COMP_SYM && strlen(next->name) == len - 4 &&
	strncmp(next->name, comp->name, len - 4) == 0;
}

/*
 * The value of a word component of the object: explicit says whether
 * the object (or its class) sets it
 */
static ObjectField *
CompValue(Symbol *comp, Symbol *object, int *explicit)
{
    ObjectField *field;

    for (field = object->data.symObject.firstField;
	 field != NullObjectField; field = field->next) {
	if (field->type == comp) {
	    *explicit = 1;
	    return field;
	}
    }
    field = FindDefault(object->data.symObject.class, comp);
    *explicit = (field != comp->data.symByteComp.defaultValue);
    return field;
}

/*
 * A fraction/integer pair as one WWFixedAsDWord, when the object sets
 * either of the two
 */
static void
OutputFracPair(Symbol *class, Symbol *comp, Symbol *object, int index,
	       int count)
{
    Symbol *intComp = comp->data.symByteComp.next;
    ObjectField *ff, *fi;
    int ef, ei;
    char *cf, *ci;

    ff = CompValue(comp, object, &ef);
    fi = CompValue(intComp, object, &ei);
    if (!ef && !ei) {
	return;
    }
    cf = ff != NullObjectField ? EspExpr(ff->data.fieldByte.value) : NULL;
    ci = fi != NullObjectField ? EspExpr(fi->data.fieldByte.value) : NULL;
    OutputFieldName(class, index, count);
    Output("(((dword) (word) (%s)) << 16) | (word) (%s);\n",
	   ci ? ci : "0", cf ? cf : "0");
    free(cf);
    free(ci);
}

static void
OutputOptrValue(ObjectField *field)
{
    switch (field->data.fieldOptr.type) {
	case OPTR_NULL:
	    Output("NullOptr");
	    break;
	case OPTR_PROCESS:
	    Output("process");
	    break;
	case OPTR_OBJECT:
	    Output("@%s", field->data.fieldOptr.data.obj.dest->name);
	    break;
	case OPTR_STRING:
	case OPTR_STRING_OPTR: {
	    char *c = EspExpr(field->data.fieldOptr.data.proc.extra);

	    Output("(%s)", c);
	    free(c);
	    break;
	}
    }
}

static void
OutputKbdAccelerator(Symbol *object, ObjectField *field)
{
    int	    flags = field->data.fieldKbdAccelerator.flags;
    int	    key = field->data.fieldKbdAccelerator.key;
    char    *name;

    /* (as output.c: a "specificUI;" anywhere in the file allows them
     * all, the file being output after it is parsed) */
    if (field->data.fieldKbdAccelerator.specificUI || specificUI) {
	Output("specificUI ");
    }
    if (flags & M_ALT) {
	Output("alt ");
    }
    if (flags & M_CTRL) {
	Output("control ");
    }
    if (flags & M_SHIFT) {
	Output("shift ");
    }
    switch (key >> 16) {
	case KEY_ALPHA: case KEY_DIGIT: case KEY_PUNCT:
	    if ((key & 0xffff) == '\'' || (key & 0xffff) == '\\') {
		Output("'\\%c'", key & 0xffff);
	    } else {
		Output("'%c'", key & 0xffff);
	    }
	    break;
	default:
	    name = Scan_KbdKeyName(key);
	    if (name == NULL) {
		uicerror(object, "keyboard accelerator: key 0x%x has no name",
			 key);
		name = "SPACE";
	    }
	    Output("%s", name);
	    break;
    }
}

/*
 * Whether the class of a .ui file gives a component a default of its own
 * that C does not know: the class of the .ui is a class of the .goh, whose
 * @instance default has to be the .ui's (a number or a name); the
 * components of the .uih classes are those of the .goh by construction
 */
static int
UiClassDefault(Symbol *class, Symbol *comp, ObjectField *field)
{
    char *c;
    int ok;

    if (!(class->flags & SYM_CLASS_IN_UI) || field == NullObjectField ||
	(comp->type != BYTE_COMP_SYM && comp->type != WORD_COMP_SYM &&
	 comp->type != DWORD_COMP_SYM) || (comp->flags & SYM_STATIC) ||
	field->data.fieldByte.type != NULL ||
	field->data.fieldByte.value == NULL) {
	return 0;
    }
    c = EspExpr(field->data.fieldByte.value);
    ok = c[0] != '\0' && strcmp(c, "0") != 0 &&
	strspn(c, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
	       "0123456789_") == strlen(c);
    free(c);
    return ok;
}

/*
 * The instance data a class gives the object, superclasses first
 */
/*
 * One component of the object as the instance variable at index (of
 * count) of the class
 */
static void
OutputComp(Symbol *class, Symbol *comp, Symbol *object, int index,
	   int count)
{
    ObjectField	*field, *tempField;
    int		explicit = 0;

    field = NullObjectField;
    for (tempField = object->data.symObject.firstField;
	 tempField != NullObjectField; tempField = tempField->next) {
	if (tempField->type == comp) {
	    field = tempField;
	    explicit = 1;
	    break;
	}
    }
    if (field == NullObjectField) {
	field = FindDefault(object->data.symObject.class, comp);
	/* a default of a class counts, the component's own is goc's */
	explicit = (field != comp->data.symByteComp.defaultValue);
	if (!explicit && UiClassDefault(class, comp, field)) {
	    explicit = 1;
	}
    }
    switch (comp->type) {
	case BIT_FIELD_COMP_SYM: {
	    extern int FindBitFieldValue(ObjectField *, Symbol *, Symbol *);
	    int v = FindBitFieldValue(field,
				      object->data.symObject.class, comp);

	    if (object->flags & SYM_HAS_KBD_ACCEL) {
		v |= comp->data.symBitFieldComp.kbdPathMask;
	    }
	    OutputFieldName(class, index, count);
	    Output("0x%x;\n", v);
	    break;
	}
	case ENUM_COMP_SYM:
	    OutputFieldName(class, index, count);
	    Output("%d;\n", field->data.fieldEnum.value);
	    break;
	case BYTE_COMP_SYM: case WORD_COMP_SYM: case DWORD_COMP_SYM:
	case FPTR_COMP_SYM: {
	    char *c;

	    if (!explicit || field == NullObjectField) {
		break;
	    }
	    c = EspExpr(field->data.fieldByte.value);
	    OutputFieldName(class, index, count);
	    if (comp->type != FPTR_COMP_SYM &&
		field->data.fieldByte.type != NULL &&
		(strcmp(field->data.fieldByte.type,
			"VisTextDefaultCharAttr") == 0 ||
		 strcmp(field->data.fieldByte.type,
			"VisTextDefaultParaAttr") == 0 ||
		 strcmp(field->data.fieldByte.type,
			"KeyboardShortcut") == 0)) {
		/* a record that is a word in C (VisText's charAttrRuns
		 * as ( "VisTextDefaultCharAttr" ) { ... }): GOC_<Type>
		 * puts its fields together, as in EspData */
		Output("GOC_%s(%s);\n", field->data.fieldByte.type, c);
	    } else if (comp->type != FPTR_COMP_SYM &&
		field->data.fieldByte.type != NULL) {
		Output("{ %s };\n", c);
	    } else if (comp->type == FPTR_COMP_SYM && strlen(c) > 5 &&
		       strcmp(c + strlen(c) - 5, "Class") == 0 &&
		       strspn(c, "abcdefghijklmnopqrstuvwxyz"
			      "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") ==
		       strlen(c)) {
		/* a class (VisBitmapToolItem's toolClass): its address */
		Output("&%s;\n", c);
	    } else if (comp->type == DWORD_COMP_SYM && isdigit((unsigned char) c[0])) {
		/* a number for a dword, which may be an optr in C
		 * (TextRuler's tabControl): goc takes an optr's value
		 * only as @<object>, a name or (<expression>) */
		Output("(%s);\n", c);
	    } else if (comp->type == WORD_COMP_SYM &&
		       ChunkSym(c, strlen(c)) != NullSymbol) {
		/* a word that names a chunk is its handle (VisText's
		 * paraAttrRuns = ParaAttrRuns) */
		Output("OptrToChunk(@%s);\n", c);
	    } else {
		Output("%s;\n", c);
	    }
	    free(c);
	    break;
	}
	case TYPE_COMP_SYM: {
	    char *c;

	    if (!explicit || field == NullObjectField ||
		field->data.fieldType.value[0] == '\0') {
		break;
	    }
	    c = EspExpr(field->data.fieldType.value);
	    OutputFieldName(class, index, count);
	    {
		/* the value is inside the type's <>: several structures
		 * ("a, b>, <c, d", Clock's VHCI_colors) are an array of
		 * them, in braces of its own */
		char *t = malloc(strlen(c) + 5);

		sprintf(t, "{ %s }", c);
		if (AllBraced(t) && TopLevelComma(t)) {
		    Output("{ %s };\n", t);
		} else {
		    Output("%s;\n", t);
		}
		free(t);
	    }
	    free(c);
	    break;
	}
	case COMPOSITE_COMP_SYM: {
	    Symbol *child;
	    ObjectField *link;
	    Symbol *linkComp = comp->data.symCompositeComp.linkSym;
	    int n = 0;

	    if (field == NullObjectField ||
		field->data.fieldComposite.firstChild == NullSymbol) {
		break;
	    }
	    OutputFieldName(class, index, count);
	    /* the children: along the links, to the one back up */
	    for (child = field->data.fieldComposite.firstChild;
		 child != NullSymbol && child != object; ) {
		Output("%s@%s", n++ ? ",\n\t" : "", child->name);
		for (link = child->data.symObject.firstField;
		     link != NullObjectField; link = link->next) {
		    if (link->type == linkComp) {
			break;
		    }
		}
		if (link == NullObjectField ||
		    link->data.fieldLink.isParentLink) {
		    break;
		}
		child = link->data.fieldLink.link;
	    }
	    Output(";\n");
	    break;
	}
	case LINK_COMP_SYM:
	    /* (goc links the children of a composite itself) */
	    break;
	case VIS_MONIKER_COMP_SYM:
	    if (field == NullObjectField ||
		field->data.fieldVisMoniker.moniker == NullSymbol) {
		break;
	    }
	    OutputFieldName(class, index, count);
	    if (field->data.fieldVisMoniker.moniker->flags &
		SYM_GOC_INLINE) {
		OutputGocVisMonikerDef(
			    field->data.fieldVisMoniker.moniker);
	    } else {
		Output("%s;\n",
		       field->data.fieldVisMoniker.moniker->name);
	    }
	    break;
	case KBD_ACCELERATOR_COMP_SYM:
	    if (field == NullObjectField) {
		break;
	    }
	    OutputFieldName(class, index, count);
	    if (strcmp(class->name, "Gen") != 0) {
		/* the accelerator of a class of its own (Calculator's
		 * extraAccelerator1): goc has "specificUI '7'" only for
		 * Gen's kbdAccelerator, here is the KeyboardShortcut word */
		char *error;
		int w = CheckShortcut(field->data.fieldKbdAccelerator.flags,
				field->data.fieldKbdAccelerator.key >> 16,
				field->data.fieldKbdAccelerator.key & 0xffff,
				field->data.fieldKbdAccelerator.specificUI |
				    specificUI, &error);

		if (w == 0) {
		    uicerror(object, error);
		}
		Output("0x%04x;\n", w);
		break;
	    }
	    OutputKbdAccelerator(object, field);
	    Output(";\n");
	    break;
	case OPTR_COMP_SYM:
	    if (!explicit || field == NullObjectField ||
		field->data.fieldOptr.type == OPTR_NULL) {
		break;
	    }
	    OutputFieldName(class, index, count);
	    OutputOptrValue(field);
	    Output(";\n");
	    break;
	case ACTION_COMP_SYM:
	    if (!explicit || field == NullObjectField) {
		break;
	    }
	    if (field->data.fieldAction.type != OPTR_NULL) {
		OutputFieldName(class, index, count);
		OutputOptrValue(field);
		Output(";\n");
	    }
	    if (field->data.fieldAction.method != NullSymbol) {
		OutputFieldName(class, index + 1, count);
		Output("%s;\n", field->data.fieldAction.method->name);
	    }
	    break;
	case NPTR_COMP_SYM:
	    if (field == NullObjectField ||
		field->data.fieldNptr.target == NullSymbol) {
		break;
	    }
	    OutputFieldName(class, index, count);
	    Output("OptrToChunk(@%s);\n",
		   field->data.fieldNptr.target->name);
	    break;
	case HPTR_COMP_SYM: {
	    Symbol  	*target;
	    const char	*cp;

	    if (field == NullObjectField ||
		field->data.fieldHptr.target == NullSymbol) {
		break;
	    }
	    /* the resource's handle, unrelocated: its number from the .gp
	     * file (GOCR_RES_<NAME>, Tools/gpres) or the process; the class
	     * relocates the variable (@reloc <var>, handle) */
	    target = field->data.fieldHptr.target;
	    OutputFieldName(class, index, count);
	    if (target == processResource) {
		Output("GOCR_UNRELOC_HPTR(GOCR_PROCESS_RES);\n");
	    } else {
		Output("GOCR_UNRELOC_HPTR(GOCR_RES_");
		for (cp = target->name; *cp != '\0'; cp++) {
		    Output("%c", toupper((unsigned char) *cp));
		}
		Output(");\n");
	    }
	    break;
	}
	case VARIANT_PTR_SYM:
	    /* (goc resolves the variant superclass) */
	    break;
	case STRUCTURE_COMP_SYM:
	    /* the class's default is goc's (ColorSelector's color,
	     * VisText's washColor); a value of the object: an initializer
	     * of the structure's components in order, each the object's
	     * value or the component's default (byte, word, dword and bit
	     * field components only, as ColorQuad's) */
	    if (explicit && field != NullObjectField) {
		Symbol *stype = comp->data.symStructureComp.structureType;
		Symbol *sf;
		ObjectField *of, *tf;
		int first = 1;

		for (sf = stype->data.symStructure.firstField;
		     sf != NullSymbol; sf = sf->data.symByteComp.next) {
		    if (sf->type != BYTE_COMP_SYM &&
			sf->type != WORD_COMP_SYM &&
			sf->type != DWORD_COMP_SYM &&
			sf->type != BIT_FIELD_COMP_SYM) {
			uicerror(object, "uic -g: component <%s> of %s: a "
				 "structure of other than byte, word, "
				 "dword and bit field components is not "
				 "written as goc yet", comp->name, class->name);
			return;
		    }
		}
		OutputFieldName(class, index, count);
		Output("{");
		for (sf = stype->data.symStructure.firstField;
		     sf != NullSymbol; sf = sf->data.symByteComp.next) {
		    of = NullObjectField;
		    if (!(sf->flags & SYM_STATIC)) {
			for (tf = field->data.fieldStructure.firstValue;
			     tf != NullObjectField; tf = tf->next) {
			    if (tf->type == sf) {
				of = tf;
			    }
			}
		    }
		    if (of == NullObjectField) {
			of = sf->data.symByteComp.defaultValue;
		    }
		    if (sf->type == BIT_FIELD_COMP_SYM) {
			ObjectField *d = sf->data.symByteComp.defaultValue;
			int v = d != NullObjectField ?
			    d->data.fieldBitField.value : 0;

			if (of != NullObjectField && of != d) {
			    if (of->data.fieldBitField.modifiesDefault) {
				v &= ~of->data.fieldBitField.maskOut;
				v |= of->data.fieldBitField.value;
			    } else {
				v = of->data.fieldBitField.value;
			    }
			}
			Output("%s 0x%x", first ? "" : ",", v);
			first = 0;
			continue;
		    }
		    Output("%s %s", first ? "" : ",",
			   of != NullObjectField &&
			   of->data.fieldByte.value != NULL ?
			   EspExpr(of->data.fieldByte.value) : "0");
		    first = 0;
		}
		Output(" };\n");
	    }
	    break;
	case HINT_COMP_SYM:
	    /* (variable data, see OutputVarData) */
	    break;
	default:
	    uicerror(object, "uic -g: component <%s> of %s is of a kind "
		     "that is not written as goc yet",
		     comp->name, class->name);
	    break;
    }
}

/*
 * Classes whose instance variables in C are not the components of the
 * .uih file one by one: each C variable (in order) as the components
 * it is made of, a structure of several of them written { a, b, ... }
 * with the defaults of those the object does not set ("" a variable
 * no component stands for).  A component of the class that is not
 * here (and not static) must not be set.
 */
typedef struct {
    const char	*class;
    const char	*fields[40];
} CompMap;

static const CompMap compMaps[] = {
    { "Vis", { "left top right bottom", "typeFlags", "attr", "optFlags",
	       "visGeoAttrs", "visSpecAttr", "visLink", NULL } },
    { "GenView", { "originX originY", "docLeft docTop docRight docBottom",
		   "horizIncrement vertIncrement", "scaleX scaleY",
		   "backColorR backColorFlags backColorG backColorB",
		   "viewAttributes", "horizAttributes", "vertAttributes",
		   "inkType", "output", "horizLink", "vertLink", NULL } },
    { "VisContent", { "view", "portGWin", "viewHeight", "viewWidth",
		      "contentAttrs", "", "", "prePassiveMouseGrabList", "",
		      "", "postPassiveMouseGrabList", "", "", "", "", "",
		      "", NULL } },
    /* (PCI_docSizeInfo: a PageSizeReport, its margins flat: only for
     * an object that sets none of them, or C warns of the braces) */
    { "PrintControl", { "printAttributes", "fromPage", "toPage",
			"firstPage", "lastPage", "defaultPrinter",
			"docWidth docHeight docLayout marginLeft marginTop "
			"marginRight marginBottom", "printOutput",
			"docNameOutput", NULL } },
    /* (VTI_cursorPos and VTI_height are two components each) */
    { "VisText", { "text", "charAttrRuns", "paraAttrRuns", "vmFile", "",
		   "storage", "features", "states", "", "", "", "", "",
		   "selectStart", "selectEnd", "", "", "", "", "", "", "",
		   "", "lrMargin", "tbMargin", "washColor", "maxLength",
		   "filters", "output", "", "", "", "", NULL } },
    /* (VLTI_draftRegionSize: an XYSize) */
    { "VisLargeText", { "regionArray", "displayMode", "regionSpacing",
			"draftRegionWidth draftRegionHeight", "totalHeight",
			"displayModeWidth", "flags", "attrs", NULL } },
    { "VisRuler", { "rulerAttrs", "type", "constrainStrategy",
		    "minIncrement", "scale", "origin", "referenceX referenceY",
		    "mouseMark", "gWin", "slaveRuler", "gridX gridY",
		    "vector", "guideArray", "guideInfluence", "desiredSize",
		    "reserved", "invalOD", "transformGState", NULL } },
    { "RulerShowControl", { "rulerAttrs", "gcnManuf gcnType", "message",
			    NULL } },
    { "GenDocumentControl", { "documentTokenChars documentTokenID",
			      "selectorType", "dcAttributes", "features",
			      "docAttrs", "docType", "docFileHandle",
			      "emptyExists", "defaultExists",
			      "enableDisableList", "openGroup", "importGroup",
			      "useTemplateGroup", "saveAsGroup", "exportGroup",
			      "dialogGroup", "userLevelDialog", "noNameText",
			      "defaultFile", "templateDir", "appDC",
			      "targetDocName", "dialogNewText",
			      "dialogTemplateText", "dialogOpenDefaultText",
			      "dialogImportText", "dialogOpenText",
			      "dialogUserLevelText", "dialogNewMoniker",
			      "dialogTemplateMoniker",
			      "dialogOpenDefaultMoniker", "dialogImportMoniker",
			      "dialogOpenMoniker", "dialogUserLevelMoniker",
			      NULL } },
    /* (PTLI_tocInfo: a TocCategoryStruct, the token chars and the two
     * static dwords of the .uih) */
    { "PrefTocList", { "tocFlags", "tokenChars 0 0", NULL } },
    /* (STAI_windowRect: a Rectangle, the .ui has four words and two
     * chunk words more than the C class) */
    { "StringApplication", { "speed", "numLines", "numCurves",
			     "eraseMethod", "colorSelection", "pauseTime",
			     "", "", "", "", "", "", "", "", "", "",
			     NULL } },
    /* (VBI_gStateStuff: the four colors and width, one structure; VBI_visText only with BITMAP_TEXT, which the .uih has too) */
    { "VisBitmap", { "undoFlags", "vmFile", "mainKit", "backupKit",
		     "editingKit", "areaColor lineColor backColor lineWidth",
		     "screenGStateHandle", "transferGString",
		     "transferGStringPos", "transferBitmap",
		     "transferBitmapPos", "lastEdit", "backupThreadHandle",
		     "tool", "mouseGrab", "antTimer",
		     "antMaskOffset", "bitmapToVisHOffset",
		     "bitmapToVisVOffset", "bmFormat", "xResolution",
		     "yResolution", "finishEditingOD", "finishEditingMsg",
		     "fatbits", "fatbitsWindow", "undoDepth", "nUndoActions",
		     NULL } },
    { "GrObjBody", { "boundsLeft boundsTop boundsRight boundsBottom", "",
		     "", "", "", "", "", "", "", "defaultOptions", "", "",
		     "bodyFlags", "drawFlags", "fileStatus", "", "head", "oam",
		     "ruler", "", "desiredHandleSize", "", "", "", "", "", "",
		     "", "", "", "", "", "", NULL } },
};

static Symbol *
MapComp(Symbol *class, const char *name, int len)
{
    Symbol *comp;

    for (comp = class->data.symClass.componentPtr; comp != NullSymbol;
	 comp = comp->data.symByteComp.next) {
	if (!(comp->flags & SYM_STATIC) && (int) strlen(comp->name) == len &&
	    strncmp(comp->name, name, len) == 0) {
	    return comp;
	}
    }
    return NullSymbol;
}

/* a member of a structure: its value (the default if not set) */
static void
OutputMember(Symbol *class, Symbol *comp, Symbol *object)
{
    int explicit;
    ObjectField *field = CompValue(comp, object, &explicit);
    char *c;

    switch (comp->type) {
	case BYTE_COMP_SYM: case WORD_COMP_SYM: case DWORD_COMP_SYM:
	    c = field != NullObjectField ?
		EspExpr(field->data.fieldByte.value) : NULL;
	    if (c != NULL && strchr(c, ',') != NULL) {
		/* bytes (GeodeToken's chars): an array */
		Output("{ %s }", c);
	    } else {
		Output("%s", c ? c : "0");
	    }
	    free(c);
	    break;
	case TYPE_COMP_SYM:
	    c = field != NullObjectField &&
		field->data.fieldType.value[0] != '\0' ?
		EspExpr(field->data.fieldType.value) : NULL;
	    Output("{ %s }", c ? c : "0");
	    free(c);
	    break;
	default:
	    uicerror(object, "uic -g: component <%s> of %s is of a kind "
		     "that is not written as part of a structure",
		     comp->name, class->name);
	    Output("0");
	    break;
    }
}

/*
 * The instance data of a class of compMaps; FALSE if the class is not
 * one of them
 */
static int
OutputMappedClassData(Symbol *class, Symbol *object)
{
    const CompMap *m = NULL;
    Symbol *comp;
    ObjectField *f;
    int i, count;

    for (i = 0; i < (int) (sizeof(compMaps) / sizeof(compMaps[0])); i++) {
	if (strcmp(compMaps[i].class, class->name) == 0) {
	    m = &compMaps[i];
	}
    }
    if (m == NULL) {
	return 0;
    }
    for (count = 0; m->fields[count] != NULL; count++) {
    }
    /* a component the map does not have must not be set */
    for (f = object->data.symObject.firstField; f != NullObjectField;
	 f = f->next) {
	for (comp = class->data.symClass.componentPtr; comp != NullSymbol;
	     comp = comp->data.symByteComp.next) {
	    if (comp == f->type) {
		break;
	    }
	}
	if (comp == NullSymbol || comp->type == HINT_COMP_SYM ||
	    comp->type == VARIANT_PTR_SYM) {
	    continue;
	}
	for (i = 0; i < count; i++) {
	    const char *s = m->fields[i];
	    int len = (int) strlen(comp->name);

	    while (*s != '\0') {
		int l = (int) strcspn(s, " ");

		if (l == len && strncmp(s, comp->name, l) == 0) {
		    break;
		}
		s += l;
		s += strspn(s, " ");
	    }
	    if (*s != '\0') {
		break;
	    }
	}
	if (i == count) {
	    uicerror(object, "uic -g: component <%s> of %s has no instance "
		     "variable in C", comp->name, class->name);
	}
    }
    for (i = 0; i < count; i++) {
	const char *s = m->fields[i];
	Symbol *members[8];
	int n = 0, any = 0, j;

	while (*s != '\0' && n < 8) {
	    int l = (int) strcspn(s, " ");

	    if (l == 1 && *s == '0') {
		/* "0": a member no component stands for (PrefTocList's
		 * TCS_files and TCS_devices: static components) */
		members[n++] = NullSymbol;
		s += l;
		s += strspn(s, " ");
		continue;
	    }
	    members[n] = MapComp(class, s, l);
	    if (members[n] == NullSymbol) {
		uicerror(object, "uic -g: %s has no component %.*s",
			 class->name, l, s);
		return 1;
	    }
	    n++;
	    s += l;
	    s += strspn(s, " ");
	}
	if (n == 1) {
	    OutputComp(class, members[0], object, i, count);
	    continue;
	}
	for (j = 0; j < n; j++) {
	    int explicit;

	    if (members[j] == NullSymbol) {
		continue;
	    }
	    (void) CompValue(members[j], object, &explicit);
	    any |= explicit;
	}
	if (!any) {
	    continue;
	}
	OutputFieldName(class, i, count);
	Output("{ ");
	for (j = 0; j < n; j++) {
	    if (j) {
		Output(", ");
	    }
	    if (members[j] == NullSymbol) {
		Output("0");
		continue;
	    }
	    OutputMember(class, members[j], object);
	}
	Output(" };\n");
    }
    return 1;
}

static void
OutputClassData(Symbol *class, Symbol *object)
{
    Symbol	*comp;
    int		index, count;

    if (class->data.symClass.superclass != NullSymbol) {
	/* a variant class (PrefValue's Pref): the superclass the object
	 * or its class's "default Pref = GenValue" names, as the asm
	 * output (PrintClassData) */
	OutputClassData((class->flags & SYM_CLASS_VARIANT) ?
			FindVariantSuperclass(class, object) :
			class->data.symClass.superclass, object);
    }
    if (OutputMappedClassData(class, object)) {
	return;
    }
    for (count = 0, comp = class->data.symClass.componentPtr;
	 comp != NullSymbol; comp = comp->data.symByteComp.next) {
	count += CompFields(comp);
	if (IsFracPair(comp)) {
	    comp = comp->data.symByteComp.next;
	}
    }
    if ((class->flags & SYM_CLASS_VARIANT) && count == 0) {
	return;
    }
    for (index = 0, comp = class->data.symClass.componentPtr;
	 comp != NullSymbol;
	 index += CompFields(comp),
	     comp = (IsFracPair(comp) ? comp->data.symByteComp.next :
		     comp)->data.symByteComp.next) {
	if (comp->flags & SYM_STATIC) {
	    continue;
	}
	if (IsFracPair(comp)) {
	    OutputFracPair(class, comp, object, index, count);
	    continue;
	}
	if (comp->type == ACTION_COMP_SYM || !(class->flags & SYM_CLASS_IN_UI) ||
	    strlen(comp->name) > sizeof(curCompBuf) - 4) {
	    curCompName = NULL;
	} else {
	    /* the width of the component's value (goc checks that of the
	     * variable at the position): b, w, d, or x for any other */
	    sprintf(curCompBuf, "%c_%s",
		    comp->type == BYTE_COMP_SYM ? 'b' :
		    comp->type == WORD_COMP_SYM ? 'w' :
		    comp->type == DWORD_COMP_SYM ? 'd' : 'x', comp->name);
	    curCompName = curCompBuf;
	}
	OutputComp(class, comp, object, index, count);
	curCompName = NULL;
    }
}

/*
 * Whether the data (EspData's) is structures only: each operand
 * (at the commas outside of braces, parentheses and quotes) in braces
 */
static int
AllBraced(const char *c)
{
    int	 d = 0, start = 1;
    char q = 0;

    for (; *c != '\0'; c++) {
	if (q) {
	    if (*c == '\\' && c[1] != '\0') {
		c++;
	    } else if (*c == q) {
		q = 0;
	    }
	    continue;
	}
	if (start) {
	    if (isspace((unsigned char)*c)) {
		continue;
	    }
	    if (*c != '{') {
		return 0;
	    }
	    start = 0;
	}
	if (*c == '"' || *c == '\'') {
	    q = *c;
	} else if (*c == '{' || *c == '(') {
	    d++;
	} else if (*c == '}' || *c == ')') {
	    d--;
	} else if (*c == ',' && d == 0) {
	    start = 1;
	}
    }
    return 1;
}

/*
 * A size hint given as one structure of its type (Clock's ModeList:
 * "CompSizeHintArgs <<SST_AVG_CHAR_WIDTHS, 10>, <SST_LINES_OF_TEXT, 3>,
 * 3>", in braces as "{ {SST_AVG_CHAR_WIDTHS, 10}, ..., 3 }"): its fields
 * without the outer braces, each SpecWidth/SpecHeight in braces the
 * record ((type) | (size)) as the fields written without the type.
 * NULL if c is not that.
 */
static char *
SizeHintFields(const char *c)
{
    const char *open, *close, *p;
    Str s = {NULL, 0, 0};

    while (isspace((unsigned char) *c)) {
	c++;
    }
    if (*c != '{') {
	return NULL;
    }
    close = c + strlen(c);
    while (close > c && isspace((unsigned char) close[-1])) {
	close--;
    }
    if (close <= c + 1 || close[-1] != '}') {
	return NULL;
    }
    StrAdd(&s, "", 0);
    for (p = c + 1; p < close - 1; p++) {
	if (*p == '{') {
	    const char *comma = NULL, *end;

	    for (end = p + 1; end < close - 1 && *end != '}'; end++) {
		if (*end == ',' && comma == NULL) {
		    comma = end;
		}
		if (*end == '{') {
		    break;
		}
	    }
	    if (end >= close - 1 || *end != '}' || comma == NULL) {
		free(s.text);
		return NULL;
	    }
	    StrAdd(&s, "((", 2);
	    StrAdd(&s, p + 1, (int) (comma - p - 1));
	    StrAdd(&s, ") | (", 5);
	    StrAdd(&s, comma + 1, (int) (end - comma - 1));
	    StrAdd(&s, "))", 2);
	    p = end;
	} else if (*p == '\t') {
	    StrAdd(&s, " ", 1);
	} else {
	    StrAdd(&s, p, 1);
	}
    }
    return s.text;
}

/*
 * A trigger's action data of words and bytes as words (BigCalc's keys:
 * "word C_ONE, byte mask CF_FIRST_PRESS, byte 0, word 0", the three
 * words of MSG_META_KBD_CHAR): the bytes of the data (EspData's byte
 * form) paired, low byte first.  NULL unless that makes two or three
 * words; *count the words.
 */
static char *
ActionDataWords(const char *data, int *count)
{
    int	    	n, nb = 0, i, d = 0;
    char	*c = EspData(data, &n, 1);
    char	*p, *start, q = 0;
    char	*b[6];			/* the bytes, as C expressions */
    Str	    	s = {NULL, 0, 0};
    char	buf[512];

    if (c == NULL || espDataError != NULL) {
	free(c);
	return NULL;
    }
    for (p = start = c; ; p++) {
	if (q) {
	    if (*p == '\\' && p[1] != '\0') {
		p++;
	    } else if (*p == q) {
		q = 0;
	    }
	    continue;
	}
	if (*p == '"' || *p == '\'') {
	    q = *p;
	} else if (*p == '(' || *p == '{') {
	    d++;
	} else if (*p == ')' || *p == '}') {
	    d--;
	} else if ((*p == ',' && d == 0) || *p == '\0') {
	    char *e = p, end = *p;

	    while (isspace((unsigned char)*start)) {
		start++;
	    }
	    while (e > start && isspace((unsigned char)e[-1])) {
		e--;
	    }
	    *e = '\0';
	    if (strncmp(start, "GOC_WORD(", 9) == 0 && e[-1] == ')') {
		e[-1] = '\0';
		if (nb + 2 > 6) {
		    nb = 7;
		    break;
		}
		if (nb % 2 == 0) {
		    /* a whole word: as it is (NULL its high byte) */
		    b[nb++] = strdup(start + 9);
		    b[nb++] = NULL;
		} else {
		    snprintf(buf, sizeof buf, "((%s)&0xff)", start + 9);
		    b[nb++] = strdup(buf);
		    snprintf(buf, sizeof buf, "(((%s)>>8)&0xff)", start + 9);
		    b[nb++] = strdup(buf);
		}
	    } else if (*start != '\0') {
		if (nb + 1 > 6) {
		    nb = 7;
		    break;
		}
		b[nb++] = strdup(start);
	    }
	    if (end == '\0') {
		break;
	    }
	    start = p + 1;
	}
    }
    free(c);
    if (nb != 4 && nb != 6) {
	for (i = 0; i < nb && i < 6; i++) {
	    free(b[i]);
	}
	return NULL;
    }
    StrAdd(&s, "", 0);
    for (i = 0; i < nb; i += 2) {
	if (b[i + 1] == NULL) {
	    snprintf(buf, sizeof buf, "%s%s", i ? ", " : "", b[i]);
	} else {
	    snprintf(buf, sizeof buf, "%s(%s) | ((%s) << 8)", i ? ", " : "",
		     b[i], b[i + 1]);
	}
	StrAdd(&s, buf, strlen(buf));
	free(b[i]);
	free(b[i + 1]);
    }
    *count = nb / 2;
    return s.text;
}

static void
OutputVarData(Symbol *object)
{
    Symbol	*hSym = object->data.symObject.varData;
    Symbol	*lists = object->data.symObject.gcnListOfLists;
    ObjectField	*hint;

    if (hSym != NullSymbol) {
	for (hint = hSym->data.symHintList.firstHint;
	     hint != NullObjectField; hint = hint->next) {
	    if (VarDataOmitted(hint->data.fieldHintEntry.name->name,
			       object->data.symObject.class->name,
			       object->name)) {
		continue;
	    } else if (hint->data.fieldHintEntry.data != NULL) {
		int	n;
		char	*c = EspData(hint->data.fieldHintEntry.data, &n, 0);
		char	*name = hint->data.fieldHintEntry.name->name;

		/*
		 * A trigger's action data is as many words as the message
		 * takes: C has a name for each number of them (gTrigC.goh).
		 */
		if (strcmp(name, "ATTR_GEN_TRIGGER_ACTION_DATA") == 0) {
		    char *w;

		    if (n > 3 &&
			(w = ActionDataWords(hint->data.fieldHintEntry.data,
					     &n)) != NULL) {
			/* words and bytes: paired into words */
			free(c);
			c = w;
		    }
		    if (n == 2 && c[strspn(c, " ")] == '@') {
			/* (word handle X, word offset X, word Y) */
			name = "ATTR_GEN_TRIGGER_ACTION_OPTR_AND_WORD";
		    } else if (n == 2) {
			name = "ATTR_GEN_TRIGGER_ACTION_TWO_WORDS";
		    } else if (n == 3) {
			name = "ATTR_GEN_TRIGGER_ACTION_THREE_WORDS";
		    } else if (n == 1 &&
			       strncmp(c, "(ClassStruct *)", 15) == 0) {
			/* (word segment XClass, word offset XClass) */
			name = "ATTR_GEN_TRIGGER_ACTION_CLASS";
		    }
		}
		if (strcmp(name, "ATTR_GEN_VISIBILITY_DATA") == 0 && n == 2) {
		    /* word a, b: the optr of the asm's cx:dx (genC.goh) */
		    char *comma = strchr(c, ',');

		    *comma = '\0';
		    Output("    %s = ConstructOptr(%s, %s);\n", name, comma + 1,
			   c);
		    free(c);
		    continue;
		}
		while (isspace((unsigned char) *c)) {
		    memmove(c, c + 1, strlen(c));
		}
		if (n == 2 && strncmp(c, "OptrToChunk(@", 13) == 0 &&
		    strlen(c) > 17 && strcmp(c + strlen(c) - 4, "), 0") == 0) {
		    /* word offset X, 0: an optr in the asm's order, the
		     * chunk and handle 0 (the object's block): @X
		     * (ATTR_GEN_TEXT_SET_OBJECT_ENABLED_WHEN_TEXT_EXISTS) */
		    Output("    %s = @%.*s;\n", name, (int)(strlen(c) - 17),
			   c + 13);
		    free(c);
		    continue;
		}
		if (n == 2 && strspn(c, "0, ") == strlen(c) &&
		    strlen(name) > 7 &&
		    strcmp(name + strlen(name) - 7, "_OBJECT") == 0) {
		    /* word 0, 0 for an object (an optr, a scalar in C:
		     * ATTR_GEN_INTERACTION_PEN_MODE_KEYBOARD_OBJECT) */
		    Output("    %s = 0;\n", name);
		    free(c);
		    continue;
		}
		if (n == 1 && AllBraced(c) &&
		    strncmp(name, "ATTR_PREF_TOC_LIST_EXTRA_ENTRY_", 31) == 0) {
		    /* PrefTocExtraEntry <item[, driver[, info]]>: the
		     * fields the .ui leaves out are 0 (config.goh's three
		     * words) */
		    const char *p;
		    int		fields = 1, d = 0;
		    char	*end = strrchr(c, '}');

		    for (p = c; *p != '\0'; p++) {
			d += *p == '{' || *p == '(';
			d -= *p == '}' || *p == ')';
			fields += *p == ',' && d == 1;
		    }
		    *end = '\0';
		    Output("    %s = %s", name, c);
		    for (; fields < 3; fields++) {
			Output(", 0");
		    }
		    Output("};\n");
		    free(c);
		    continue;
		}
		if (n == 2) {
		    /* char NAME,0 with NAME a string equate of the asm
		     * (backgrnd.def's BACKGROUND_CATEGORY): its string
		     * macro of the C header (backgrnd.h) */
		    const char *d = hint->data.fieldHintEntry.data;
		    size_t	il = strspn(c, "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
					    "_0123456789");

		    d += strspn(d, " \t\r\n");
		    if (strncmp(d, "char", 4) == 0 &&
			isspace((unsigned char) d[4]) && il > 0 &&
			!isdigit((unsigned char) c[0]) &&
			strcmp(c + il, ", 0") == 0) {
			Output("    %s = %.*s;\n", name, (int) il, c);
			free(c);
			continue;
		    }
		}
		if (AllBraced(c) &&
		    (n > 1 || strcmp(name,
				     "ATTR_GEN_APPLICATION_ADDITIONAL_TOKENS")
			      == 0)) {
		    /* structures one after the other: an array of them
		     * (HINT_GEN_CONTROL_SCALABLE_UI_DATA); one structure
		     * of a vardata that is an array in C (gAppC.goh's
		     * GeodeToken ATTR_GEN_APPLICATION_ADDITIONAL_TOKENS[]):
		     * an array of one */
		    Output("    %s [%d] = { %s };\n", name, n, c);
		    free(c);
		    continue;
		}
		if (n == 1 && (strcmp(name, "HINT_FIXED_SIZE") == 0 ||
			       strcmp(name, "HINT_INITIAL_SIZE") == 0 ||
			       strcmp(name, "HINT_MINIMUM_SIZE") == 0 ||
			       strcmp(name, "HINT_MAXIMUM_SIZE") == 0) &&
		    AllBraced(c)) {
		    /* the whole CompSizeHintArgs as one structure */
		    char *f = SizeHintFields(c);

		    if (f != NULL) {
			Output("    %s = { %s };\n", name, f);
			free(f);
			free(c);
			continue;
		    }
		}
		if (n <= 2 && (strcmp(name, "HINT_FIXED_SIZE") == 0 ||
			       strcmp(name, "HINT_INITIAL_SIZE") == 0 ||
			       strcmp(name, "HINT_MINIMUM_SIZE") == 0 ||
			       strcmp(name, "HINT_MAXIMUM_SIZE") == 0)) {
		    /* CompSizeHintArgs without its count of children (and
		     * its height: a width only, as Chart's uiGroup.ui) */
		    Output("    %s = { %s, 0%s };\n", name, c,
			   n == 1 ? ", 0" : "");
		} else if (n == 1 && strncmp(c, "(ClassStruct *)", 15) != 0) {
		    /* (a class is in a structure: DestinationClassArgs) */
		    Output("    %s = %s;\n", name, c);
		} else {
		    Output("    %s = { %s };\n", name, c);
		}
		free(c);
	    } else {
		Output("    %s;\n", hint->data.fieldHintEntry.name->name);
	    }
	}
    }
    if (lists != NullSymbol) {
	Symbol *list;
	ObjectField *item;

	for (list = lists->data.symGCNListOfLists.firstList;
	     list != NullSymbol; list = list->data.symGCNList.nextList) {
	    char *manuf = EspExpr(list->data.symGCNList.manufID);
	    char *type = EspExpr(list->data.symGCNList.type);
	    int n = 0;

	    Output("    gcnList(%s, %s) = ", manuf, type);
	    for (item = list->data.symGCNList.firstItem;
		 item != NullObjectField; item = item->next) {
		Output("%s@%s", n++ ? ", " : "",
		       item->data.fieldActive.element->name);
	    }
	    Output(";\n");
	    free(manuf);
	    free(type);
	}
    }
}

static void
OutputGocObject(Symbol *sym)
{
    Output("@object %sClass %s = ", sym->data.symObject.class->name,
	   sym->name);
    if (sym->flags & SYM_IGNORE_DIRTY) {
	Output("@ignoreDirty ");
    }
    Output("{\n");
    OutputClassData(sym->data.symObject.class, sym);
    OutputVarData(sym);
    Output("}\n");
}

/*
 * A moniker's definition: what follows the "=", with the ";"
 */
/*
 * The value of a character constant of char.def (C_DEGREE enum Chars,
 * 0xa1), looked up in the directories of -I: -1 if it is not there.
 */
static int
CharConstValue(const char *name, int len)
{
    int i;

    for (i = 0; i < numIncDirs; i++) {
	char	path[1024];
	char	line[256];
	FILE	*f;

	if (snprintf(path, sizeof(path), "%s/char.def", incDirs[i]) >=
	    (int)sizeof(path) || (f = fopen(path, "r")) == NULL) {
	    continue;
	}
	while (fgets(line, sizeof(line), f) != NULL) {
	    const char *p = line, *v;
	    long	val;
	    char	*end;

	    if (strncmp(p, name, len) != 0 ||
		!(p[len] == ' ' || p[len] == '\t')) {
		continue;
	    }
	    p += len;
	    while (*p == ' ' || *p == '\t') {
		p++;
	    }
	    if (strncmp(p, "enum", 4) == 0) {
		v = strchr(p, ',');
		if (v == NULL) {
		    continue;
		}
		v++;
	    } else if (strncmp(p, "equ", 3) == 0 || *p == '=') {
		v = *p == '=' ? p + 1 : p + 3;
	    } else {
		continue;
	    }
	    while (*v == ' ' || *v == '\t') {
		v++;
	    }
	    val = strtol(v, &end, 0);
	    if (end != v && (*end == 'h' || *end == 'H')) {
		val = strtol(v, &end, 16);
	    }
	    if (end == v) {
		continue;
	    }
	    fclose(f);
	    return (int)val;
	}
	fclose(f);
    }
    return -1;
}

/*
 * A text moniker given as data (visMoniker X = data { char 7, "Rotate
 * 45", C_DEGREE, " Clockwise", 0 }): the mnemonic offset, then the
 * text with its null, as "byte"/"char"/"db" items (numbers, strings,
 * character constants of char.def).  Written as goc's text moniker
 * "<offset>, "<text>"" (characters above 0x7e as octal escapes).
 * Returns 0 if the data is not of that form.
 */
static int
OutputGocDataTextMoniker(const char *data)
{
    Str		text = {NULL, 0, 0};
    const char	*p = data;
    int		nav = 0, n = 0, ended = 0;

    StrAdd(&text, "", 0);
    while (*p != '\0') {
	const char *w;

	while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' ||
	       *p == ',') {
	    p++;
	}
	if (*p == '\0') {
	    break;
	}
	if (*p == ';') {
	    while (*p != '\0' && *p != '\n') {
		p++;
	    }
	    continue;
	}
	if (*p == '"' || *p == '\'') {
	    char q = *p++;

	    for (; *p != '\0' && *p != q; p++) {
		if (n == 0 || ended) {
		    free(text.text);
		    return 0;
		}
		if (*p == '"' || *p == '\\') {
		    StrAdd(&text, "\\", 1);
		}
		StrAdd(&text, p, 1);
		n++;
	    }
	    if (*p == q) {
		p++;
	    }
	    continue;
	}
	for (w = p; *p != '\0' && *p != ',' && *p != ' ' && *p != '\t' &&
		    *p != '\n' && *p != '\r' && *p != ';'; p++) {
	}
	if ((p - w == 4 && (strncmp(w, "byte", 4) == 0 ||
			    strncmp(w, "char", 4) == 0)) ||
	    (p - w == 2 && strncmp(w, "db", 2) == 0)) {
	    continue;
	}
	{
	    char    num[64], *end;
	    long    val;

	    if (p - w >= (int)sizeof(num)) {
		free(text.text);
		return 0;
	    }
	    memcpy(num, w, p - w);
	    num[p - w] = '\0';
	    val = strtol(num, &end, 0);
	    if (*end == 'h' || *end == 'H') {
		val = strtol(num, &end, 16);
		end++;
	    }
	    if (*end != '\0') {
		val = CharConstValue(w, p - w);
		if (val < 0) {
		    free(text.text);
		    return 0;
		}
	    }
	    if (n == 0) {
		nav = (int)val;
	    } else if (ended) {
		free(text.text);
		return 0;
	    } else if (val == 0) {
		ended = 1;
	    } else if (val < 0x20 || val > 0x7e) {
		char esc[8];

		sprintf(esc, "\\%03lo", val & 0xff);
		StrAdd(&text, esc, -1);
	    } else {
		char c = (char)val;

		if (c == '"' || c == '\\') {
		    StrAdd(&text, "\\", 1);
		}
		StrAdd(&text, &c, 1);
	    }
	    n++;
	}
    }
    if (!ended) {
	free(text.text);
	return 0;
    }
    Output("%d, \"%s\";\n", nav, text.text);
    free(text.text);
    return 1;
}

static void
OutputGocVisMonikerDef(Symbol *sym)
{
    static const char *styles[] = {"text", "abbrevText", "graphicText",
				   "icon", "tool"};
    static const char *sizes[] = {"tiny", "standard", "large", "huge"};
    static const char *colors[] = {"gray1", "gray2", "gray4", "gray8",
				   "color2", "color4", "color8", "colorRGB"};
    static const char *ratios[] = {"normal", "squished", "verySquished"};
    ObjectField *field;
    int		n = 0, flags;
    char	*data;

    if (sym->flags & SYM_LIST_MONIKER) {
	Output("list {");
	for (field = sym->data.symVisMoniker.data.list.firstField;
	     field != NullObjectField; field = field->next) {
	    Output("%s\n\t@%s", n++ ? "," : "",
		   field->data.fieldVMElement.element->name);
	}
	Output("\n    }\n");
	return;
    }
    flags = sym->data.symVisMoniker.data.nonList.flags;
    data = sym->data.symVisMoniker.data.nonList.data;
    if (sym->flags & (SYM_GRAPHIC_MONIKER | SYM_DATA_MONIKER)) {
	int	count;
	char	*c;

	if (sym->flags & SYM_DATA_MONIKER) {
	    if (!OutputGocDataTextMoniker(data)) {
		uicerror(sym, "uic -g: a moniker of data that is not a "
			 "text is not written as goc yet");
		Output("\"\";\n");
	    }
	    return;
	}
	c = EspData(data, &count, 1);
	if (espDataError != NULL) {
	    uicerror(sym, "%s", espDataError);
	}
	Output("{\n");
	Output("    style = %s;\n", styles[(flags & V20_VMT_STYLE) >>
					   V20_VMT_STYLE_FIELD]);
	Output("    size = %s;\n", sizes[(flags & VMT_GS_SIZE) >>
					 VMT_GS_SIZE_FIELD]);
	/* (a gstring without a color, as the MKR_TEXT tools have it, is
	 * DC_TEXT, 0, which goc has no word for: it gets goc's default,
	 * gray1) */
	if ((flags & VMT_GS_COLOR) != 0) {
	    Output("    color = %s;\n", colors[((flags & VMT_GS_COLOR) >>
						VMT_GS_COLOR_FIELD) - 1]);
	}
	Output("    aspectRatio = %s;\n",
	       ratios[(flags & VMT_GS_ASPECT_RATIO) >>
		      VMT_GS_ASPECT_RATIO_FIELD]);
	Output("    cachedSize = %d, %d;\n",
	       sym->data.symVisMoniker.data.nonList.xSize,
	       sym->data.symVisMoniker.data.nonList.ySize);
	Output("    gstring {\n\t%s\n    }\n}\n", c);
	free(c);
	return;
    }
    if (sym->flags & SYM_CONST_NAV_MONIKER) {
	Output("%d, ", sym->data.symVisMoniker.data.nonList.nav.navChar);
    } else if (sym->flags & SYM_STRING_NAV_MONIKER) {
	char *c = EspExpr(sym->data.symVisMoniker.data.nonList.nav.navString);

	/* (goc knows these only as numbers) */
	if (strcmp(c, "VMO_CANCEL") == 0) {
	    Output("253, ");
	} else if (strcmp(c, "VMO_MNEMONIC_NOT_IN_MKR_TEXT") == 0) {
	    Output("254, ");
	} else if (strcmp(c, "VMO_NO_MNEMONIC") == 0) {
	    Output("255, ");
	} else {
	    Output("%s, ", c);
	}
	free(c);
    } else if (sym->data.symVisMoniker.data.nonList.nav.navChar != -1) {
	int c = sym->data.symVisMoniker.data.nonList.nav.navChar;

	if (c == '\'' || c == '\\') {
	    Output("'\\%c', ", c);
	} else {
	    Output("'%c', ", c);
	}
    }
    Output("\"%s\";\n", data);
}

static void
OutputGocVisMoniker(Symbol *sym)
{
    Output("@visMoniker %s = ", sym->name);
    OutputGocVisMonikerDef(sym);
}

/*
 * The monikers that uic named after an object and its component
 * (<object>_<component>) are written with the object.
 */
static void
MarkInlineMonikers(Symbol *resource)
{
    Symbol	*sym;
    ObjectField	*field;

    for (sym = resource->data.symResource.firstObject; sym != NullSymbol;
	 sym = sym->data.symObject.next) {
	if (sym->type != OBJECT_SYM) {
	    continue;
	}
	for (field = sym->data.symObject.firstField;
	     field != NullObjectField; field = field->next) {
	    Symbol *mon;
	    int n = strlen(sym->name);

	    if (field->type == NullSymbol ||
		field->type->type != VIS_MONIKER_COMP_SYM ||
		(mon = field->data.fieldVisMoniker.moniker) == NullSymbol) {
		continue;
	    }
	    if (mon->type == VIS_MONIKER_SYM &&
		strncmp(mon->name, sym->name, n) == 0 &&
		mon->name[n] == '_' &&
		strcmp(mon->name + n + 1, field->type->name) == 0) {
		mon->flags |= SYM_GOC_INLINE;
	    }
	}
    }
}

/***********************************************************************
 *				MonikerList
 ***********************************************************************
 * SYNOPSIS:	    A chunk of data that is a moniker list made by hand
 *		    (cmainLowDisk.ui): "VisMonikerListEntryType <...>"
 *		    and an optr (UN_OPTR, I_OPTR, optr) to the moniker,
 *		    as often as there are monikers.  It is written as a
 *		    goc moniker list ("@visMoniker Name = list {...}"),
 *		    which has the type of each entry from its moniker
 *		    (one of another file: from <geode>_objs.h,
 *		    __goc_xvt_<moniker>).
 * RETURN:	    the number of entries, 0 if the chunk is something
 *		    else.  With out: "@Name" of each, a comma between;
 *		    with names: the names, each with its 0.
***********************************************************************/
static const char *
MonikerListSkip(const char *p)
{
    for (;;) {
	while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' ||
	       *p == '|') {
	    p++;
	}
	if (*p != ';') {
	    return p;
	}
	while (*p != '\0' && *p != '\n') {
	    p++;
	}
    }
}

static const char *
MonikerListWord(const char *p, int *len)
{
    const char *w = p;

    while (isalnum((unsigned char)*p) || *p == '_') {
	p++;
    }
    *len = p - w;
    return w;
}

static int
MonikerList(const char *p, Str *out, Str *names)
{
    int	    	n = 0;

    for (;;) {
	const char  *w;
	int 	    wl, depth;

	p = MonikerListSkip(p);
	if (*p == '\0') {
	    return n;
	}
	w = MonikerListWord(p, &wl);
	p = w + wl;
	if (!WordIs(w, wl, "vismonikerlistentrytype")) {
	    return 0;
	}
	p = MonikerListSkip(p);
	if (*p != '<') {
	    return 0;
	}
	for (p++, depth = 1; *p != '\0'; p++) {
	    if (*p == '<') {
		depth++;
	    } else if (*p == '>' && --depth == 0) {
		break;
	    }
	}
	if (*p == '\0') {
	    return 0;
	}
	p = MonikerListSkip(p + 1);
	w = MonikerListWord(p, &wl);
	p = w + wl;
	if (!WordIs(w, wl, "optr") && !WordIs(w, wl, "i_optr") &&
	    !WordIs(w, wl, "un_optr")) {
	    return 0;
	}
	while (*p == ' ' || *p == '\t') {
	    p++;
	}
	w = MonikerListWord(p, &wl);
	p = w + wl;
	if (wl == 0) {
	    return 0;
	}
	if (out != NULL) {
	    int i;

	    StrAdd(out, n > 0 ? ",\n    @" : "    @", n > 0 ? 7 : 5);
	    StrAdd(out, w, wl);
	}
	if (names != NULL) {
	    StrAdd(names, w, wl);
	    StrAdd(names, "", 1);
	}
	n++;
    }
}

/*
 * The monikers of hand-made moniker lists that are in another file
 * (the .ui file has "extern Name;", but the name is not to be found
 * when the file is written: those this file does not define): goc is
 * to know them as such.
 */
static void
OutputMonikerListExterns(void)
{
    Symbol  *resource, *sym;
    Str	    seen = {NULL, 0, 0};

    StrAdd(&seen, "", 0);
    for (resource = firstResource; resource != NullSymbol;
	 resource = resource->data.symResource.nextResource) {
	if (!ResourceWanted(resource)) {
	    continue;
	}
	for (sym = resource->data.symResource.firstObject;
	     sym != NullSymbol; sym = sym->data.symObject.next) {
	    Str	    	names = {NULL, 0, 0};
	    int	    	n, i;
	    const char  *name;

	    if (sym->type != CHUNK_SYM ||
		(sym->flags & (SYM_CHUNK_IS_EMPTY | SYM_CHUNK_IS_STRUCTURE |
			       SYM_CHUNK_IS_TEXT))) {
		continue;
	    }
	    StrAdd(&names, "", 0);
	    n = MonikerList(sym->data.symChunk.data.chunkText, NULL, &names);
	    for (i = 0, name = names.text; i < n; i++, name += strlen(name) + 1) {
		Symbol	*m;
		const char *q;
		int 	found = 0;

		/* (one this file defines is not) */
		m = Symbol_Find((char *)name, TRUE);
		if (m != NullSymbol && (m->flags & SYM_DEFINED) &&
		    !(m->flags & SYM_EXTERNAL)) {
		    continue;
		}
		for (q = seen.text; q < seen.text + seen.len; q += strlen(q) + 1) {
		    if (*q != '\0' && strcmp(q, name) == 0) {
			found = 1;
			break;
		    }
		}
		if (!found) {
		    Output("@extern visMoniker %s;\n", name);
		    StrAdd(&seen, name, strlen(name) + 1);
		}
	    }
	    free(names.text);
	}
    }
    free(seen.text);
}

/*
 * ZeroDup: TRUE if the data is "<count> dup(0)" (or dup(?)), the count
 * (allocated) in *count
 */
static int
ZeroDup(const char *data, char **count)
{
    const char *d = strstr(data, "dup");
    const char *e, *v;
    size_t len;

    if (d == NULL || d == data ||
	!(d[-1] == ' ' || d[-1] == '\t')) {
	return 0;
    }
    v = d + 3;
    while (*v == ' ' || *v == '\t') {
	v++;
    }
    if (*v++ != '(') {
	return 0;
    }
    while (*v == ' ' || *v == '\t') {
	v++;
    }
    if (*v != '0' && *v != '?') {
	return 0;
    }
    v++;
    while (*v == ' ' || *v == '\t') {
	v++;
    }
    if (*v++ != ')') {
	return 0;
    }
    for (e = v; *e == ' ' || *e == '\t' || *e == '\n'; e++) {
	;
    }
    if (*e != '\0') {
	return 0;
    }
    for (len = d - data; len > 0 && (data[len - 1] == ' ' ||
				      data[len - 1] == '\t'); len--) {
	;
    }
    *count = malloc(len + 1);
    memcpy(*count, data, len);
    (*count)[len] = '\0';
    return 1;
}

static void
OutputGocChunk(Symbol *sym)
{
    if (PrologChunk(sym->name)) {
	Output("@chunk GOC_CHUNK_TYPE_%s %s = GOC_CHUNK_%s;\n", sym->name,
	       sym->name, sym->name);
    } else if (sym->flags & SYM_CHUNK_IS_EMPTY) {
	Output("@chunk byte %s[] = {};\n", sym->name);
    } else if (sym->flags & SYM_CHUNK_IS_STRUCTURE) {
	uicerror(sym, "uic -g: a chunk of a structure is not written as goc "
		 "yet");
    } else if (sym->flags & SYM_CHUNK_IS_TEXT) {
	Output("@chunk TCHAR %s[] = \"%s\";\n", sym->name,
	       sym->data.symChunk.data.chunkText);
    } else if (MonikerList(sym->data.symChunk.data.chunkText, NULL,
			   NULL) > 0) {
	Str l = {NULL, 0, 0};

	StrAdd(&l, "", 0);
	(void) MonikerList(sym->data.symChunk.data.chunkText, &l, NULL);
	Output("@visMoniker %s = list {\n%s\n};\n", sym->name, l.text);
	free(l.text);
    } else {
	int	n;
	char	*c = EspData(sym->data.symChunk.data.chunkText, &n, 1);
	char	*t = c;
	char	*dupCount;
	int	tlen = 0, lower = 0;

	if (espDataError != NULL) {
	    uicerror(sym, "%s", espDataError);
	}

	/*
	 * One structure (<Type> <values>, which came out as the macro
	 * GOC_<Type>) is a chunk of that type, as the code will read
	 * it: the macro, beside the type in its header, makes its
	 * initializer of the values.
	 */
	while (*t == ' ' || *t == '\t' || *t == '\n') {
	    t++;
	}
	if (n == 1 && strncmp(t, "GOC_", 4) == 0) {
	    while (isalnum((unsigned char)t[4 + tlen]) ||
		   t[4 + tlen] == '_') {
		lower |= islower((unsigned char)t[4 + tlen]);
		tlen++;
	    }
	}
	if (tlen > 0 && lower && t[4 + tlen] == '(') {
	    Output("@chunk %.*s %s = %s;\n", tlen, t + 4, sym->name, t);
	} else if (n == 1 && ZeroDup(t, &dupCount)) {
	    /* <count> dup(0) alone: that many zero bytes */
	    Output("@chunk byte %s[%s] = {0};\n", sym->name, dupCount);
	    free(dupCount);
	} else {
	    Output("@chunk byte %s[] = {\n    %s\n};\n", sym->name, c);
	}
	free(c);
    }
}

/***********************************************************************
 *				OutputGocHeader
 ***********************************************************************
 * SYNOPSIS:	    The @header line of a resource given with -H (goc
 *		    must have it before the resource's chunks).
 * CALLED BY:	    DoGocOutput
 ***********************************************************************/
static void
OutputGocHeader(Symbol *resource)
{
    size_t  len = strlen(resource->name);
    int	    i;

    for (i = 0; i < numHeaders; i++) {
	const char  *h = headers[i];
	const char  *type, *init;

	if (strncmp(h, resource->name, len) != 0 || h[len] != ':') {
	    continue;
	}
	type = h + len + 1;
	init = strchr(type, '=');
	if (init == NULL) {
	    Output("@header %s = 0;\n", type);
	} else {
	    Output("@header %.*s = %s;\n", (int)(init - type), type, init + 1);
	}
	return;
    }
}

/***********************************************************************
 *				DoGocOutput
 ***********************************************************************
 * SYNOPSIS:	    Write everything the file defines as goc source.
 * CALLED BY:	    main, for uic -g
 ***********************************************************************/
void
DoGocOutput(void)
{
    Symbol *resource, *sym;
    FILE *externs = NULL;
    int i;

    Output("/* Made by uic -g; do not edit. */\n");
    for (i = 0; i < numIncludes; i++) {
	Output("@include <%s>\n", includes[i]);
    }
    if (externFile != NULL) {
	externs = fopen(externFile, "w");
	if (externs == NULL) {
	    perror(externFile);
	    exit(1);
	}
	fprintf(externs, "/* Made by uic -g; do not edit. */\n");
    }
    OutputMonikerListExterns();
    for (resource = firstResource; resource != NullSymbol;
	 resource = resource->data.symResource.nextResource) {
	if (!ResourceWanted(resource)) {
	    continue;
	}
	curResource = resource;
	Output("\n@start %s", resource->name);
	if (resource->flags & SYM_DATA_RESOURCE) {
	    Output(", data");
	} else if (resource->flags & SYM_NOT_DETACHABLE) {
	    Output(", notDetachable");
	}
	Output(";\n");
	OutputGocHeader(resource);
	MarkInlineMonikers(resource);
	/* the monikers first: goc wants one defined where it is used */
	for (sym = resource->data.symResource.firstObject;
	     sym != NullSymbol; sym = sym->data.symObject.next) {
	    if (sym->type == VIS_MONIKER_SYM &&
		!(sym->flags & SYM_GOC_INLINE)) {
		OutputGocVisMoniker(sym);
	    }
	}
	for (sym = resource->data.symResource.firstObject;
	     sym != NullSymbol; sym = sym->data.symObject.next) {
	    if (externs != NULL && !(sym->flags & SYM_GOC_INLINE)) {
		switch (sym->type) {
		    case OBJECT_SYM:
			fprintf(externs, "@extern object %s;\n", sym->name);
			break;
		    case VIS_MONIKER_SYM:
			fprintf(externs, "@extern visMoniker %s;\n",
				sym->name);
			break;
		    case CHUNK_SYM:
			fprintf(externs, "@extern chunk %s;\n", sym->name);
			break;
		}
	    }
	    switch (sym->type) {
		case OBJECT_SYM:
		    OutputGocObject(sym);
		    break;
		case VIS_MONIKER_SYM:
		    /* (written already) */
		    break;
		case CHUNK_SYM:
		    OutputGocChunk(sym);
		    break;
		case GCN_LIST_SYM:
		case GCN_LIST_OF_LISTS_SYM:
		    /* (with their object: gcnList(...) = ...) */
		    break;
		case HINT_LIST_SYM:
		    /* (with their object, as variable data) */
		    break;
		default:
		    uicerror(sym, "uic -g: %s is of a kind that is not "
			     "written as goc yet", sym->name);
		    break;
	    }
	}
	Output("@end %s;\n", resource->name);
    }
    if (externs != NULL) {
	fclose(externs);
    }
}
