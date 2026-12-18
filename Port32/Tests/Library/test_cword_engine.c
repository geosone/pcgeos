/*
 * test_cword_engine.c -- the Crossword engine (Appl/Games/CWord,
 * cwordeng.geo as a library of its entries, the order of cwordeng32.gp): a
 * puzzle read from a source document the test builds (a solution of 5
 * columns and 4 rows with holes, the across and down clues), as
 * FileReadSourceDocument does it: the numbers of the cells, the clues
 * and their first cells, the clue tokens of all the cells of a word, the
 * neighbours and the words, the user's letters and flags, the checks of
 * the board, the cell data written and read back, and the errors of a bad
 * source.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char cwordeng_geode[], ansic_geode[], math_geode[],
    ui_geode[], compress_geode[], sample_c_data[], crossw_r_data[],
    housewor_data[], minced_w_data[];
extern const unsigned long cwordeng_geode_size, ansic_geode_size, math_geode_size,
    ui_geode_size, compress_geode_size, sample_c_data_size, crossw_r_data_size,
    housewor_data_size, minced_w_data_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

typedef unsigned char byte;
typedef unsigned short word;
typedef short Boolean;
typedef unsigned long Token;		/* MemHandle */

/* the entries, in the order of cwordeng32.gp */
enum {
    E_HANDLE_ERROR, E_IS_VALID, E_IS_EOL, E_MAP_AGC, E_GET_AGC, E_CELL_CLUES,
    E_SET_USER, E_GET_USER, E_GET_FLAGS, E_GET_SOLN, E_HINTED, E_CLR_VERIFIED,
    E_SET_EMPTY, E_CLUE_FIRST_CELL, E_PREV_ROW, E_NEXT_ROW, E_PREV_COL,
    E_NEXT_COL, E_OFFSET_SEL, E_CELL_GIVEN_OFFSET, E_CELL_NUMBER, E_FIRST_LAST,
    E_CLUE_FIRST_EMPTY, E_CLEANUP, E_FIRST_ACROSS, E_FIRST_DOWN, E_NEXT_ACROSS,
    E_NEXT_DOWN, E_CLUE_TEXT, E_DIMENSIONS, E_VERIFY_CELL, E_VERIFY_ALL,
    E_CLEAR_ALL, E_CLEAR_WRONG, E_ALL_FILLED, E_ALL_CORRECT, E_ALL_EMPTY,
    E_FIND_WRONG, E_FIND_EMPTY, E_CREATE, E_SET_SOLN, E_CLUES_TO_FOLLOW,
    E_SET_ACROSS, E_SET_DOWN, E_CLUES_DONE, E_WRITE, E_READ, E_FIRST_EXIST,
    E_NUMBER_CELL, E_CLUE_NUMBER_TOKEN, E_CLUE_TOKEN_NUMBER, E_CONVERT,
    E_LAST_ERROR, E_FILE_BYTES, E_UNCOMPRESS, E_PARSE_HEADER, E_READ_SOURCE, E_LOAD,
    E_BOUNDS, E_POINT_SIZE, E_WHOLE_VIEW, E_VIEW_CELL, E_COUNT
};
static void *fn[E_COUNT];

#define ACROSS 18
#define DOWN 20
#define EDGE 0xffff
#define CF_HINTED	0x80
#define CF_VERIFIED	0x40
#define CF_WRONG	0x20
#define CF_HOLE		0x10
#define CF_EMPTY	0x08
#define CF_NON_EXISTENT	0x04
#define CF_NUMBER	0x02

#define F(type, e) ((type) fn[e])
#define LASTERR (*(word *) fn[E_LAST_ERROR])

