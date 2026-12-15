/***********************************************************************
 * mkdeck.c -- the card deck data file (a VM file) from its asm
 * source: Appl/Art/Decks/GeoDeck/geodeck.asm and the bitmaps (LCClub2.asm,
 * ...) it includes.  The 16-bit build has Esp assemble it and Glue link it
 * as a VM file (DefVMBlock ... EndVMBlock are its blocks); here one
 * program reads the few forms of asm the deck uses and writes the same
 * file, to be used by every build of the port.
 *
 *	mkdeck [-l longname] [-c copyright] -o geodeck.vm geodeck.asm
 *
 * The forms: include FILE; DefVMFile/DefVMBlock/EndVMBlock; "name label
 * byte"; db, word, fptr; DeckDirectoryStruct, DeckResStruct,
 * DeckMapStruct, Bitmap (Include/deckMap.def, graphics.def) with
 * <...> initialisers; if/else/endif of a symbol that is not defined.
 * Expressions: numbers, names of the constants below, labels and blocks,
 * "length label", "mask X", or, +, -.
 *
 * The file is as Glue made it: a GEOS file header, the VMFileHeader, the
 * blocks in their order of definition, the VM header with the block
 * table at the end.  A block's handle is its table offset: 44, 56, ...
 * A label's far pointer is its offset with the handle of the block in the
 * high word.
 ***********************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAXBLOCKS	128
#define MAXSYMS		2048
#define MAXRELOCS	8192
#define MAXDEPTH	8

typedef struct {
    char *name;
    unsigned char *data;
    long size, cap;
} Block;

typedef struct {
    char *name;
    int block;		/* block of the label, or -1 for a block name */
    long offset;
    int count;		/* elements of an array */
} Sym;

typedef struct {
    int block;
    long pos;
    int size;
    char *expr;
} Reloc;

static Block blocks[MAXBLOCKS];
static int nblocks;
static Sym syms[MAXSYMS];
static int nsyms;
static Reloc relocs[MAXRELOCS];
static int nrelocs;
static int cur = -1;
static char *dirName = ".";
static int errors;

static void die(const char *fmt, const char *a)
{
    fprintf(stderr, "mkdeck: ");
    fprintf(stderr, fmt, a);
    fprintf(stderr, "\n");
    exit(1);
}

static Sym *FindSym(const char *name)
{
    int i;

    for (i = 0; i < nsyms; i++)
	if (!strcmp(syms[i].name, name))
	    return &syms[i];
    return NULL;
}

static Sym *AddSym(const char *name, int block, long offset)
{
    Sym *s;

    if (FindSym(name))
	die("%s defined twice", name);
    if (nsyms >= MAXSYMS)
	die("too many symbols%s", "");
    s = &syms[nsyms++];
    s->name = strdup(name);
    s->block = block;
    s->offset = offset;
    s->count = 1;
    return s;
}

static char *Trim(char *s);

static void Emit(long value, int size)
{
    Block *b;
    int i;

    if (cur < 0)
	die("data outside a block%s", "");
    b = &blocks[cur];
    if (b->size + size > b->cap) {
	b->cap = b->cap ? b->cap * 2 : 4096;
	b->data = realloc(b->data, b->cap);
    }
    for (i = 0; i < size; i++)
	b->data[b->size++] = (unsigned char) (value >> (8 * i));
}

/* a value of size bytes whose expression is evaluated when all is known */
static void EmitExpr(const char *expr, int size)
{
    Reloc *r;
    char *end;
    long num;

    /* a number needs nothing to be known */
    if (isdigit((unsigned char) expr[0]) || expr[0] == '-') {
	num = strtol(expr, &end, 0);
	if (!*Trim(end)) {
	    Emit(num, size);
	    return;
	}
    }
    if (nrelocs >= MAXRELOCS)
	die("too many values%s", "");
    r = &relocs[nrelocs++];
    r->block = cur;
    r->pos = blocks[cur].size;
    r->size = size;
    r->expr = strdup(expr);
    Emit(0, size);
}

/* ---- expressions ---- */

