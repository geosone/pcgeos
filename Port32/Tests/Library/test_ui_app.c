/*
 * test_ui_app.c -- the UI as a process and the life of an application
 * (Library/User: UserClass, GenProcessClass, GenApplicationClass,
 * UserLoadApplication): the test boots the UI as the kernel does
 * (BootLoadUI); its process starts the system with the specific UI
 * tspui (Geode/tspui.goc), a screen on the memory video driver vidmem
 * whose root window is the test's, its own application and field, the
 * system field, and the application uiapp (Geode/uiapp.goc, a
 * GenProcessClass process) of "[ui] execOnStartup".  The process geode
 * uahost (Geode/uahost.goc) checks the system and launches uiapp
 * through the UI; uiapp reports the steps of its process to uahost.
 *
 * The steps:
 *   - booted: the flow object, the specific UI, the system with a
 *     screen (registered by the specific UI: the pointer on its root
 *     window), the UI's own field and application, the system field,
 *     the mouse driver; uiapp of execOnStartup on the default field,
 *     the UI its parent;
 *   1. the system checked; uiapp quit by the user: it exits, the UI
 *      hears of it and tells the field and GCNSLT_APPLICATION;
 *   2. uiapp launched through the UI with an acknowledgement;
 *   3. it is up (the field's lists, its state, the acknowledgement);
 *      quit by the user: the quit levels, the detach, the close, the
 *      shutdown, the final detach; it exits;
 *   10 to 13: launched again; its process detached, not quit: it
 *      saves itself to a state file in SP_STATE (a value of an object,
 *      its extra state block); restored from the file (the value and
 *      the block back, AAF_RESTORING_FROM_STATE); quit, which deletes
 *      the file;
 *   14 to 17: launched again; a place for it in the field's restart
 *      list, its process detached: its instance reference with the
 *      state file in the list; the field restarts it from there
 *      (MSG_GEN_FIELD_RESTORE_APPS); quit;
 *   18, 19: the field's default launcher; quit;
 *   20 to 22: launched again (its options load); its init file category
 *      and help type, no transparent detach list, its options reset
 *      and saved (the options lists told), a status dropped because
 *      the list changed meanwhile (GCNLSF_IGNORE_IF_STATUS_TRANSITIONING),
 *      one set once the queue is through; its features and level
 *      through tables (an object usable, then not); monikers from
 *      the token database (step 29: VMDT_TOKEN, an unknown token, an
 *      object not usable); quit;
 *   23 to 26: the field in the transparent launch mode; launched, its
 *      process detached: its transparent state file; opened again,
 *      which restores it from that file; quit, which deletes it;
 *   4. launched again, not on top;
 *   5. up; the UI's process detached: the system detaches the fields
 *      (uiapp's process detached, not quit), then the UI as an
 *      application; the UI lets go of the system and ends its process,
 *      the caller acked;
 *   6. the library stays without its process and system.
 */
#include "kernelC.h"
#include <Internal/videoDr.h>
#include <Internal/im.h>
#include <geosdriver.h>
#include <initfile.h>
#include <sysstats.h>
#include <ghal.h>

#include <stdio.h>
#include <stdint.h>
#include <string.h>

extern const unsigned char ui_geode[], uahost_geode[], uiapp_geode[],
			   uaspace_geode[], tspui_geode[], vidmem_geode[];
extern const unsigned long ui_geode_size, uahost_geode_size,
			   uiapp_geode_size, uaspace_geode_size,
			   tspui_geode_size, vidmem_geode_size;

/* as uiapp.goh */
enum {
    UAE_ATTACH, UAE_OPEN_APP, UAE_ACTIVE_ATTACH, UAE_ACTIVE_DETACH,
    UAE_STARTUP_ATTACH, UAE_STARTUP_SHUTDOWN, UAE_DETACH, UAE_CLOSE_APP,
    UAE_REAL_DETACH, UAE_FINAL_DETACH, UAE_QUIT, UAE_QUIT_ACK, UAE_VALUE,
    UAE_EXTRA, UAE_OPTIONS, UAE_NOTIFY, UAE_FEATURE, UAE_ROTATE,
    UAE_COUNT
};
#define UA_SAVED_VALUE	0x5a5a
#define UA_STATE_FILE	"uiapp_00.sta"
#define AAF_RESTORING_FROM_STATE	0x8000