static Boolean Create(byte r, byte c, Token *t)
{ return F(Boolean (*)(byte, byte, Token *), E_CREATE)(r, c, t); }
static Boolean SetSoln(Token t, const byte *b, word *o, word n)
{ return F(Boolean (*)(Token, const byte *, word *, word), E_SET_SOLN)(t, b, o, n); }
static Boolean SetClues(int e, Token t, const byte *b, word *o, word n)
{ return F(Boolean (*)(Token, const byte *, word *, word), e)(t, b, o, n); }
static Boolean Convert(const byte *b, word *o, byte d, word *v)
{ return F(Boolean (*)(const byte *, word *, byte, word *), E_CONVERT)(b, o, d, v); }
static word Cell1(int e, Token t, word c)
{ return F(word (*)(Token, word), e)(t, c); }
static byte Byte1(int e, Token t, word c)
{ return F(byte (*)(Token, word), e)(t, c); }
static void Void1(int e, Token t, word c)
{ F(void (*)(Token, word), e)(t, c); }
static void Void0(int e, Token t)
{ F(void (*)(Token), e)(t); }
static Boolean Bool0(int e, Token t)
{ return F(Boolean (*)(Token), e)(t); }
static word Clue1(int e, Token t, word clue)
{ return F(word (*)(Token, word), e)(t, clue); }

/* the source document: the solution (line ends between the rows), the
 * across clues, the down clues */
static const char across[] =
    "1,1,6,Feline\r\n"
    "1,6,6,Single\r\n"
    "1,8,13,Question word\r\n";
static const char down[] =
    "1,1,8,Bovine?!\r\n"
    "1,3,9,Plaything\r\n"
    "1,4,5,Chair\r\n";
static const char grid[] = "CAT.S\r\nO.ONE\r\nWHY.A\r\nE...T\r\n";

static byte src[600];
static word srcLen;

static void BuildSource(const char *solution)
{
    word n = 0;

    n += sprintf((char *) src + n, "%u\r\n", (unsigned) strlen(solution));
    memcpy(src + n, solution, strlen(solution));
    n += strlen(solution);
    n += sprintf((char *) src + n, "%u\r\n", (unsigned) strlen(across));
    memcpy(src + n, across, strlen(across));
    n += strlen(across);
    n += sprintf((char *) src + n, "%u\r\n", (unsigned) strlen(down));
    memcpy(src + n, down, strlen(down));
    n += strlen(down);
    srcLen = n;
}

/* FileReadSourceDocument: TRUE for a bad source */
static Boolean ReadSource(Token *t)
{
    word off = 0, n, bytes;

    if (Create(4, 5, t))
	return TRUE;
    if (Convert(src, &off, 0x0d, &n))
	return TRUE;
    off++;
    if (SetSoln(*t, src, &off, n))
	return TRUE;
    if (Bool0(E_CLUES_TO_FOLLOW, *t))
	return TRUE;
    if (Convert(src, &off, 0x0d, &bytes))
	return TRUE;
    off++;
    if (SetClues(E_SET_ACROSS, *t, src, &off, bytes))
	return TRUE;
    if (Convert(src, &off, 0x0d, &bytes))
	return TRUE;
    off++;
    if (SetClues(E_SET_DOWN, *t, src, &off, bytes))
	return TRUE;
    return Bool0(E_CLUES_DONE, *t);
}

static void Fill(Token t, int skip)
{
    static const char soln[] = "CAT.SO.ONEWHY.AE...T";
    int i;

    for (i = 0; i < 20; i++)
	if (soln[i] != '.' && i != skip)
	    F(void (*)(Token, word, byte), E_SET_USER)(t, i, soln[i]);
}