static const struct { const char *name; long value; } consts[] = {
    { "C_BLACK", 0 }, { "C_LIGHT_RED", 12 },
    { "BMC_UNCOMPACTED", 0 }, { "BMC_PACKBITS", 1 },
    { "BMF_MONO", 0 }, { "BMF_4BIT", 1 }, { "BMF_8BIT", 2 },
    { "BMF_24BIT", 3 }, { "BMT_MASK", 0x10 },
    { "EOREGREC", 0x8000 },
    /* win.def: size << 6 | aspect << 4 | class */
    { "CGA_DISPLAY_TYPE", (0 << 6) | (2 << 4) | 1 },
    { "EGA_DISPLAY_TYPE", (1 << 6) | (1 << 4) | 6 },
    { "MEGA_DISPLAY_TYPE", (1 << 6) | (1 << 4) | 1 },
    { "VGA_DISPLAY_TYPE", (1 << 6) | (0 << 4) | 6 },
    { "VGA8_DISPLAY_TYPE", (1 << 6) | (0 << 4) | 7 },
    { "VGA24_DISPLAY_TYPE", (1 << 6) | (0 << 4) | 8 },
    { "SVGA_DISPLAY_TYPE", (2 << 6) | (0 << 4) | 6 },
    { "SVGA8_DISPLAY_TYPE", (2 << 6) | (0 << 4) | 7 },
    { "SVGA24_DISPLAY_TYPE", (2 << 6) | (0 << 4) | 8 },
    { "MCGA_DISPLAY_TYPE", (1 << 6) | (0 << 4) | 1 },
    { "HGC_DISPLAY_TYPE", (1 << 6) | (1 << 4) | 1 },
    { "TV8_DISPLAY_TYPE", (1 << 6) | (3 << 4) | 7 },
    { "TV24_DISPLAY_TYPE", (1 << 6) | (3 << 4) | 8 },
    { "VMA_SYNC_UPDATE", 0x80 },
    { NULL, 0 }
};

static const char *ep;
static int esize;

static long Handle(int block)
{
    return 44 + 12L * block;
}

static long EvalOr(void);

static void Skip(void)
{
    while (*ep == ' ' || *ep == '\t')
	ep++;
}

static int IsWord(const char *w)
{
    size_t n = strlen(w);

    Skip();
    if (!strncasecmp(ep, w, n) && !isalnum((unsigned char) ep[n]) &&
	ep[n] != '_') {
	ep += n;
	return 1;
    }
    return 0;
}

static long Primary(void)
{
    char id[128];
    int n = 0, i;
    Sym *s;

    Skip();
    if (*ep == '(') {
	long v;

	ep++;
	v = EvalOr();
	Skip();
	if (*ep != ')')
	    die("missing ) in %s", ep);
	ep++;
	return v;
    }
    if (*ep == '-') {
	ep++;
	return -Primary();
    }
    if (isdigit((unsigned char) *ep)) {
	char *end;
	long v = strtol(ep, &end, 0);

	ep = end;
	return v;
    }
    if (IsWord("mask")) {
	return Primary();
    }
    if (IsWord("length")) {
	Skip();
	while (isalnum((unsigned char) *ep) || *ep == '_')
	    id[n++] = *ep++;
	id[n] = 0;
	s = FindSym(id);
	if (!s)
	    die("length of unknown %s", id);
	return s->count;
    }
    while (isalnum((unsigned char) *ep) || *ep == '_')
	id[n++] = *ep++;
    id[n] = 0;
    if (!n)
	die("cannot read an expression at \"%s\"", ep);
    for (i = 0; consts[i].name; i++)
	if (!strcmp(consts[i].name, id))
	    return consts[i].value;
    s = FindSym(id);
    if (!s)
	die("unknown name %s", id);
    if (s->block < 0)
	return esize == 4 ? Handle((int) s->offset) << 16 : Handle((int) s->offset);
    return esize == 4 ? (Handle(s->block) << 16) | s->offset : s->offset;
}

static long EvalSum(void)
{
    long v = Primary();

    for (;;) {
	Skip();
	if (*ep == '+') {
	    ep++;
	    v += Primary();
	} else if (*ep == '-') {
	    ep++;
	    v -= Primary();
	} else
	    return v;
    }
}

static long EvalOr(void)
{
    long v = EvalSum();

    while (IsWord("or"))
	v |= EvalSum();
    return v;
}

static long Eval(const char *expr, int size)
{
    long v;

    ep = expr;
    esize = size;
    v = EvalOr();
    Skip();
    if (*ep)
	die("junk after expression: %s", ep);
    return v;
}

/* ---- the source ---- */

typedef struct {
    int on;		/* the lines count */
    int outer;
    int seenElse;
} IfState;