/* as uahost.goc */
typedef struct {
    GeodeHandle	UAH_process;
    word	UAH_attached;
    word	UAH_checks, UAH_fails, UAH_failLine;
    word	UAH_events[UAE_COUNT];
    word	UAH_lastData[UAE_COUNT];
    word	UAH_loads;
    GeodeHandle	UAH_loaded;
    word	UAH_loadError, UAH_loadID;
    GeodeHandle	UAH_app;
    word	UAH_acks;
    word	UAH_started, UAH_exited;
    GeodeHandle	UAH_lastExited;
    word	UAH_failLines[8];
    word	UAH_iacp[6];
} UAHostState;

/* as tspui.goh */
typedef struct {
    WindowHandle	TSS_root;
    WindowHandle	TSS_win;
    word		TSS_builds[3];
    word		TSS_draws[3];
    word		TSS_greyDraws;
    word		TSS_monikers;
    word		TSS_buttons;
    word		TSS_sysBuilds[3];
    word		TSS_fieldAttaches;
    word		TSS_orders;
    word		TSS_aboutToDetach;
    word		TSS_fieldDetaches;
    word		TSS_sysExcls;
    word		TSS_busy, TSS_notBusy;
    word		TSS_sysFocusEvents;
    word		TSS_appStartups;
    word		TSS_appAttaches;
    word		TSS_appOpenCompletes;
    word		TSS_appToTop;
    word		TSS_appBusy, TSS_appNotBusy;
    word		TSS_appDetachPending;
    word		TSS_appCloseCompletes;
    word		TSS_appShutdowns;
    word		TSS_appIgnoreInput;
    word		TSS_screenBuilds;
    word		TSS_ptrShows, TSS_ptrHides;
} TSState;

static int fails;

static void Check(int ok, int line, const char *what)
{
    if (!ok) {
	fails++;
	printf("FAIL line %d: %s\n", line, what);
    }
}
#define CHECK(c) Check(!!(c), __LINE__, #c)

#define WAIT_FOR(cond) \
    do { int n_; for (n_ = 0; n_ < 500 && !(cond); n_++) TimerSleep(1); \
    } while (0)

#define GEODE	0x2340

static UAHostState *st;

static void Events(void)
{
    int i;

    printf("events:");
    for (i = 0; i < UAE_COUNT; i++)
	printf(" %u", st->UAH_events[i]);
    printf("\n");
}

/* uiapp's state file in SP_STATE */
/* uiapp's transparent state file: its permanent name and extension,
 * " (transparent)" */
#define UA_TRANSPARENT_STATE_FILE	"uiapp   app  (transparent)"

static int FileInStateExists(const char *name)
{
    FileHandle fh;

    FilePushDir();
    FileSetStandardPath(SP_STATE);
    fh = FileOpen(name, FILE_ACCESS_R | FILE_DENY_NONE);
    if (fh)
	FileClose(fh, FALSE);
    FilePopDir();
    return fh != 0;
}

