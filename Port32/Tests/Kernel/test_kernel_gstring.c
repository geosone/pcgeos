/*
 * test_kernel_gstring.c -- walking graphics strings element by element
 * (GrGetGStringElement, GrSetGStringPos, GrParseGString in
 * Library/Kernel/Graphics/graphicsString.c) on every host.
 *
 * The same drawing is recorded in a GST_CHUNK, a GST_VMEM string and
 * read back as a GST_PTR string.  As in the 16-bit kernel,
 * GrGetGStringElement does NOT move past the element it returns: a loop
 * that calls it without GrSetGStringPos(GSSPT_SKIP_1) gets the same
 * element for ever.  (The ResEdit print test once ran into that.)
 * Checked, for each of the three kinds:
 *   - the opcodes and sizes of the elements, up to GR_END_GSTRING;
 *   - the same element twice in a row, until skipped;
 *   - a buffer too small for the element: it is cut, the size is whole;
 *   - GSSPT_BEGINNING and GSSPT_END; GSSPT_RELATIVE (CHUNK and PTR: by
 *     elements);
 *   - the elements in the chunk add up to the size of the chunk;
 *   - GrParseGString counts what the walk counted.
 * The GEOS top directory is GSTOP next to the program.
 */
#include "kernelC.h"
#include "ghal.h"
#include "hostfs.h"
#include <graphics.h>
#include <gstring.h>
#include <color.h>
#include <vm.h>
#include <lmem.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
static const char *curKind = "";
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s (%s)\n", __LINE__, #c, curKind); } \
    } while (0)

static char top[260];

static void RemoveTree(const char *path)
{
    ghal_dir *d;
    ghal_fs_info info;
    char name[260], sub[400];

    if (ghal_fs_opendir(path, &d) == GHAL_OK) {
	while (ghal_fs_readdir(d, name, sizeof(name), &info) == GHAL_OK) {
	    sprintf(sub, "%s%c%s", path, HostFSSep(), name);
	    if (info.attrs & GHAL_FS_ATTR_DIR)
		RemoveTree(sub);
	    else {
		ghal_fs_set_attrs(sub, 0);
		ghal_fs_delete(sub);
	    }
	}
	ghal_fs_closedir(d);
    }
    ghal_fs_rmdir(path);
}

/* what is drawn: its opcodes and element sizes */
static const struct {
    byte op;
    word size;
} drawn[] = {
    { GR_SET_AREA_COLOR, 4 },
    { GR_FILL_RECT, 9 },
    { GR_SET_LINE_COLOR, 4 },
    { GR_DRAW_LINE, 9 },
    { GR_DRAW_TEXT, 9 },		/* 7 and the two characters of "Hi" */
    { GR_DRAW_LINE, 9 },
    { GR_END_GSTRING, 1 }
};
#define N_DRAWN	(sizeof(drawn) / sizeof(drawn[0]))

static void Record(GStateHandle gs)
{
    GrSetAreaColor(gs, CF_RGB, 0xff, 0, 0);
    GrFillRect(gs, 0, 0, 10, 10);
    GrSetLineColor(gs, CF_RGB, 0, 0xff, 0);
    GrDrawLine(gs, 0, 20, 20, 20);
    GrDrawText(gs, 0, 25, "Hi", 0);
    GrDrawLine(gs, 5, 5, 6, 7);
}

static word nOutput, nAll;
static Boolean CountAll(void *element)
{
    (void) element;
    nAll++;
    return FALSE;
}
static Boolean CountOutput(void *element)
{
    (void) element;
    nOutput++;
    return FALSE;
}

/* the walk and the other checks, for a string of any kind; bytes is
 * what the elements add up to, 0 where there is no way to know */