static void Statement(char *line);

static char *Trim(char *s)
{
    char *e;

    while (*s == ' ' || *s == '\t')
	s++;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' ||
		     e[-1] == '\n'))
	*--e = 0;
    return s;
}

static int Balance(const char *s)
{
    int b = 0;

    for (; *s; s++) {
	if (*s == '<')
	    b++;
	else if (*s == '>')
	    b--;
    }
    return b;
}

static IfState ifs[MAXDEPTH];
static int ifDepth;

static int Active(void)
{
    return ifDepth == 0 || ifs[ifDepth - 1].on;
}

static void ReadFile(const char *path)
{
    FILE *f = fopen(path, "rb");
    char buf[4096];
    char stmt[16384];
    int inComment = 0;

    if (!f)
	die("cannot open %s", path);
    stmt[0] = 0;
    while (fgets(buf, sizeof(buf), f)) {
	char *s = buf, *semi, *t;

	/* COMMENT @ ... @ blocks of the file headers */
	if (inComment) {
	    if (strchr(s, '@'))
		inComment = 0;
	    continue;
	}
	if (!strncmp(s, "COMMENT", 7)) {
	    char *at = strchr(s, '@');

	    if (at && !strchr(at + 1, '@'))
		inComment = 1;
	    continue;
	}
	semi = strchr(s, ';');
	if (semi)
	    *semi = 0;
	t = Trim(s);
	if (!*t)
	    continue;
	if (stmt[0])
	    strcat(stmt, " ");
	strcat(stmt, t);
	/* a statement goes on after a comma and inside < > */
	if (stmt[strlen(stmt) - 1] == ',' || Balance(stmt) > 0)
	    continue;
	Statement(stmt);
	stmt[0] = 0;
    }
    if (stmt[0])
	Statement(stmt);
    fclose(f);
}

/* split at top-level commas, < > flattened */
static int Split(char *s, char **out, int max)
{
    int n = 0;
    char *p = s, *start;

    start = p;
    for (;; p++) {
	if (*p == ',' || *p == 0 || *p == '<' || *p == '>') {
	    char save = *p;

	    *p = 0;
	    start = Trim(start);
	    if (*start) {
		if (n >= max)
		    die("too many values%s", "");
		out[n++] = start;
	    }
	    if (!save)
		break;
	    start = p + 1;
	}
    }
    return n;
}

static void Values(char *ops, const int *pattern, int npat, int groups)
{
    static char *v[1024];
    int n, i;

    n = Split(ops, v, 1024);
    (void) groups;
    for (i = 0; i < n; i++)
	EmitExpr(v[i], pattern[i % npat]);
}

static int IsDirective(const char *w)
{
    static const char *const d[] = { "include", "DefVMFile", "DefVMBlock",
	"EndVMBlock", "db", "word", "fptr", "DeckDirectoryStruct",
	"DeckResStruct", "DeckMapStruct", "Bitmap", NULL };
    int i;

    for (i = 0; d[i]; i++)
	if (!strcmp(w, d[i]))
	    return 1;
    return 0;
}