static int StateFileExists(void)
{
    return FileInStateExists(UA_STATE_FILE);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

int main(int argc, char **argv)
{
    char top[300], *slash;
    GeodeHandle host, sp, ui;
    GeodeLoadError e;
    TSState *ts;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    kernelCurrentGeode = GEODE;
    KernelThreadInit(PRIORITY_STANDARD);
    KernelTimerInit();
    /* a file system for the state files: PRIVDATA/STATE beside the test
     * (no state file of an earlier run) */
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash)
	strcpy(slash + 1, "UAPTOP");
    else
	strcpy(top, "UAPTOP");
    (void) ghal_fs_mkdir(top);
    FileSetTopHostPath(top);
    (void) FileCreateDir("\\PRIVDATA");
    (void) FileCreateDir("\\PRIVDATA\\STATE");
    FileSetStandardPath(SP_STATE);
    (void) FileDelete(UA_STATE_FILE);
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("uahost", uahost_geode, uahost_geode_size);
    GeodeRegisterImage("uiapp", uiapp_geode, uiapp_geode_size);
    GeodeRegisterImage("uaspace", uaspace_geode, uaspace_geode_size);
    GeodeRegisterImage("tspui", tspui_geode, tspui_geode_size);
    GeodeRegisterImage("vidmem", vidmem_geode, vidmem_geode_size);
    InitFileWriteString("ui", "generic", "ui");
    InitFileWriteString("ui", "specific", "tspui");
    InitFileWriteString("ui", "execOnStartup", "uiapp");
    InitFileWriteString("screen 0", "driver", "vidmem");
    InitFileWriteString("screen 0", "device", "memory");
    /* no file system here: no clipboard file */
    InitFileWriteBoolean("ui", "noClipboard", TRUE);

    /* tspui has the UI as a library: a library only, its process ends */
    sp = GeodeUseLibrary("tspui", 0, 0, NULL);
    CHECK(sp != 0);
    if (!sp)
	return 1;
    WAIT_FOR(!(GeodeGetInfo(Find("ui      "), GGIT_ATTRIBUTES, NULL) &
	       GA_PROCESS));
    CHECK(!(GeodeGetInfo(Find("ui      "), GGIT_ATTRIBUTES, NULL) &
	    GA_PROCESS));
    CHECK(!SysGetInfo(SGIT_UI_PROCESS));
    GeodeFreeLibrary(sp);
    CHECK(!Find("ui      ") && !Find("tspui   "));

    /* booted: the system started, uiapp of execOnStartup up */
    BootLoadUI();
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0 && ui == Find("ui      "));
    WAIT_FOR(Find("tspui   "));
    sp = GeodeUseLibrary("tspui", 0, 0, NULL);
    ts = ProcGetLibraryEntry(sp, 8);	/* tspState */
    WAIT_FOR(Find("uiapp   ") && ts->TSS_appOpenCompletes == 2 &&
	     ts->TSS_appNotBusy == 2);
    printf("booted: screens %u, opens %u\n", ts->TSS_screenBuilds,
	   ts->TSS_appOpenCompletes);
    CHECK(ts->TSS_screenBuilds == 1);
    CHECK(ts->TSS_sysBuilds[2] >= 1);
    CHECK(GeodeGetDefaultDriver(GDDT_VIDEO) == Find("vidmem  "));
    /* the screen's root window, the pointer hidden, then shown by the
     * flow object */
    CHECK(ts->TSS_root != 0);
    CHECK(ts->TSS_ptrHides >= 1 && ts->TSS_ptrShows >= 1);
    CHECK(Find("uiapp   ") != 0);
    /* the UI's application and uiapp: started, attached, opened */
    CHECK(ts->TSS_appStartups == 2 && ts->TSS_appAttaches == 2);
    CHECK(ts->TSS_appToTop == 2);

    host = GeodeLoad("uahost", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(host != 0);
    if (!host) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(host, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(host, 1);
    WAIT_FOR(st->UAH_attached);

    /* 1: the system; uiapp quit: the UI hears of the exit */
    step(1);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited);
    CHECK(!Find("uiapp   "));
    CHECK(st->UAH_exited == 1 && st->UAH_lastExited != 0);
    CHECK(st->UAH_events[UAE_ATTACH] == 0);	/* not ours to hear */

    /* 2, 3: through the UI; up, acknowledged, quit */
    step(2);
    WAIT_FOR(ts->TSS_appOpenCompletes == 3 && ts->TSS_appNotBusy == 3 &&
	     st->UAH_loads && st->UAH_events[UAE_ACTIVE_ATTACH]);
    CHECK(st->UAH_events[UAE_ATTACH] == 1 && st->UAH_events[UAE_OPEN_APP] == 1);
    CHECK(st->UAH_events[UAE_STARTUP_ATTACH] == 1 &&
	  st->UAH_events[UAE_ACTIVE_ATTACH] == 1);
    CHECK(ts->TSS_appToTop == 3);
    CHECK(st->UAH_started >= 1);
    step(3);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 2);
    CHECK(!Find("uiapp   ") && st->UAH_exited == 2);
    CHECK(st->UAH_lastExited == st->UAH_app);
    Events();
    CHECK(st->UAH_events[UAE_QUIT] == 5 && st->UAH_events[UAE_QUIT_ACK] == 5);
    CHECK(st->UAH_events[UAE_DETACH] == 1 &&
	  st->UAH_events[UAE_ACTIVE_DETACH] == 1);
    CHECK(st->UAH_events[UAE_CLOSE_APP] == 1 &&
	  st->UAH_events[UAE_REAL_DETACH] == 1 &&
	  st->UAH_events[UAE_FINAL_DETACH] == 1);
    CHECK(st->UAH_events[UAE_STARTUP_SHUTDOWN] == 1);

    /* 7 to 9: launched by IACP for a connection to its token; a
     * message over the connection, the client leaves, quit */
    step(7);
    WAIT_FOR(ts->TSS_appOpenCompletes == 4 && ts->TSS_appNotBusy == 4);
    CHECK(ts->TSS_appOpenCompletes == 4);
    /* (it has no host to report its steps to: the launch block is
     * IACP's) */
    CHECK(st->UAH_events[UAE_OPEN_APP] == 1);
    step(8);
    WAIT_FOR(st->UAH_iacp[4]);
    /* (the application hears that we left, and leaves too) */
    { int k; for (k = 0; k < 30; k++) TimerSleep(1); }
    step(9);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 3);
    CHECK(!Find("uiapp   ") && st->UAH_exited == 3);
    printf("IACP: connection %u, servers %u, the application's %u (%u in "
	   "application mode), completed %u, left %u\n", st->UAH_iacp[0],
	   st->UAH_iacp[1], st->UAH_iacp[2], st->UAH_iacp[3],
	   st->UAH_iacp[4], st->UAH_iacp[5]);

    /* 10 to 13: a state file; restored from it; quit */
    step(10);
    WAIT_FOR(ts->TSS_appOpenCompletes == 5 && ts->TSS_appNotBusy == 5 &&
	     st->UAH_events[UAE_OPEN_APP] == 2);
    CHECK(st->UAH_events[UAE_OPEN_APP] == 2);
    CHECK(st->UAH_lastData[UAE_VALUE] == 0 && st->UAH_lastData[UAE_EXTRA] == 0);
    CHECK(!StateFileExists());
    step(11);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 4 && st->UAH_acks == 1);
    CHECK(!Find("uiapp   ") && st->UAH_acks == 1);
    CHECK(st->UAH_events[UAE_QUIT] == 5 && st->UAH_events[UAE_DETACH] == 2 &&
	  st->UAH_events[UAE_CLOSE_APP] == 2);
    CHECK(StateFileExists());
    step(12);
    WAIT_FOR(ts->TSS_appOpenCompletes == 6 && ts->TSS_appNotBusy == 6 &&
	     st->UAH_events[UAE_OPEN_APP] == 3);
    CHECK(st->UAH_events[UAE_OPEN_APP] == 3);
    CHECK(st->UAH_lastData[UAE_OPEN_APP] & AAF_RESTORING_FROM_STATE);
    CHECK(st->UAH_lastData[UAE_VALUE] == UA_SAVED_VALUE);
    CHECK(st->UAH_lastData[UAE_EXTRA] == 1);
    step(13);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 5);
    CHECK(!Find("uiapp   ") && st->UAH_exited == 5);
    CHECK(!StateFileExists());
    printf("state file: restored value %#x, extra %u\n",
	   st->UAH_lastData[UAE_VALUE], st->UAH_lastData[UAE_EXTRA]);

    /* 14 to 17: the field's restart list; restarted by the field (the
     * restored uiapp reports to the field, its launcher, not to us) */
    step(14);
    WAIT_FOR(ts->TSS_appOpenCompletes == 7 && ts->TSS_appNotBusy == 7 &&
	     st->UAH_events[UAE_OPEN_APP] == 4);
    CHECK(st->UAH_events[UAE_OPEN_APP] == 4);
    step(15);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 6 && st->UAH_acks == 2);
    CHECK(!Find("uiapp   ") && st->UAH_acks == 2);
    CHECK(StateFileExists());
    step(16);
    WAIT_FOR(Find("uiapp   ") && ts->TSS_appOpenCompletes == 8 &&
	     ts->TSS_appNotBusy == 8);
    CHECK(Find("uiapp   ") && ts->TSS_appOpenCompletes == 8);
    step(17);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 7);
    CHECK(!Find("uiapp   ") && st->UAH_exited == 7);
    CHECK(!StateFileExists());

    /* 18, 19: the field's default launcher, uiapp (its events are not
     * counted: uahost did not launch it); quit */
    step(18);
    WAIT_FOR(Find("uiapp   ") && ts->TSS_appOpenCompletes == 9 &&
	     ts->TSS_appNotBusy == 9);
    CHECK(Find("uiapp   ") && ts->TSS_appOpenCompletes == 9);
    step(19);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 8);
    CHECK(!Find("uiapp   ") && st->UAH_exited == 8);

    /* 20 to 22: the options, the init file category, the statuses */
    {
	word opts = st->UAH_events[UAE_OPTIONS];

	step(20);
	WAIT_FOR(ts->TSS_appOpenCompletes == 10 && ts->TSS_appNotBusy == 10);
	CHECK(Find("uiapp   "));
	/* the options loaded: the startup options list */
	CHECK(st->UAH_events[UAE_OPTIONS] == opts + 1 &&
	      st->UAH_lastData[UAE_OPTIONS] == 1);
	step(21);
	WAIT_FOR(st->UAH_events[UAE_OPTIONS] == opts + 5 &&
		 st->UAH_events[UAE_NOTIFY] >= 1 &&
		 st->UAH_events[UAE_FEATURE] >= 2 &&
		 st->UAH_events[UAE_ROTATE] >= 1);
	{ int k; for (k = 0; k < 10; k++) TimerSleep(1); }
	/* reset, then saved: to both lists, the startup list first */
	CHECK(st->UAH_events[UAE_OPTIONS] == opts + 5 &&
	      st->UAH_lastData[UAE_OPTIONS] == 0x12);
	/* the feature on, the level changed: usable, then not */
	CHECK(st->UAH_events[UAE_FEATURE] == 2 &&
	      st->UAH_lastData[UAE_FEATURE] == 0);
	/* the hard icon bar's function */
	CHECK(st->UAH_events[UAE_ROTATE] == 1);
	/* the first status dropped, the second set */
	CHECK(st->UAH_events[UAE_NOTIFY] == 1 &&
	      st->UAH_lastData[UAE_NOTIFY] == 2);
	/* monikers from the token database */
	step(29);
	step(22);
	WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 9);
	CHECK(!Find("uiapp   ") && st->UAH_exited == 9);
	CHECK(st->UAH_events[UAE_NOTIFY] == 2 &&
	      st->UAH_lastData[UAE_NOTIFY] == 3);
	printf("options: %u reports, statuses %u (last %u)\n",
	       st->UAH_events[UAE_OPTIONS], st->UAH_events[UAE_NOTIFY],
	       st->UAH_lastData[UAE_NOTIFY]);
    }

    /* 23 to 26: the transparent launch mode */
    step(23);
    WAIT_FOR(ts->TSS_appOpenCompletes == 11 && ts->TSS_appNotBusy == 11 &&
	     st->UAH_events[UAE_OPEN_APP] == 6);
    CHECK(st->UAH_events[UAE_OPEN_APP] == 6);
    /* no transparent state file yet: opened, not restored */
    CHECK(!(st->UAH_lastData[UAE_OPEN_APP] & AAF_RESTORING_FROM_STATE));
    step(24);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 10 && st->UAH_acks == 3);
    CHECK(!Find("uiapp   ") && st->UAH_acks == 3);
    CHECK(FileInStateExists(UA_TRANSPARENT_STATE_FILE));
    step(25);
    WAIT_FOR(ts->TSS_appOpenCompletes == 12 && ts->TSS_appNotBusy == 12 &&
	     st->UAH_events[UAE_OPEN_APP] == 7);
    CHECK(st->UAH_events[UAE_OPEN_APP] == 7);
    CHECK(st->UAH_lastData[UAE_OPEN_APP] & AAF_RESTORING_FROM_STATE);
    CHECK(st->UAH_lastData[UAE_VALUE] == UA_SAVED_VALUE);
    step(26);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 11);
    CHECK(!Find("uiapp   ") && st->UAH_exited == 11);
    CHECK(!FileInStateExists(UA_TRANSPARENT_STATE_FILE));
    printf("transparent: restored value %#x\n", st->UAH_lastData[UAE_VALUE]);

    /* the heap size: [heapspace] (the test boots without KernelBoot) */
    {
	sdword size;

	InitFileWriteBoolean("heapspace", "heapSpaceLimitsEnforced", FALSE);
	InitHeapSize();
	CHECK(!heapSpaceLimitsEnforced);
	InitFileDeleteEntry("heapspace", "heapSpaceLimitsEnforced");
	InitHeapSize();
	CHECK(heapSpaceLimitsEnforced);
	size = heapSize;
	InitFileWriteInteger("heapspace", "heapAdjustment", (word) -100);
	InitFileWriteInteger("heapspace", "concurrency", 5);
	InitHeapSize();
	/* one more application's reserve (32K + 50K) */
	CHECK(heapSize == size - 100 - 82);
	InitFileDeleteEntry("heapspace", "heapAdjustment");
	InitFileDeleteEntry("heapspace", "concurrency");
	InitHeapSize();
	CHECK(heapSize == size);
	printf("heap size: %ld K\n", (long) size);
    }

    /* 27, 28: uiapp up again, on the transparent detach list; uaspace
     * (100K) loaded with too small a heap.  In use: the UI and uiapp,
     * 160,000 bytes each (no heapspace given), 198K each with error
     * checking (156K without); uaspace's 113K (100K). */
    step(27);
    WAIT_FOR(ts->TSS_appOpenCompletes == 13 && ts->TSS_appNotBusy == 13 &&
	     st->UAH_events[UAE_OPEN_APP] == 8);
    CHECK(st->UAH_events[UAE_OPEN_APP] == 8);
    step(28);
    {
	sdword size = heapSize;
	GeodeHandle gh;
	ReservationHandle r2 = 0;
	int k;

	/* not even without uiapp: refused, uiapp left alone */
	heapSize = 250;
	gh = GeodeLoad("uaspace", GA_PROCESS | GA_APPLICATION, 0,
		       PRIORITY_STANDARD, 0, &e);
	CHECK(!gh && e == GLE_INSUFFICIENT_HEAP_SPACE);
	for (k = 0; k < 10; k++)
	    TimerSleep(1);
	CHECK(Find("uiapp   ") && st->UAH_exited == 11);
	/* without uiapp: loaded, uiapp detached transparently (it saves
	 * itself to its transparent state file) */
	heapSize = 350;
	gh = GeodeLoad("uaspace", GA_PROCESS | GA_APPLICATION, 0,
		       PRIORITY_STANDARD, 0, &e);
	CHECK(gh != 0);
	WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 12);
	CHECK(!Find("uiapp   ") && st->UAH_exited == 12);
	CHECK(FileInStateExists(UA_TRANSPARENT_STATE_FILE));
	/* a reservation of uaspace: made with room, refused without
	 * (nothing left to detach), given back; one left to its exit */
	heapSize = size;
	if (gh) {
	    word k = GeodeCoreOf(gh)->GC_heapSpace;
	    ReservationHandle r;

	    r = GeodeRequestSpace(50, gh);
	    CHECK(r != 0 && GeodeCoreOf(gh)->GC_heapSpace == k + 50);
	    heapSize = 350;
	    CHECK(!GeodeRequestSpace(1000, gh));
	    CHECK(GeodeCoreOf(gh)->GC_heapSpace == k + 50);
	    heapSize = size;
	    if (r)
		GeodeReturnSpace(r);
	    CHECK(GeodeCoreOf(gh)->GC_heapSpace == k);
	    r2 = GeodeRequestSpace(20, gh);
	    CHECK(r2 != 0 && HandleEntryOf(r2)->HE_type == SIG_RESERVATION);
	}
	heapSpaceLimitsEnforced = FALSE;
	if (gh) {
	    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(gh, 0),
			 KMSG_META_DETACH, &dp, sizeof(dp), NULL, 0);
	    WAIT_FOR(!Find("uaspace "));
	    CHECK(!Find("uaspace "));
	    /* its reservation freed with it */
	    CHECK(!HandleEntryPeek(r2) ||
		  HandleEntryPeek(r2)->HE_type != SIG_RESERVATION);
	}
    }
    /* 25, 26 again: restored from that file, quit */
    step(25);
    WAIT_FOR(ts->TSS_appOpenCompletes == 14 && ts->TSS_appNotBusy == 14 &&
	     st->UAH_events[UAE_OPEN_APP] == 9);
    CHECK(st->UAH_events[UAE_OPEN_APP] == 9);
    CHECK(st->UAH_lastData[UAE_OPEN_APP] & AAF_RESTORING_FROM_STATE);
    step(26);
    WAIT_FOR(!Find("uiapp   ") && st->UAH_exited == 13);
    CHECK(!Find("uiapp   ") && st->UAH_exited == 13);
    CHECK(!FileInStateExists(UA_TRANSPARENT_STATE_FILE));

    /* 4, 5: again, not on top; the UI detached */
    step(4);
    WAIT_FOR(ts->TSS_appOpenCompletes == 15 && ts->TSS_appNotBusy == 15 &&
	     st->UAH_events[UAE_OPEN_APP] == 10);
    printf("to top: %u\n", ts->TSS_appToTop);
    CHECK(ts->TSS_appToTop == 14);
    CHECK(st->UAH_events[UAE_OPEN_APP] == 10);
    step(5);
    WAIT_FOR(st->UAH_acks == 4 && !(GeodeGetInfo(ui, GGIT_ATTRIBUTES, NULL) &
			       GA_PROCESS));
    CHECK(st->UAH_acks == 4);
    CHECK(!Find("uiapp   ") && st->UAH_exited == 14);
    CHECK(!(GeodeGetInfo(ui, GGIT_ATTRIBUTES, NULL) & GA_PROCESS));
    Events();
    /* uiapp detached, not quit */
    CHECK(st->UAH_events[UAE_QUIT] == 25 && st->UAH_events[UAE_DETACH] == 10);
    CHECK(st->UAH_events[UAE_CLOSE_APP] == 10 &&
	  st->UAH_events[UAE_FINAL_DETACH] == 10);
    /* its state file of this detach */
    CHECK(StateFileExists());
    /* the UI's application and the fourteen uiapps shut down */
    CHECK(ts->TSS_appShutdowns == 15);
    CHECK(ts->TSS_fieldDetaches == 2);

    /* 6: the library stays */
    step(6);
    printf("geode checks: %u, failed %u (first at uahost.goc line %u)\n",
	   st->UAH_checks, st->UAH_fails, st->UAH_failLine);
    {
	int i;

	for (i = 0; i < st->UAH_fails && i < 8; i++)
	    printf("  failed: uahost.goc line %u\n", st->UAH_failLines[i]);
    }
    CHECK(st->UAH_checks >= 40 && !st->UAH_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(host, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("uahost  "));
    CHECK(!Find("uahost  "));
    GeodeFreeLibrary(sp);
    CHECK(!Find("ui      ") && !Find("tspui   "));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
