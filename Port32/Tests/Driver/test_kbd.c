/*
 * test_kbd.c -- the C keyboard driver (Driver/Keyboard) in the C kernel.
 *
 * The boot loads kbd.geo (US) as "[keyboard] driver" from
 * SP_KEYBOARD_DRIVERS, the default keyboard driver; the test loads
 * kbde_gr.geo (German extended) itself.  It makes a queue their output,
 * sends key events and reads the scan codes (MSG_IM_KBD_SCAN) from the
 * queue.  The key events are HID events through ghal_input, or on dos32
 * the PC keyboard's scan codes through the 8042 (IRQ 1, port 60h).
 * Each scan code goes through DR_KBD_XLATE_SCAN, as the input manager
 * does it:
 *   - US: letters, <Shift>, <Caps Lock>, <Ctrl>, the cursor keys (0xe0),
 *     the keypad with and without <Num Lock>, <Pause> (0xe1), the state
 *     returned by DR_KBD_GET_KBD_STATE;
 *   - the input manager: with the output the IM's thread, the driver's
 *     monitor turns the scan codes into MSG_META_KBD_CHAR, which the
 *     IM sends to its output (ImGrabInput);
 *   - German with keyboardAltGr: z and y swapped, the dead accent (the
 *     acute and e give e acute), <Alt Gr>-q gives @.
 */
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/kbdDr.h>
#include <Internal/im.h>
#include <initfile.h>
#include <input.h>
#include <char.h>
#include <timer.h>
#include <lmem.h>

#include <stdio.h>
#include <string.h>

typedef struct { byte scan; word un, sh; } LayoutRow;
#include "kbd_layouts.h"

#define LAYOUT(g, d) extern const unsigned char g##_geode[];\
	extern const unsigned long g##_geode_size;
LAYOUTS
#undef LAYOUT

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static QueueHandle q;
static DriverInfoStruct *dis;

static char top[260], sep = '/';

/* a file of the top, written by the host before the boot */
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

/* the next scan code in the queue; 0 if none */
static word NextScan(void)
{
    EventHandle ev;
    const byte *p;
    dword size;
    Message m;
    word w;

    if (!GeodeInfoQueue(q))
	return 0;
    ev = QueueGetMessage(q);
    m = ObjGetMessageInfo(ev, NULL);
    p = KernelEventParams(ev, &size);
    w = size >= 2 ? *(const word *) p : 0xffff;
    ObjFreeMessage(ev);
    CHECK(m == MSG_IM_KBD_SCAN);
    return w;
}

typedef struct {
    word scan;		/* as the queue gave it */
    Boolean data;	/* a character */
    word ch;		/* <CharacterSet><char> */
    byte flags;		/* CharFlags */
    byte shift;		/* ShiftState */
    byte toggle;	/* ToggleState */
    word bp;		/* ToggleState, scan code */
} Key;

/* DR_KBD_XLATE_SCAN of the next scan code */
static Key Xlate(void)
{
    DriverRegs r;
    Key k;

    memset(&r, 0, sizeof(r));
    memset(&k, 0, sizeof(k));
    k.scan = NextScan();
    r.DR_cx = k.scan;
    CHECK(!DriverCall(dis, DR_KBD_XLATE_SCAN, &r));
    k.data = (r.DR_ax & 0xff) != 0;
    if (k.data)
	CHECK(r.DR_di == IM_META_KBD_CHAR);
    k.ch = (word) r.DR_cx;
    k.flags = (byte) r.DR_dx;
    k.shift = (byte) (r.DR_dx >> 8);
    k.toggle = (byte) r.DR_bp;
    k.bp = (word) r.DR_bp;
    return k;
}

/* DR_KBD_CHECK_SHORTCUT of a key press: the offset in the table, or -1 */
static int Shortcut(Key k, const word *tab, word n)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = n;
    r.DR_cx = k.ch;
    r.DR_dx = (word) (k.flags | (k.shift << 8));
    r.DR_bp = k.bp;
    r.DR_dsSi = (void *) tab;
    return DriverCall(dis, DR_KBD_CHECK_SHORTCUT, &r) ? (int) r.DR_si : -1;
}

#ifdef GEOS_HOST_DOS32
/*
 * dos32: the driver reads the PC's keyboard (IRQ 1, port 60h).  A key
 * event is its scan code (set 1) written into the 8042's output buffer
 * as if the keyboard had sent it (command d2h): a real interrupt.
 */