static void Statement(char *line)
{
    char *rest;
    char name[128] = "";
    char *p = line, *kw;
    int i;
    static const int p1[] = { 1 }, p2[] = { 2 }, p4[] = { 4 };
    static const int pRes[] = { 1, 2, 2, 2, 2, 2, 2, 2, 2 };
    static const int pBmp[] = { 2, 2, 1, 1 };
    static int pMap[58];
    static int pMapInit;

    if (!pMapInit) {
	for (i = 0; i < 54; i++)
	    pMap[i] = 4;
	pMap[54] = 2;
	pMap[55] = 2;
	pMap[56] = 4;
	pMap[57] = 2;
	pMapInit = 1;
    }

    /* conditionals */
    if (!strncasecmp(p, "if ", 3)) {
	if (ifDepth >= MAXDEPTH)
	    die("if too deep%s", "");
	ifs[ifDepth].outer = Active();
	ifs[ifDepth].on = 0;	/* the symbols tested are not defined */
	ifs[ifDepth].seenElse = 0;
	ifDepth++;
	return;
    }
    if (!strcasecmp(p, "else")) {
	ifs[ifDepth - 1].on = ifs[ifDepth - 1].outer;
	return;
    }
    if (!strcasecmp(p, "endif")) {
	ifDepth--;
	return;
    }
    if (!Active())
	return;

    /* the first word, and the second: a directive, or a label and one */
    {
	static char w1[128], w2[128];
	char *a = p;
	size_t l;

	while (*a && *a != ' ' && *a != '\t')
	    a++;
	l = (size_t) (a - p);
	if (l >= sizeof(w1))
	    die("long name%s", "");
	memcpy(w1, p, l);
	w1[l] = 0;
	while (*a == ' ' || *a == '\t')
	    a++;
	rest = a;
	if (!IsDirective(w1)) {
	    strcpy(name, w1);
	    while (*a && *a != ' ' && *a != '\t')
		a++;
	    l = (size_t) (a - rest);
	    if (l >= sizeof(w2))
		die("unknown statement %s", line);
	    memcpy(w2, rest, l);
	    w2[l] = 0;
	    while (*a == ' ' || *a == '\t')
		a++;
	    rest = a;
	    kw = w2;
	    if (!strcmp(kw, "label")) {
		if (cur < 0)
		    die("label outside a block%s", "");
		AddSym(name, cur, blocks[cur].size);
		return;
	    }
	} else
	    kw = w1;
    }
    if (!strcmp(kw, "include")) {
	char path[1024], *f = Trim(rest);
	size_t l = strlen(f);

	if (l > 4 && !strcasecmp(f + l - 4, ".def"))
	    return;
	snprintf(path, sizeof(path), "%s/%s", dirName, f);
	ReadFile(path);
	return;
    }
    if (!strcmp(kw, "DefVMFile"))
	return;
    if (!strcmp(kw, "DefVMBlock")) {
	char id[128];

	sscanf(rest, "%127s", id);
	if (nblocks >= MAXBLOCKS)
	    die("too many blocks%s", "");
	blocks[nblocks].name = strdup(id);
	AddSym(id, -1, nblocks);
	cur = nblocks++;
	return;
    }
    if (!strcmp(kw, "EndVMBlock")) {
	cur = -1;
	return;
    }
    if (cur < 0)
	die("data outside a block: %s", line);
    if (name[0]) {
	Sym *s = AddSym(name, cur, blocks[cur].size);

	if (!strcmp(kw, "fptr") || !strcmp(kw, "DeckResStruct")) {
	    /* the elements: the values / the < > groups */
	    int count = 0;
	    char *q;

	    if (!strcmp(kw, "fptr")) {
		count = 1;
		for (q = rest; *q; q++)
		    if (*q == ',')
			count++;
	    } else {
		for (q = rest; *q; q++)
		    if (*q == '<')
			count++;
	    }
	    s->count = count;
	}
    }
    if (!strcmp(kw, "db"))
	Values(rest, p1, 1, 0);
    else if (!strcmp(kw, "word"))
	Values(rest, p2, 1, 0);
    else if (!strcmp(kw, "fptr"))
	Values(rest, p4, 1, 0);
    else if (!strcmp(kw, "DeckDirectoryStruct"))
	Values(rest, p2, 1, 0);
    else if (!strcmp(kw, "DeckResStruct"))
	Values(rest, pRes, 9, 0);
    else if (!strcmp(kw, "DeckMapStruct"))
	Values(rest, pMap, 58, 0);
    else if (!strcmp(kw, "Bitmap"))
	Values(rest, pBmp, 4, 0);
    else
	die("unknown statement %s", line);
}

/* ---- the file ---- */

static void Put16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char) v;
    p[1] = (unsigned char) (v >> 8);
}

static void Put32(unsigned char *p, unsigned long v)
{
    Put16(p, (unsigned) (v & 0xffff));
    Put16(p + 2, (unsigned) (v >> 16));
}