static void Engine(void)
{
    Token t = 0, bad = 0;
    byte rows, cols, buf[40], w[2 * 20];
    word x, y, ac, dn, first, last, i;
    CHECK(Convert((const byte *) "12,", (word[]){0}, ',', (word[]){0}) == 0);
    {
	word o = 0, v = 0;

	CHECK(Convert((const byte *) "345\r\n", &o, 0x0d, &v) == 0 && v == 345 && o == 4);
	o = 0;
	CHECK(Convert((const byte *) "3x5,", &o, ',', &v) != 0 && LASTERR == 2);
	o = 0;
	CHECK(Convert((const byte *) ",5", &o, ',', &v) != 0);
    }
    CHECK(F(Boolean (*)(byte), E_IS_VALID)('A') && F(Boolean (*)(byte), E_IS_VALID)('.') &&
	  F(Boolean (*)(byte), E_IS_VALID)(' ') && !F(Boolean (*)(byte), E_IS_VALID)('a') &&
	  !F(Boolean (*)(byte), E_IS_VALID)('1'));
    CHECK(F(Boolean (*)(byte), E_IS_EOL)(0x0d) && F(Boolean (*)(byte), E_IS_EOL)(0x0a) &&
	  !F(Boolean (*)(byte), E_IS_EOL)('A'));

    BuildSource(grid);
    CHECK(!ReadSource(&t));
    CHECK(t != 0);
    F(void (*)(Token, byte *, byte *), E_DIMENSIONS)(t, &rows, &cols);
    CHECK(rows == 4 && cols == 5);

    /* the cells: letters, holes, numbers (1 2 3 . 4 / 5 . 6 7 - / 8 9 - . 10 / 11 . . . 12) */
    CHECK(Byte1(E_GET_SOLN, t, 0) == 'C' && Byte1(E_GET_SOLN, t, 8) == 'N' &&
	  Byte1(E_GET_SOLN, t, 19) == 'T');
    CHECK(Byte1(E_GET_FLAGS, t, 3) == CF_HOLE && Byte1(E_GET_FLAGS, t, 0) == (CF_EMPTY | CF_NUMBER));
    CHECK(Byte1(E_GET_USER, t, 0) == ' ');
    CHECK(Byte1(E_CELL_NUMBER, t, 0) == 1 && Byte1(E_CELL_NUMBER, t, 2) == 3 &&
	  Byte1(E_CELL_NUMBER, t, 4) == 4 && Byte1(E_CELL_NUMBER, t, 5) == 5 &&
	  Byte1(E_CELL_NUMBER, t, 7) == 6 && Byte1(E_CELL_NUMBER, t, 8) == 7 &&
	  Byte1(E_CELL_NUMBER, t, 10) == 8 && Byte1(E_CELL_NUMBER, t, 11) == 9 &&
	  Byte1(E_CELL_NUMBER, t, 14) == 10 && Byte1(E_CELL_NUMBER, t, 15) == 11 &&
	  Byte1(E_CELL_NUMBER, t, 19) == 12);
    CHECK(Byte1(E_CELL_NUMBER, t, 9) == 0xff && Byte1(E_CELL_NUMBER, t, 12) == 0xff);
    CHECK(Cell1(E_NUMBER_CELL, t, 10) == 14 && Cell1(E_NUMBER_CELL, t, 1) == 0);
    CHECK(Cell1(E_FIRST_EXIST, t, 0) == 0);

    /* the grid */
    CHECK(F(word (*)(Token, byte, byte), E_MAP_AGC)(t, 0, 0) == 0);
    CHECK(F(word (*)(Token, byte, byte), E_MAP_AGC)(t, 2, 1) == 7);
    F(void (*)(Token, word, word *, word *), E_GET_AGC)(t, 7, &x, &y);
    CHECK(x == 2 && y == 1);
    CHECK(Cell1(E_NEXT_ROW, t, 4) == EDGE && Cell1(E_NEXT_ROW, t, 1) == 2 &&
	  Cell1(E_PREV_ROW, t, 5) == EDGE && Cell1(E_PREV_ROW, t, 6) == 5);
    CHECK(Cell1(E_NEXT_COL, t, 15) == EDGE && Cell1(E_NEXT_COL, t, 14) == 19 &&
	  Cell1(E_PREV_COL, t, 3) == EDGE && Cell1(E_PREV_COL, t, 7) == 2);

    /* the clues: the numbers, the first cells, the texts, the tokens of the cells */
    CHECK(Clue1(E_FIRST_ACROSS, t, 0) == 0 && Clue1(E_FIRST_DOWN, t, 0) == 0);
    CHECK(Clue1(E_NEXT_ACROSS, t, 0) == 1 && Clue1(E_NEXT_ACROSS, t, 1) == 2 &&
	  Clue1(E_NEXT_ACROSS, t, 2) == 0xffff);
    CHECK(Clue1(E_NEXT_DOWN, t, 1) == 2 && Clue1(E_NEXT_DOWN, t, 2) == 0xffff);
    CHECK(F(byte (*)(Token, word, word), E_CLUE_TOKEN_NUMBER)(t, ACROSS, 2) == 8 &&
	  F(byte (*)(Token, word, word), E_CLUE_TOKEN_NUMBER)(t, DOWN, 1) == 3);
    CHECK(F(word (*)(Token, word, byte), E_CLUE_NUMBER_TOKEN)(t, ACROSS, 6) == 1 &&
	  F(word (*)(Token, word, byte), E_CLUE_NUMBER_TOKEN)(t, DOWN, 4) == 2 &&
	  F(word (*)(Token, word, byte), E_CLUE_NUMBER_TOKEN)(t, DOWN, 9) == 0xffff);
    CHECK(F(word (*)(Token, word, word), E_CLUE_FIRST_CELL)(t, ACROSS, 1) == 7 &&
	  F(word (*)(Token, word, word), E_CLUE_FIRST_CELL)(t, ACROSS, 2) == 10 &&
	  F(word (*)(Token, word, word), E_CLUE_FIRST_CELL)(t, DOWN, 2) == 4);
    i = F(word (*)(Token, word, word, byte *), E_CLUE_TEXT)(t, ACROSS, 2, buf);
    CHECK(i == 13 && !memcmp(buf, "Question word", 13));
    i = F(word (*)(Token, word, word, byte *), E_CLUE_TEXT)(t, DOWN, 0, buf);
    CHECK(i == 8 && !memcmp(buf, "Bovine?!", 8));
    F(void (*)(Token, word, word *, word *), E_CELL_CLUES)(t, 9, &ac, &dn);
    CHECK(ac == 1);			/* "ONE": the clue of its first cell */
    F(void (*)(Token, word, word *, word *), E_CELL_CLUES)(t, 12, &ac, &dn);
    CHECK(ac == 2 && dn == 1);		/* the Y of WHY and of TOY */
    F(void (*)(Token, word, word *, word *), E_CELL_CLUES)(t, 15, &ac, &dn);
    CHECK(dn == 0);			/* the E of the first column */
    F(void (*)(Token, word, word *, word *), E_CELL_CLUES)(t, 19, &ac, &dn);
    CHECK(dn == 2);			/* the T of SEAT */

    /* the words */
    F(void (*)(Token, word, word, word *, word *), E_FIRST_LAST)(t, 1, ACROSS, &first, &last);
    CHECK(first == 0 && last == 2);
    F(void (*)(Token, word, word, word *, word *), E_FIRST_LAST)(t, 1, DOWN, &first, &last);
    CHECK(first == 1 && last == 1);
    F(void (*)(Token, word, word, word *, word *), E_FIRST_LAST)(t, 12, DOWN, &first, &last);
    CHECK(first == 2 && last == 12);
    F(void (*)(Token, word, word, word *, word *), E_FIRST_LAST)(t, 8, ACROSS, &first, &last);
    CHECK(first == 7 && last == 9);
    CHECK(F(word (*)(Token, word, word, word), E_OFFSET_SEL)(t, 0, ACROSS, 2) == 2);
    CHECK(F(word (*)(Token, word, word, word), E_OFFSET_SEL)(t, 2, DOWN, 12) == 2);
    CHECK(F(word (*)(Token, word, byte, word), E_CELL_GIVEN_OFFSET)(t, 0, 2, ACROSS) == 2 &&
	  F(word (*)(Token, word, byte, word), E_CELL_GIVEN_OFFSET)(t, 2, 2, DOWN) == 12 &&
	  F(word (*)(Token, word, byte, word), E_CELL_GIVEN_OFFSET)(t, 5, 0, DOWN) == 5);

    /* the user's letters */
    CHECK(F(word (*)(Token, word, word), E_CLUE_FIRST_EMPTY)(t, ACROSS, 0) == 0);
    F(void (*)(Token, word, byte), E_SET_USER)(t, 0, 'C');
    F(void (*)(Token, word, byte), E_SET_USER)(t, 1, 'A');
    CHECK(Byte1(E_GET_USER, t, 1) == 'A' && !(Byte1(E_GET_FLAGS, t, 1) & (CF_EMPTY | CF_WRONG)));
    CHECK(F(word (*)(Token, word, word), E_CLUE_FIRST_EMPTY)(t, ACROSS, 0) == 2);
    F(void (*)(Token, word, byte), E_SET_USER)(t, 2, 'X');
    CHECK(F(word (*)(Token, word, word), E_CLUE_FIRST_EMPTY)(t, ACROSS, 0) == 0xffff);
    CHECK(F(Boolean (*)(Token, word), E_VERIFY_CELL)(t, 1) == 0);
    CHECK(F(Boolean (*)(Token, word), E_VERIFY_CELL)(t, 2) != 0);
    CHECK(Byte1(E_GET_FLAGS, t, 2) & CF_WRONG);
    {
	word c = 0;

	CHECK(F(Boolean (*)(Token, word *), E_FIND_WRONG)(t, &c) != 0 && c == 2);
	CHECK(F(Boolean (*)(Token, word *), E_FIND_EMPTY)(t, &c) != 0 && c == 4);
	F(void (*)(Token, word), E_CLEAR_WRONG)(t, 0);
    }
    Void0(E_CLEAR_WRONG, t);
    CHECK(Byte1(E_GET_USER, t, 2) == ' ' && (Byte1(E_GET_FLAGS, t, 2) & CF_EMPTY) &&
	  !(Byte1(E_GET_FLAGS, t, 2) & CF_WRONG));
    Void1(E_HINTED, t, 1);
    CHECK(Byte1(E_GET_FLAGS, t, 1) & CF_HINTED);

    /* the whole board */
    CHECK(Bool0(E_ALL_FILLED, t) != 0 && Bool0(E_ALL_CORRECT, t) != 0 && Bool0(E_ALL_EMPTY, t) != 0);
    Fill(t, -1);
    CHECK(Bool0(E_ALL_FILLED, t) == 0 && Bool0(E_ALL_CORRECT, t) == 0);
    Void0(E_VERIFY_ALL, t);
    {
	word c = 7;

	CHECK(F(Boolean (*)(Token, word *), E_FIND_WRONG)(t, &c) == 0 && c == 7);
    }
    F(void (*)(Token, word, byte), E_SET_USER)(t, 8, 'Z');
    Void0(E_VERIFY_ALL, t);
    CHECK(Byte1(E_GET_FLAGS, t, 8) & CF_WRONG && Bool0(E_ALL_CORRECT, t) != 0);
    Fill(t, -1);
    CHECK(!(Byte1(E_GET_FLAGS, t, 8) & CF_WRONG) && Bool0(E_ALL_CORRECT, t) == 0);

    /* the cell data of the user's document: a letter and the flags a cell */
    memset(w, 0, sizeof(w));
    F(void (*)(Token, byte *), E_WRITE)(t, w);
    CHECK(w[0] == 'C' && w[1] == (CF_NUMBER) && w[2 * 3 + 1] == CF_HOLE);
    {
	Token t2 = 0;
	byte w2[2 * 20];

	CHECK(!ReadSource(&t2));
	F(void (*)(Token, const byte *), E_READ)(t2, w);
	CHECK(Byte1(E_GET_USER, t2, 4) == 'S' && Byte1(E_GET_FLAGS, t2, 3) == CF_HOLE &&
	      Bool0(E_ALL_CORRECT, t2) == 0);
	F(void (*)(Token, byte *), E_WRITE)(t2, w2);
	CHECK(!memcmp(w, w2, sizeof(w)));
	Void0(E_CLEAR_ALL, t2);
	CHECK(Bool0(E_ALL_EMPTY, t2) == 0 && Bool0(E_ALL_FILLED, t2) != 0 &&
	      Byte1(E_GET_USER, t2, 4) == ' ');
	Void0(E_CLEANUP, t2);
    }
    Void0(E_CLEANUP, t);
    Void0(E_CLEANUP, 0);

    /* lower case solution letters, a hole and a cell that is not there */
    BuildSource("cat.s\r\no.one\r\nwhy a\r\ne...t\r\n");
    CHECK(!ReadSource(&t));
    CHECK(Byte1(E_GET_SOLN, t, 0) == 'C' && Byte1(E_GET_FLAGS, t, 13) == CF_NON_EXISTENT);
    Void0(E_CLEANUP, t);

    /* a bad source: a character that is no letter, a clue of another type,
     * a clue of a number the grid has not */
    LASTERR = 0;
    BuildSource("CAT.S\r\nO.O1E\r\nWHY.A\r\nE...T\r\n");
    CHECK(ReadSource(&bad) && LASTERR == 2);
    Void0(E_CLEANUP, bad);
    BuildSource(grid);
    {
	static const char other[] = "2,1,6,Feline\r\n";
	word len = srcLen, at = 0;

	LASTERR = 0;
	/* the across clues of type 2: change the first type digit */
	while (memcmp(src + at, "1,1,6,Feline", 12))
	    at++;
	src[at] = '2';
	(void) other; (void) len;
	CHECK(ReadSource(&bad) && LASTERR == 2);
	Void0(E_CLEANUP, bad);
	src[at] = '1';
	src[at + 2] = '9';		/* number 9 has no cell numbered 9 ... */
	src[at + 2] = '7';		/* ... but 7 has */
	CHECK(!ReadSource(&bad));
	Void0(E_CLEANUP, bad);
	src[at + 2] = '3';
	src[at + 3] = '3';		/* 33: no such number */
	LASTERR = 0;
	CHECK(ReadSource(&bad) && LASTERR == 2);
	Void0(E_CLEANUP, bad);
    }
}