static void Kbc(byte b)
{
    long n;

    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 2); n++)
	;
    ghal_io_out8(0x64, 0xd2);
    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 2); n++)
	;
    ghal_io_out8(0x60, b);
    /* until the interrupt took it */
    for (n = 0; n < 1000000L && (ghal_io_in8(0x64) & 1); n++)
	;
    CHECK(!(ghal_io_in8(0x64) & 1));
}

static void Hid(word usage, int down)
{
    static const struct { byte usage, ext, code; } set1[] = {
	{ 0x04, 0, 0x1e }, { 0x08, 0, 0x12 }, { 0x14, 0, 0x10 },
	{ 0x1c, 0, 0x15 }, { 0x1d, 0, 0x2c }, { 0x1e, 0, 0x02 },
	{ 0x2e, 0, 0x0d }, { 0x39, 0, 0x3a }, { 0x4c, 1, 0x53 },
	{ 0x52, 1, 0x48 }, { 0x53, 0, 0x45 }, { 0x60, 0, 0x48 },
	{ 0xe0, 0, 0x1d }, { 0xe1, 0, 0x2a }, { 0xe2, 0, 0x38 },
	{ 0xe6, 1, 0x38 },
	/* the keys of the layout test (kbd_layouts.h) */
	{ 0x2f, 0, 0x1a }, { 0x30, 0, 0x1b }, { 0x31, 0, 0x2b },
	{ 0x33, 0, 0x27 }, { 0x34, 0, 0x28 }, { 0x35, 0, 0x29 },
	{ 0x36, 0, 0x33 }, { 0x37, 0, 0x34 }, { 0x38, 0, 0x35 },
	{ 0x64, 0, 0x56 }
    };
    unsigned i;

    if (usage == 0x48) {
	/* <Pause>: all on the press, nothing on the release */
	static const byte pause[] = { 0xe1, 0x1d, 0x45, 0xe1, 0x9d, 0xc5 };
	if (down)
	    for (i = 0; i < sizeof(pause); i++)
		Kbc(pause[i]);
	return;
    }
    for (i = 0; i < sizeof(set1) / sizeof(set1[0]); i++)
	if (set1[i].usage == usage) {
	    if (set1[i].ext)
		Kbc(0xe0);
	    Kbc((byte) (set1[i].code | (down ? 0 : 0x80)));
	    return;
	}
    CHECK(!"a key the test knows");
}
#else
/* post a HID key event */
static void Hid(word usage, int down)
{
    ghal_input_event e;

    memset(&e, 0, sizeof(e));
    e.page = GHAL_HID_PAGE_KEYBOARD;
    e.usage = usage;
    e.value = down;
    e.source = GHAL_INPUT_SOURCE_KEYBOARD;
    CHECK(ghal_input_post(&e, 1) == GHAL_OK);
}
#endif

/* a key pressed and released: the character of the press */
static Key Tap(word usage)
{
    Key k, up;

    Hid(usage, 1);
    Hid(usage, 0);
    k = Xlate();
    up = Xlate();
    CHECK(k.flags & CF_FIRST_PRESS);
    CHECK(up.flags & CF_RELEASE);
    CHECK((up.scan & 0xff) == ((k.scan & 0xff) | 0x80));
    return k;
}

/* HID usages */
#define H_A	0x04
#define H_E	0x08
#define H_Q	0x14
#define H_Y	0x1c
#define H_Z	0x1d
#define H_1	0x1e
#define H_EQUAL	0x2e	/* the acute on a German keyboard */
#define H_CAPS	0x39
#define H_PAUSE	0x48
#define H_DEL	0x4c
#define H_UP	0x52
#define H_NUM	0x53
#define H_KP8	0x60
#define H_LCTRL	0xe0
#define H_LSHIFT 0xe1
#define H_LALT	0xe2
#define H_RALT	0xe6

static GeodeHandle Load(const char *file)
{
    GeodeLoadError e = GLE_OK;
    GeodeHandle drv;
    DriverRegs r;

    if (file) {
	FileSetStandardPath(SP_KEYBOARD_DRIVERS);
	drv = GeodeUseDriver(file, 0, 0, &e);
    } else
	drv = GeodeGetDefaultDriver(GDDT_KEYBOARD);

    CHECK(drv != 0);
    if (!drv) {
	printf("%s: GeodeLoadError %d\n", file ? file : "boot", (int) e);
	return 0;
    }
    dis = GeodeInfoDriver(drv);
    CHECK(dis && dis->DIS_driverType == DRIVER_TYPE_INPUT);
    memset(&r, 0, sizeof(r));
    r.DR_bx = q;
    CHECK(!DriverCall(dis, DR_KBD_CHANGE_OUTPUT, &r));
    CHECK(r.DR_bx == ImInfoInputProcess());	/* the IM's thread */
    return drv;
}