int main(int argc, char **argv)
{
    const char *out = NULL, *longName = "Default Deck";
    const char *copyright = "Copyright GeoWorks 1991";
    const char *asmFile = NULL;
    int i;
    FILE *f;
    unsigned char gfh[256], vmh[24];
    unsigned char *hdr;
    long hsize, pos, total;
    int nentries;

    for (i = 1; i < argc; i++) {
	if (!strcmp(argv[i], "-o") && i + 1 < argc)
	    out = argv[++i];
	else if (!strcmp(argv[i], "-l") && i + 1 < argc)
	    longName = argv[++i];
	else if (!strcmp(argv[i], "-c") && i + 1 < argc)
	    copyright = argv[++i];
	else
	    asmFile = argv[i];
    }
    if (!out || !asmFile) {
	fprintf(stderr, "usage: mkdeck [-l longname] [-c copyright] "
			"-o deck.vm geodeck.asm\n");
	return 2;
    }
    {
	char *s = strdup(asmFile), *slash = strrchr(s, '/');

	if (slash) {
	    *slash = 0;
	    dirName = s;
	}
    }
    ReadFile(asmFile);

    /* a block is a paragraph aligned segment: its size a multiple of 16 */
    for (i = 0; i < nblocks; i++) {
	long size = (blocks[i].size + 15) & ~15L;

	blocks[i].data = realloc(blocks[i].data, size ? size : 16);
	memset(blocks[i].data + blocks[i].size, 0, (size_t) (size - blocks[i].size));
	blocks[i].size = size;
    }

    /* the block the linker adds: 16 bytes of 0 */
    blocks[nblocks].name = strdup("(empty)");
    blocks[nblocks].data = calloc(1, 16);
    blocks[nblocks].size = blocks[nblocks].cap = 16;
    nblocks++;

    for (i = 0; i < nrelocs; i++) {
	Reloc *r = &relocs[i];
	long v = Eval(r->expr, r->size);

	/* the evaluation of a label of another block as a word is an offset
	 * as the asm's nptr */
	if (r->size == 4)
	    Put32(blocks[r->block].data + r->pos, (unsigned long) v);
	else if (r->size == 2)
	    Put16(blocks[r->block].data + r->pos, (unsigned) v);
	else
	    blocks[r->block].data[r->pos] = (unsigned char) v;
    }

    /* the GEOS file header */
    memset(gfh, 0, sizeof(gfh));
    memcpy(gfh, "\xc7\x45\xc1\x53", 4);
    strncpy((char *) gfh + 4, longName, 35);
    Put16(gfh + 0x28, 2);		/* GFT_VM */
    Put16(gfh + 0x2c, 6);		/* protocol 6.0 */
    Put16(gfh + 0x32, 1);		/* release 0.1.6.0 */
    Put16(gfh + 0x34, 6);
    memcpy(gfh + 0x38, "DECK", 4);
    memcpy(gfh + 0x3e, "CARD", 4);
    strncpy((char *) gfh + 0xa8, copyright, 31);
    /* the date and time of the original (the file is the same each time) */
    memcpy(gfh + 0xc8, "\x6a\x5d\x8b\xa3", 4);

    nentries = nblocks + 1;		/* the header's own entry */
    hsize = 32 + 12L * nentries;
    hdr = calloc(1, hsize);
    Put16(hdr, 0xfb);
    Put16(hdr + 8, (unsigned) hsize);		/* VMH_lastHandle */
    Put16(hdr + 14, (unsigned) nentries);	/* VMH_numUsed */
    Put16(hdr + 16, (unsigned) nentries);	/* VMH_numResident */
    Put16(hdr + 20, 44);			/* the map block: the first */
    Put16(hdr + 22, 70);			/* compaction threshold */
    hdr[28] = 0x80;				/* VMA_SYNC_UPDATE */

    pos = 24;
    total = 0;
    for (i = 0; i < nblocks; i++) {
	unsigned char *e = hdr + 44 + 12 * i;

	e[2] = 0xff;
	Put16(e + 6, (unsigned) blocks[i].size);
	Put32(e + 8, (unsigned long) pos);
	pos += blocks[i].size;
	total += blocks[i].size;
    }
    Put32(hdr + 24, (unsigned long) (total + hsize));	/* VMH_usedSize */
    {
	unsigned char *e = hdr + 32;

	e[2] = 0xff;
	Put16(e + 6, (unsigned) hsize);
	Put32(e + 8, (unsigned long) pos);
    }
    memset(vmh, 0, sizeof(vmh));
    Put16(vmh, 0xadeb);
    Put16(vmh + 2, (unsigned) hsize);
    Put32(vmh + 4, (unsigned long) pos);

    f = fopen(out, "wb");
    if (!f)
	die("cannot write %s", out);
    fwrite(gfh, 1, sizeof(gfh), f);
    fwrite(vmh, 1, sizeof(vmh), f);
    for (i = 0; i < nblocks; i++)
	fwrite(blocks[i].data, 1, (size_t) blocks[i].size, f);
    fwrite(hdr, 1, (size_t) hsize, f);
    if (fclose(f))
	die("cannot write %s", out);
    return errors ? 1 : 0;
}