typedef struct {
    char copyright[100], title[100], author[100], source[100], rating[100];
    byte rows, cols;
} Header;

/* a puzzle of the sample files: the header and the engine as the file box
 * reads it, and what has to hold for any puzzle: every clue sits at a
 * numbered cell with its number, and every word of two cells or more has
 * a clue */
static void Geometry(Token t, int cols);
static void Sample(const char *name, int rows, int cols, const char *title)
{
    FileHandle fh;
    Header h;
    Token t = 0;
    byte buf[200];
    word c, clue, n[2] = { 0, 0 }, words[2] = { 0, 0 }, d;
    word cells;
    int dirs[2] = { 18, 20 };

    memset(&h, 0, sizeof(h));
    fh = FileOpen(name, FILE_DENY_NONE | FILE_ACCESS_R);
    CHECK(fh != 0);
    if (!fh)
	return;
    CHECK(!F(Boolean (*)(FileHandle, Header *, Token *), E_LOAD)(fh, &h, &t));
    FileClose(fh, FALSE);
    printf("%s: \"%s\" %dx%d \"%s\"\n", name, h.title, h.rows, h.cols, h.author);
    CHECK(h.rows == rows && h.cols == cols);
    CHECK(strstr(h.title, title) != 0);
    if (!t)
	return;
    Geometry(t, cols);
    cells = rows * cols;
    for (d = 0; d < 2; d++) {
	for (clue = F(word (*)(Token), d ? E_FIRST_DOWN : E_FIRST_ACROSS)(t);
	     clue != 0xffff;
	     clue = Clue1(d ? E_NEXT_DOWN : E_NEXT_ACROSS, t, clue)) {
	    word cell = F(word (*)(Token, word, word), E_CLUE_FIRST_CELL)(t, dirs[d], clue);
	    byte num = F(byte (*)(Token, word, word), E_CLUE_TOKEN_NUMBER)(t, dirs[d], clue);
	    word len = F(word (*)(Token, word, word, byte *), E_CLUE_TEXT)(t, dirs[d], clue, buf);

	    n[d]++;
	    CHECK(cell < cells && Byte1(E_CELL_NUMBER, t, cell) == num);
	    CHECK(len > 0 && len < 200);
	}
    }
    for (c = 0; c < cells; c++) {
	byte f = Byte1(E_GET_FLAGS, t, c);

	if ((f & (CF_HOLE | CF_NON_EXISTENT)) || !(f & CF_NUMBER))
	    continue;
	for (d = 0; d < 2; d++) {
	    word nx = Cell1(d ? E_NEXT_COL : E_NEXT_ROW, t, c);
	    word pv = Cell1(d ? E_PREV_COL : E_PREV_ROW, t, c);

	    if (pv != 0xffff && !(Byte1(E_GET_FLAGS, t, pv) & (CF_HOLE | CF_NON_EXISTENT)))
		continue;
	    if (nx != 0xffff && !(Byte1(E_GET_FLAGS, t, nx) & (CF_HOLE | CF_NON_EXISTENT)))
		words[d]++;
	}
    }
    printf("  clues across %d down %d, words %d %d\n", n[0], n[1], words[0], words[1]);
    CHECK(n[0] == words[0] && n[1] == words[1] && n[0] > 0 && n[1] > 0);
    /* every cell of a word has the clue of the word's first cell */
    for (c = 0; c < cells; c++) {
	if (Byte1(E_GET_FLAGS, t, c) & (CF_HOLE | CF_NON_EXISTENT))
	    continue;
	for (d = 0; d < 2; d++) {
	    word first, last, ac, dn, tok;

	    F(void (*)(Token, word, word, word *, word *), E_FIRST_LAST)(t, c, dirs[d], &first, &last);
	    if (first == last)
		continue;
	    F(void (*)(Token, word, word *, word *), E_CELL_CLUES)(t, c, &ac, &dn);
	    tok = d ? dn : ac;
	    CHECK(F(word (*)(Token, word, word), E_CLUE_FIRST_CELL)(t, dirs[d], tok) == first);
	}
    }
    /* the solution letters are what the checks compare with */
    for (c = 0; c < cells; c++)
	if (!(Byte1(E_GET_FLAGS, t, c) & (CF_HOLE | CF_NON_EXISTENT)))
	    F(void (*)(Token, word, byte), E_SET_USER)(t, c, Byte1(E_GET_SOLN, t, c));
    CHECK(Bool0(E_ALL_FILLED, t) == 0 && Bool0(E_ALL_CORRECT, t) == 0);
    Void0(E_CLEANUP, t);
}

