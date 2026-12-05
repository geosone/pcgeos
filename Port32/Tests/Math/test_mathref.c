/*
 * test_mathref.c -- the C port of the math library against the 16-bit
 * original: runs the cases of mathref_cases.h and compares every line
 * with the reference output GeosRef/mathref.txt (see GeosRef/README.md),
 * which is built into the program, so it runs on every host (DOS too).
 *
 *   test_mathref                compare, print the differing lines
 *   test_mathref -p             print the lines of the port
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "floatFloatToAscii.h"

extern const unsigned char mathref_txt[];
extern const unsigned long mathref_txt_size;

static unsigned long refPos;
static int printOnly, lines, fails;

/* the next reference line without the line end, skipping comments */
static int RefLine(char *buf, size_t size)
{
    size_t n;
    do {
        if (refPos >= mathref_txt_size)
            return 0;
        n = 0;
        while (refPos < mathref_txt_size && mathref_txt[refPos] != '\n') {
            if (n < size - 1 && mathref_txt[refPos] != '\r')
                buf[n++] = (char)mathref_txt[refPos];
            refPos++;
        }
        refPos++;                       /* the line end */
        buf[n] = 0;
    } while (buf[0] == '#');
    return 1;
}

static void put(const char *s)
{
    char want[512];
    lines++;
    if (printOnly) {
        puts(s);
        return;
    }
    if (!RefLine(want, sizeof want)) {
        if (fails++ < 50)
            printf("extra: %s\n", s);
        return;
    }
    if (strcmp(s, want) != 0 && fails++ < 50)
        printf("port: %s\nref:  %s\n", s, want);
}

#include "mathref_cases.h"

int main(int argc, char **argv)
{
    char rest[512];

    printOnly = argc > 1 && strcmp(argv[1], "-p") == 0;
    FpReset();
    MrRunAll();
    if (printOnly)
        return 0;
    while (RefLine(rest, sizeof rest))
        if (fails++ < 50)
            printf("missing: %s\n", rest);
    printf("%d lines, %d differ from the 16-bit original\n", lines, fails);
    return fails ? 1 : 0;
}