static void TestUS(void)
{
    GeodeHandle drv = Load(NULL);	/* the boot's */
    DriverRegs r;
    Key k;

    if (!drv)
	return;
    k = Tap(H_A);
    CHECK(k.scan == 0x1e && k.data && k.ch == 'a' && !k.shift);
    k = Tap(H_1);
    CHECK(k.scan == 0x02 && k.ch == '1');

    /* <Shift>: a modifier, then A without <Shift> in the state */
    Hid(H_LSHIFT, 1);
    k = Xlate();
    CHECK(k.scan == 0x2a && (k.flags & CF_STATE_KEY));
    k = Tap(H_A);
    CHECK(k.ch == 'A' && !(k.shift & SS_LSHIFT));
    k = Tap(H_1);
    CHECK(k.ch == '!');
    Hid(H_LSHIFT, 0);
    k = Xlate();
    CHECK(k.scan == 0xaa && (k.flags & CF_RELEASE));
    CHECK(Tap(H_A).ch == 'a');

    /* <Caps Lock> */
    k = Tap(H_CAPS);
    CHECK(k.toggle & TS_CAPSLOCK);
    k = Tap(H_A);
    CHECK(k.ch == 'A' && (k.toggle & TS_CAPSLOCK));
    CHECK(Tap(H_1).ch == '1');
    Tap(H_CAPS);
    CHECK(Tap(H_A).ch == 'a');

    /* <Ctrl>-a: the character a with <Ctrl> in the state */
    Hid(H_LCTRL, 1);
    Xlate();
    k = Tap(H_A);
    CHECK(k.ch == 'a' && (k.shift & SS_LCTRL));
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DR_KBD_GET_KBD_STATE, &r));
    CHECK((r.DR_ax & 0xff) == SS_LCTRL && r.DR_bx == q);
    Hid(H_LCTRL, 0);
    Xlate();

    /* the cursor keys of the extended keyboard and <Del> */
    k = Tap(H_UP);
    CHECK(k.scan == 0xe048 && k.ch == ((CS_CONTROL << 8) | VC_UP) &&
	  (k.flags & CF_EXTENDED));
    k = Tap(H_DEL);
    CHECK(k.scan == 0xe053 && k.ch == ((CS_CONTROL << 8) | VC_DEL));

    /* the keypad: a cursor key, a digit with <Num Lock> */
    k = Tap(H_KP8);
    CHECK(k.scan == 0x48 && k.ch == ((CS_CONTROL << 8) | VC_UP));
    k = Tap(H_NUM);
    CHECK(k.toggle & TS_NUMLOCK);
    k = Tap(H_KP8);
    CHECK((k.ch & 0xff) == '8');
    Tap(H_NUM);

    /* shortcuts: by character and modifiers, or (KS_PHYSICAL) by key */
    {
	static const word tab[] = {
	    KS_CTRL | 'a',
	    KS_PHYSICAL | KS_CTRL | 'q',
	    KS_PHYSICAL | ((CS_CONTROL & 0x0f) << 8) | VC_UP,
	    KS_SHIFT | 'A',
	    KS_PHYSICAL | KS_ALT | '1'
	};
	Key ui;

	CHECK(Shortcut(Tap(H_A), tab, 5) == -1);
	Hid(H_LCTRL, 1);
	Xlate();
	CHECK(Shortcut(Tap(H_A), tab, 5) == 0);
	CHECK(Shortcut(Tap(H_Q), tab, 5) == 2);
	CHECK(Shortcut(Tap(H_1), tab, 5) == -1);
	CHECK(Shortcut(Tap(H_UP), tab, 5) == -1);	/* <Ctrl> is extra */
	Hid(H_LCTRL, 0);
	Xlate();
	/* <Shift>-a is the character A, <Shift> listed */
	Hid(H_LSHIFT, 1);
	Xlate();
	CHECK(Shortcut(Tap(H_A), tab, 5) == 6);
	/* the key of 1 with <Alt> and <Shift>: <Shift> is extra */
	Hid(H_LSHIFT, 0);
	Xlate();
	Hid(H_LALT, 1);
	Xlate();
	CHECK(Shortcut(Tap(H_1), tab, 5) == 8);
	CHECK(Shortcut(Tap(H_1), tab, 4) == -1);	/* a shorter table */
	Hid(H_LALT, 0);
	Xlate();
	/* the cursor key, and the keypad's unless it means the digit */
	CHECK(Shortcut(Tap(H_UP), tab, 5) == 4);
	CHECK(Shortcut(Tap(H_KP8), tab, 5) == 4);
	Tap(H_NUM);
	CHECK(Shortcut(Tap(H_KP8), tab, 5) == -1);
	CHECK(Shortcut(Tap(H_UP), tab, 5) == 4);
	Tap(H_NUM);
	/* a UI function is never one */
	ui = Tap(H_A);
	ui.ch = (CS_UI_FUNCS << 8) | 'a';
	CHECK(Shortcut(ui, tab, 5) == -1);
    }

    /* <Pause>: e1 1d 45 e1 9d c5, nothing on the release */
    Hid(H_PAUSE, 1);
    Hid(H_PAUSE, 0);
    CHECK(NextScan() == 0xe11d);
    CHECK(NextScan() == 0x0045);
    CHECK(NextScan() == 0xe19d);
    CHECK(NextScan() == 0x00c5);
    CHECK(!GeodeInfoQueue(q));

    /* no output: no scan codes */
    memset(&r, 0, sizeof(r));
    r.DR_bx = 0xffff;
    CHECK(!DriverCall(dis, DR_KBD_CHANGE_OUTPUT, &r) && r.DR_bx == q);
    Hid(H_A, 1);
    Hid(H_A, 0);
    CHECK(!GeodeInfoQueue(q));
    memset(&r, 0, sizeof(r));
    r.DR_bx = ImInfoInputProcess();	/* back to the IM */
    DriverCall(dis, DR_KBD_CHANGE_OUTPUT, &r);
}