/* the view and the board of a puzzle of cols columns (Board and GenView):
 * the sizes the 16-bit arithmetic gives, worked out by hand */
static void Geometry(Token t, int cols)
{
    byte rows, c;
    word doc, grid, cell, view, width;
    word (*calcView)(word, word, word, word *) = fn[E_VIEW_CELL];
    word (*whole)(word, word, word *, word *) = fn[E_WHOLE_VIEW];

    F(void (*)(Token, byte *, byte *), E_DIMENSIONS)(t, &rows, &c);
    CHECK(c == cols);
    /* the default cell: the grid is cols*23, the border 3 points */
    F(void (*)(word, word, word, word *, word *), E_BOUNDS)(23, c, 2, &doc, &grid);
    CHECK(grid == 23 * cols && doc == 23 * cols + 3);
    /* 300 wide: the cell the whole puzzle gets, and the view */
    view = whole(300, c, &width, &cell);
    CHECK(cell == 297 / cols && width == cell * cols && view == width + 3);
    CHECK(calcView(300, 1, c, &cell) == view && cell == 297 / cols);
    if (297 / cols < 23) {
	CHECK(calcView(300, 0, c, &cell) == 300 && cell == 23);
    } else {
	CHECK(calcView(300, 0, c, &cell) == view && cell == 297 / cols);
    }
    /* 600 wide: always the whole puzzle */
    view = calcView(600, 0, c, &cell);
    CHECK(cell == 597 / cols && view == cell * cols + 3);
    printf("geometry %d columns: 300 wide cell %u, 600 wide cell %u view %u\n",
	   cols, (unsigned) (297 / cols), (unsigned) cell, (unsigned) view);
}