static void Walk(const char *kind, GStateHandle g, GStateHandle gs,
	 	 Boolean hasEnd)
{
    byte buf[64], small[3];
    word n, i, sum = 0;
    GStringElement op;

    curKind = kind;
    /* the walk */
    for (i = 0; i < N_DRAWN; i++) {
	memset(buf, 0xaa, sizeof(buf));
	op = GrGetGStringElement(g, gs, sizeof(buf), buf, &n);
	CHECK(op == drawn[i].op);
	CHECK(n == drawn[i].size);
	CHECK(buf[0] == drawn[i].op);
	sum = (word) (sum + n);
	if ((unsigned) i + 1 < N_DRAWN) {
	    /* again, the same one: GrGetGStringElement does not skip */
	    word n2 = 0;
	    byte again[64];

	    CHECK(GrGetGStringElement(g, gs, sizeof(again), again, &n2) ==
		  drawn[i].op && n2 == n && !memcmp(again, buf, n));
	    GrSetGStringPos(gs, GSSPT_SKIP_1, 0);
	}
    }
    CHECK(sum == 4 + 9 + 4 + 9 + 9 + 9 + 1);
    /* a cut copy */
    GrSetGStringPos(gs, GSSPT_BEGINNING, 0);
    GrSetGStringPos(gs, GSSPT_SKIP_1, 0);	/* the FillRect */
    memset(small, 0x55, sizeof(small));
    op = GrGetGStringElement(g, gs, sizeof(small), small, &n);
    CHECK(op == GR_FILL_RECT && n == 9 && small[0] == GR_FILL_RECT);
    GrSetGStringPos(gs, GSSPT_BEGINNING, 0);
    op = GrGetGStringElement(g, gs, 0, NULL, &n);	/* size only */
    CHECK(op == GR_SET_AREA_COLOR && n == 4);
    /* relative: three elements on, from the second */
    GrSetGStringPos(gs, GSSPT_SKIP_1, 0);
    GrSetGStringPos(gs, GSSPT_RELATIVE, 3);
    op = GrGetGStringElement(g, gs, sizeof(buf), buf, &n);
    CHECK(op == drawn[4].op && n == drawn[4].size);
    /* the end (a pointer string has none to seek) */
    if (hasEnd) {
	GrSetGStringPos(gs, GSSPT_END, 0);
	op = GrGetGStringElement(g, gs, sizeof(buf), buf, &n);
	CHECK(op == GR_END_GSTRING);
    }
    /* parsing counts them all, from the start (and plays on from the
     * position the walk left) */
    GrSetGStringPos(gs, GSSPT_BEGINNING, 0);
    nAll = 0;
    GrParseGString(0, gs, GSC_OUTPUT | GSC_ATTR, CountAll);
    CHECK(nAll == 6);		/* two colors, the rect, two lines, the text */
    GrSetGStringPos(gs, GSSPT_BEGINNING, 0);
    nOutput = 0;
    GrParseGString(0, gs, GSC_OUTPUT, CountOutput);
    CHECK(nOutput == 4);	/* FillRect, two lines and the text */
}

int main(int argc, char **argv)
{
    GStateHandle g, gs, ld;
    VMFileHandle vm;
    VMBlockHandle vb;
    MemHandle blk;
    ChunkHandle ch = 0;
    char *slash;
    byte *p, *copy;
    word size;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    kernelCurrentGeode = 0x2340;
    strncpy(top, argv[0], sizeof(top) - 8);
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash)
	strcpy(slash + 1, "GSTOP");
    else
	strcpy(top, "GSTOP");
    RemoveTree(top);
    CHECK(ghal_fs_mkdir(top) == GHAL_OK);
    FileSetTopHostPath(top);
    KernelThreadInit(PRIORITY_STANDARD);

    g = GrCreateState(0);

    /* in a chunk */
    blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    gs = GrCreateGString(blk, GST_CHUNK, &ch);
    CHECK(gs && ch);
    Record(gs);
    CHECK(GrEndGString(gs) == GSET_NO_ERROR);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    ld = GrLoadGString(blk, GST_CHUNK, ch);
    Walk("chunk", g, ld, TRUE);
    GrDestroyGString(ld, 0, GSKT_LEAVE_DATA);

    /* the elements add up to the chunk, and are those of a pointer
     * string (a copy of the chunk) */
    MemLock(blk);
    size = LMemGetChunkSizeHandles(blk, ch);
    CHECK(size == 4 + 9 + 4 + 9 + 9 + 9 + 1);
    copy = malloc(size);
    p = LMemDerefHandles(blk, ch);
    memcpy(copy, p, size);
    MemUnlock(blk);
    ld = GrLoadGStringPtr(copy);
    Walk("ptr", g, ld, FALSE);
    GrDestroyGString(ld, 0, GSKT_LEAVE_DATA);
    free(copy);
    LMemFreeHandles(blk, ch);

    /* in a VM file, a huge array of elements */
    vm = VMOpen("G.VM", 0, VMO_CREATE_ONLY, 0);
    CHECK(vm != 0);
    gs = GrCreateGString(vm, GST_VMEM, &vb);
    CHECK(gs && vb);
    Record(gs);
    CHECK(GrEndGString(gs) == GSET_NO_ERROR);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    ld = GrLoadGString(vm, GST_VMEM, vb);
    Walk("vmem", g, ld, TRUE);
    GrDestroyGString(ld, 0, GSKT_LEAVE_DATA);
    CHECK(VMClose(vm, FALSE) == 0);

    GrDestroyState(g);
    RemoveTree(top);
    if (fails) {
	printf("%d failures\n", fails);
	return 1;
    }
    printf("OK\n");
    return 0;
}