/* the next event of the queue, waiting for the IM's thread */
static Message NextEvent(word *cx, word *dx)
{
    EventHandle ev;
    const word *p;
    dword size;
    Message m;
    int n;

    for (n = 0; n < 200 && !GeodeInfoQueue(q); n++)
	TimerSleep(1);
    if (!GeodeInfoQueue(q))
	return 0;
    ev = QueueGetMessage(q);
    m = ObjGetMessageInfo(ev, NULL);
    p = KernelEventParams(ev, &size);
    *cx = size >= 2 ? p[0] : 0;
    *dx = size >= 4 ? p[1] : 0;
    ObjFreeMessage(ev);
    return m;
}

/* the whole way: HID event, scan code to the IM, the driver's monitor,
 * MSG_META_KBD_CHAR to the output of the IM */
static void TestIM(void)
{
    word cx, dx;

    CHECK(ImGrabInput(ConstructOptr(q, 0)));
    CHECK(!ImGrabInput(ConstructOptr(q, 1)));	/* taken */
    Hid(H_A, 1);
    Hid(H_A, 0);
    CHECK(NextEvent(&cx, &dx) == IM_META_KBD_CHAR && cx == 'a' &&
	  (dx & CF_FIRST_PRESS));
    CHECK(NextEvent(&cx, &dx) == IM_META_KBD_CHAR && cx == 'a' &&
	  (dx & CF_RELEASE));
    Hid(H_LSHIFT, 1);
    Hid(H_1, 1);
    Hid(H_1, 0);
    Hid(H_LSHIFT, 0);
    CHECK(NextEvent(&cx, &dx) == IM_META_KBD_CHAR && (dx & CF_STATE_KEY));
    CHECK(NextEvent(&cx, &dx) == IM_META_KBD_CHAR && cx == '!');
    CHECK(NextEvent(&cx, &dx) == IM_META_KBD_CHAR && cx == '!');
    CHECK(NextEvent(&cx, &dx) == IM_META_KBD_CHAR && (dx & CF_RELEASE));
    ImReleaseInput(ConstructOptr(q, 0));
    Hid(H_A, 1);
    Hid(H_A, 0);
    TimerSleep(5);
    CHECK(!GeodeInfoQueue(q));		/* no output */
}

static void TestGerman(void)
{
    GeodeHandle drv;
    Key k;

    InitFileWriteBoolean("keyboard", "keyboardAltGr", TRUE);
    drv = Load("kbde_gr.geo");
    if (!drv)
	return;
    /* z and y change places */
    k = Tap(H_Z);
    CHECK(k.scan == 0x2c && k.ch == 'y');
    k = Tap(H_Y);
    CHECK(k.scan == 0x15 && k.ch == 'z');

    /* the dead acute, then e: e acute */
    k = Tap(H_EQUAL);
    CHECK(k.scan == 0x0d && (k.flags & CF_TEMP_ACCENT));
    k = Tap(H_E);
    CHECK(k.ch == C_LE_ACUTE);
    CHECK(Tap(H_E).ch == 'e');

    /* <Alt Gr>-q: @ */
    Hid(H_RALT, 1);
    k = Xlate();
    CHECK(k.scan == 0xe038 && (k.flags & CF_STATE_KEY));
    k = Tap(H_Q);
    CHECK(k.ch == C_AT_SIGN);
    Hid(H_RALT, 0);
    Xlate();
    CHECK(Tap(H_Q).ch == 'q');
    GeodeFreeDriver(drv);
    InitFileDeleteEntry("keyboard", "keyboardAltGr");
}