static void PointSizes(void)
{
    word (*point)(word, byte) = fn[E_POINT_SIZE];

    /* the default cell has the default sizes */
    CHECK(point(23, 0) == 12 && point(23, 0x80) == 12);
    CHECK(point(23, 0x40) == 22);
    /* scaled: 30/23 times 12 (15.65) and 22 (28.69), 18/23 times 12 (9.39), 12/23 (under 16: no region number) times 22 (11.48) */
    CHECK(point(30, 0) == 15 && point(30, 0x40) == 28);
    CHECK(point(18, 0) == 9 && point(12, 0) == 11);
}

static void Samples(void)
{
    Sample("sample_c.000", 13, 13, "Sample Crossword");
    Sample("crossw_r.000", 11, 11, "for Kids");
    Sample("housewor.000", 21, 21, "Housework");
    Sample("minced_w.000", 21, 21, "Minced Words");
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "CWENGTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/cwordeng.geo", cwordeng_geode, cwordeng_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("sample_c.000", sample_c_data, sample_c_data_size);
    Put("crossw_r.000", crossw_r_data, crossw_r_data_size);
    Put("housewor.000", housewor_data, housewor_data_size);
    Put("minced_w.000", minced_w_data, minced_w_data_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    lib = GeodeUseLibrary("cwordeng.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("cwordeng.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i < E_COUNT; i++) {
	fn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(fn[i] != 0);
    }
    FileSetStandardPath(SP_TOP);
    PointSizes();
    Engine();
    Samples();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
