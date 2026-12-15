/*
 * test_thumbdb.c -- the thumbnail database library (thumbdb.lib,
 * Breadbox), called through its entries (ProcGetLibraryEntry, the order
 * of thumbdb32.gp) in a booted kernel: a thumbnail made from a graphics
 * string (two color halves) is stored under a file's name, size and
 * date, found, drawn into a bitmap (the halves have their colors, the
 * size is 88 wide), a different size is not found, the item is removed;
 * an item survives that the library is freed and used again (the
 * "Thumbnail Database" file in PRIVDATA).
 */
#define XLAT		thumbdb
#define XLAT_TOP	"THUMBTOP"
#define XLAT_VM		"THUMBDB.VM"
#include "test_xlatbitmap.h"

enum { E_CREATE, E_FIND, E_DRAW, E_REMOVE };
enum { TE_OK, TE_NOSEM, TE_NODB, TE_WRONGSRC, TE_NOITEM, TE_NOTHUMB };
#define TST_GSTRING	2
#define THJ_LEFT	0
#define TVJ_TOP		0


typedef int (_pascal *CreateFn)(char *, dword, dword, VMFileHandle,
				VMBlockHandle, word);
typedef byte (_pascal *FindFn)(char *, dword, dword);
typedef int (_pascal *DrawFn)(GStateHandle, int, int, byte, byte, char *,
			      dword, dword);
typedef int (_pascal *RemoveFn)(char *, dword, dword);

static CreateFn create;
static FindFn find;
static DrawFn draw;
static RemoveFn rem;

static void Entries(void)
{
    create = ProcGetLibraryEntry(xlat, E_CREATE);
    find = ProcGetLibraryEntry(xlat, E_FIND);
    draw = ProcGetLibraryEntry(xlat, E_DRAW);
    rem = ProcGetLibraryEntry(xlat, E_REMOVE);
    CHECK(create && find && draw && rem);
}

/* 160 x 80: the left half red, the right half green */
static VMBlockHandle HalvesString(void)
{
    VMBlockHandle block = 0;
    GStateHandle gs = GrCreateGString(vm, GST_VMEM, &block);

    GrSetAreaColor(gs, CF_INDEX, C_RED, 0, 0);
    GrFillRect(gs, 0, 0, 80, 80);
    GrSetAreaColor(gs, CF_INDEX, C_GREEN, 0, 0);
    GrFillRect(gs, 80, 0, 160, 80);
    GrEndGString(gs);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    return block;
}

static unsigned Pixel(VMBlockHandle bm, int x, int y)
{
    void *elem;
    word size;
    unsigned v;

    HugeArrayLock(vm, bm, y, &elem, &size);
    v = ((const byte *) elem)[x];
    HugeArrayUnlock(elem);
    return v;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    int e2;
    VMBlockHandle str, bm;
    GStateHandle gs;
    unsigned left, right;
    char name[] = "holiday.jpg";
    dword date = 0x2a2f1234;

    (void) argc;
    /* no database of an earlier run (the run tree stays) */
    {
	char old[512], *slash;

	strncpy(old, argv[0], sizeof(old) - 64);
	old[sizeof(old) - 64] = 0;
	slash = strrchr(old, '/');
	if (!slash || (strrchr(old, '\\') && strrchr(old, '\\') > slash))
	    slash = strrchr(old, '\\');
	if (slash)
	    slash[1] = 0;
	else
	    old[0] = 0;
	strcat(old, "THUMBTOP/PRIVDATA/Thumbnail Database");
	remove(old);
    }
    if (XlatBoot(argv))
	return 1;
    Entries();
    if (fails)
	return XlatDone();

    str = HalvesString();
    CHECK(str != 0);
    CHECK(!find(name, 5000, date));
    e2 = create(name, 5000, date, vm, str, TST_GSTRING);
    CHECK(e2 == TE_OK);
    CHECK(find(name, 5000, date));
    CHECK(!find(name, 5001, date));
    CHECK(!find(name, 5000, date + 1));
    CHECK(!find("other.jpg", 5000, date));
    e2 = create(name, 5000, date, vm, str, 77);
    CHECK(e2 == TE_OK);
    CHECK(create("x.jpg", 1, 1, vm, str, 77) == TE_WRONGSRC);

    /* drawn into a bitmap of its own: left red, right green */
    bm = GrCreateBitmap(BMF_8BIT, 100, 100, vm, 0, &gs);
    CHECK(bm != 0 && gs != 0);
    GrSetAreaColor(gs, CF_INDEX, C_WHITE, 0, 0);
    GrFillRect(gs, 0, 0, 100, 100);
    CHECK(draw(gs, 0, 0, THJ_LEFT, TVJ_TOP, name, 5000, date) == TE_OK);
    CHECK(draw(gs, 0, 0, THJ_LEFT, TVJ_TOP, name, 5001, date) == TE_NOTHUMB);
    GrDestroyBitmap(gs, BMD_LEAVE_DATA);
    left = Pixel(bm, 10, 10);
    right = Pixel(bm, 80, 10);
    printf("thumbnail pixels: left %u right %u, outside %u %u\n", left,
	   right, Pixel(bm, 95, 10), Pixel(bm, 10, 90));
    CHECK(left == C_RED && right == C_GREEN);
    CHECK(Pixel(bm, 95, 10) == C_WHITE && Pixel(bm, 10, 90) == C_WHITE);

    /* the item survives freeing and using the library again */
    GeodeFreeLibrary(xlat);
    FileSetStandardPath(SP_SYSTEM);
    xlat = GeodeUseLibrary("thumbdb.geo", 0, 0, &e);
    FileSetStandardPath(SP_TOP);
    CHECK(xlat != 0);
    if (xlat) {
	Entries();
	CHECK(find(name, 5000, date));
	CHECK(rem(name, 5000, date) == TE_OK);
	CHECK(!find(name, 5000, date));
	CHECK(rem(name, 5000, date) == TE_NOITEM);
    }
    return XlatDone();
}