/* scan code -> HID usage of the keys in kbd_layouts.h */
static word UsageOf(byte scan)
{
    static const struct { byte scan, usage; } t[] = {
	{ 0x02, 0x1e }, { 0x10, 0x14 }, { 0x15, 0x1c }, { 0x1a, 0x2f },
	{ 0x1b, 0x30 }, { 0x27, 0x33 }, { 0x28, 0x34 }, { 0x29, 0x35 },
	{ 0x2b, 0x31 }, { 0x2c, 0x1d }, { 0x33, 0x36 }, { 0x34, 0x37 },
	{ 0x35, 0x38 }, { 0x56, 0x64 }
    };
    unsigned i;

    for (i = 0; i < sizeof(t) / sizeof(t[0]); i++)
	if (t[i].scan == scan)
	    return t[i].usage;
    CHECK(!"a key of the table");
    return 0;
}

/* one layout: its device name, and the characters of its keys against
 * the table read from the asm map by Port32/tools/kmaprows.awk */
static void TestLayout(const char *geode, const char *device,
		       const LayoutRow *rows, unsigned n)
{
    char file[32];
    GeodeHandle drv;
    unsigned i;
    int bad = 0;

    sprintf(file, "%s.geo", geode);
    drv = Load(file);
    if (!drv)
	return;
    {
	DriverExtendedInfoStruct *deis = (DriverExtendedInfoStruct *) dis;

	CHECK((dis->DIS_driverAttributes & DA_HAS_EXTENDED_INFO) &&
	      deis->DEIS_resource != 0);
	if (deis->DEIS_resource) {
	    DriverExtendedInfoTable *t = MemLock(deis->DEIS_resource);
	    word *names = LMemDerefHandles(deis->DEIS_resource,
					   t->DEIT_ChunkHandle);
	    const char *nm = LMemDerefHandles(deis->DEIS_resource, names[0]);

	    if (t->DEIT_numDevices != 1 || strcmp(nm, device)) {
		printf("%s: device \"%s\" (%u), wanted \"%s\"\n", geode, nm,
		       t->DEIT_numDevices, device);
		bad++;
	    }
	    MemUnlock(deis->DEIS_resource);
	}
    }
    for (i = 0; i < n; i++) {
	word u = UsageOf(rows[i].scan);
	Key k;

	k = Tap(u);
	if (k.scan != rows[i].scan || (k.ch & 0xff) != rows[i].un) {
	    printf("%s: scan %02x unshifted %04x, wanted %02x\n", geode,
		   rows[i].scan, k.ch, rows[i].un);
	    bad++;
	}
	Hid(H_LSHIFT, 1);
	Xlate();
	k = Tap(u);
	Hid(H_LSHIFT, 0);
	Xlate();
	if (k.scan != rows[i].scan || (k.ch & 0xff) != rows[i].sh) {
	    printf("%s: scan %02x shifted %04x, wanted %02x\n", geode,
		   rows[i].scan, k.ch, rows[i].sh);
	    bad++;
	}
    }
    CHECK(!bad);
    GeodeFreeDriver(drv);
}

static void TestLayouts(void)
{
#define LAYOUT(g, d) TestLayout(#g, d, rows_##g, \
				sizeof(rows_##g) / sizeof(rows_##g[0]));
    LAYOUTS
#undef LAYOUT
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    static const char ini[] = "[keyboard]\r\ndriver = kbd.geo\r\n";

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GKBTOP");
    } else
	strcpy(top, "GKBTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/KBD", NULL, 0);
#define LAYOUT(g, d) Put("SYSTEM/KBD/" #g ".geo", g##_geode, g##_geode_size);
    LAYOUTS
#undef LAYOUT
    Put("geos.ini", ini, sizeof(ini) - 1);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(GeodeGetDefaultDriver(GDDT_KEYBOARD) != 0);
    q = GeodeAllocQueue();
    TestUS();
    TestGerman();
    TestIM();
    TestLayouts();
    GeodeFreeQueue(q);
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
