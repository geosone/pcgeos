#define _GNU_SOURCE		/* (setenv) */
/*
 * test_wclock.c -- World Clock (Appl/WClock, wclock.geo), started as the UI
 * starts an application ("[ui] execOnStartup = wclock", Motif on the host
 * video driver).  The data file world.wcm of the product files is put in
 * USERDATA/WCLOCK, the app reads it; this test parses the file itself (an
 * independent parser) and checks (Port32/ABI.md 13fg):
 *  - the header, the count of the cities and their order (the names index
 *    sorted), the countries, the time zones, the map
 *  - the time zone of places of the map against a polygon test of its own
 *  - NormalizeTimeDate and DaysInMonth against a calendar (days since an
 *    epoch)
 *  - the time as text of a city against the same arithmetic
 *  - the state the app made (the default cities of the file) and the
 *    monikers of the clock's objects (driver wctest)
 * and quit.
 */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WC_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(wclock) X(wctest)
#define WC_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
WC_EMBEDDED(WC_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char world_wcm[];
extern const unsigned long world_wcm_size;

/* as wctest.goc */
typedef struct {
    GeodeHandle	WCTS_process;
    unsigned short WCTS_attached;
    unsigned short WCTS_checks, WCTS_fails, WCTS_failLine;
    char	WCTS_home[64], WCTS_dest[64], WCTS_zone[64];
    unsigned short WCTS_vals[16];
    unsigned short WCTS_in[4];
} WCTState;

/* as wcInt.goh */
#pragma pack(push, 1)
typedef struct {
    unsigned short versionWCM;
    short datelinePosition;
    unsigned short worldWidth, timeZoneCount, defaultHomeCity,
	defaultDestinationCity, defaultTimeZone;
} DataVars;
typedef struct {
    unsigned short year;
    unsigned char month, day, dayOfWeek;
    signed char hours, minutes;
} WCDate;
typedef struct {
    unsigned char changeCity;
    unsigned short homeCityPtr;
    short homeCityTimeZone;
    unsigned short homeCityX, homeCityY, destCityPtr;
    short destCityTimeZone;
    unsigned short destCityX, destCityY;
    short selectedTimeZone;
    unsigned char citySummerTime, systemClockCity, citySelection, userCities;
    short userCityTimeZone;
    unsigned short userCityX, userCityY;
    char userCityName[18 + 1 + 8];
    unsigned char userCityMode, haveTitleBar, formfactor, uiMinimized;
    unsigned short tempUserCityX, tempUserCityY, userSelectedCity;
} SavedHead;
#pragma pack(pop)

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

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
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

static void ClearDir(const char *dirName)
{
    char path[300], name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, dirName);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	if (name[0] == '.')
	    continue;
	snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	(void) ghal_fs_delete(file);
    }
    ghal_fs_closedir(dir);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

/* ---------------------------------------------------------------------
 * the independent parser of world.wcm
 * ------------------------------------------------------------------- */

static unsigned rd(const unsigned char *p)
{
    return p[0] | (p[1] << 8);
}

static struct {
    unsigned version, dateline, width, nzones, defHome, defDest, defTz;
    const unsigned char *map, *zones, *cities;
    unsigned mapSize, zonesSize, citiesSize;
    unsigned ncities, ncountries;
    unsigned cityOff[1200];		/* offsets in the cities block */
} F;

static void ParseFile(void)
{
    const unsigned char *p = world_wcm;
    unsigned off;
    const unsigned char *c;

    F.version = rd(p);
    F.dateline = rd(p + 2);
    F.width = rd(p + 4);
    F.nzones = rd(p + 6);
    F.defHome = rd(p + 8);
    F.defDest = rd(p + 10);
    F.defTz = rd(p + 12);
    p += 14;
    F.mapSize = rd(p);
    F.map = p + 2;
    p += 2 + F.mapSize;
    F.zonesSize = rd(p);
    F.zones = p + 2;
    p += 2 + F.zonesSize;
    F.citiesSize = rd(p);
    F.cities = p + 2;
    /* the cities: name, country, x, y */
    for (off = 0, F.ncities = 0; off < F.citiesSize; F.ncities++) {
	F.cityOff[F.ncities] = off;
	c = F.cities + off;
	c += strlen((const char *) c) + 1;
	c += strlen((const char *) c) + 1;
	c += 4;
	off = c - F.cities;
    }
}

static const char *CityName(unsigned i)
{
    return (const char *) F.cities + F.cityOff[i];
}

static const char *CityCountry(unsigned i)
{
    const char *n = CityName(i);

    return n + strlen(n) + 1;
}

static void CityXY(unsigned i, unsigned *x, unsigned *y)
{
    const char *c = CityCountry(i);

    c += strlen(c) + 1;
    *x = rd((const unsigned char *) c);
    *y = rd((const unsigned char *) c + 2);
}

/* the zone i of the file: the element, its points */
static const unsigned char *Zone(unsigned i)
{
    return F.zones + rd(F.zones + 2 * i);
}

/* a point-in-polygon test of its own (even-odd, crossing number of the
 * ray to the right of the point, in doubles) */
static int InPoly(const unsigned char *z, int px, int py)
{
    unsigned n = z[6], i, j;
    const unsigned char *pts = z + 7;
    int in = 0;

    for (i = 0, j = n - 1; i < n; j = i++) {
	int xi = (short) rd(pts + 4 * i), yi = (short) rd(pts + 4 * i + 2);
	int xj = (short) rd(pts + 4 * j), yj = (short) rd(pts + 4 * j + 2);

	if ((yi > py) != (yj > py)) {
	    double x = xi + (double) (py - yi) * (xj - xi) / (yj - yi);

	    if (px >= x)
		in = !in;
	}
    }
    return in;
}

/* the index of the first zone of the file that has the place, -1 if none */
static int ZoneAt(int x, int y)
{
    unsigned z;

    for (z = 0; z < F.nzones; z++)
	if (InPoly(Zone(z), x, y))
	    return (int) z;
    return -1;
}

/* a zone's offset from UTC in minutes: the hours in the low byte (signed),
 * the minutes in the high byte, with the sign of the hours */
static int ZoneOffset(int tz)
{
    int h = (signed char) (tz & 0xff), m = (tz >> 8) & 0xff;

    return h * 60 + (h < 0 ? -m : m);
}

/* the minute of the day of a clock text ("3:45 PM Mon ...", "15:45 ..."):
 * -1 if there is no time in it */
static int MonikerMinutes(const char *s)
{
    int h = -1, m = -1, i;

    for (i = 0; s[i]; i++)
	if (s[i] >= '0' && s[i] <= '9' && s[i + 1] != 0 &&
	    (s[i + 1] == ':' || (s[i + 2] == ':' && s[i + 1] >= '0' &&
				 s[i + 1] <= '9'))) {
	    char *e;

	    h = (int) strtol(s + i, &e, 10);
	    if (*e == ':') {
		m = (int) strtol(e + 1, &e, 10);
		while (*e == ' ')
		    e++;
		if (!strncmp(e, "PM", 2) && h < 12)
		    h += 12;
		else if (!strncmp(e, "AM", 2) && h == 12)
		    h = 0;
		return h * 60 + m;
	    }
	}
    return -1;
}

/* ---------------------------------------------------------------------
 * a calendar
 * ------------------------------------------------------------------- */

static long DaysFromCivil(long y, int m, int d)
{
    long era, yoe, doy, doe;

    y -= m <= 2;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static void CivilFromDays(long z, long *y, int *m, int *d)
{
    long era, doe, yoe, doy, mp;

    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    *y = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp + (mp < 10 ? 3 : -9);
    *y += *m <= 2;
}

static int ModDays(int dow, long delta)
{
    long r = (dow + delta) % 7;

    return r < 0 ? r + 7 : r;
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = wclock\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    WCTState *st;
    void (*step)(unsigned short);
    struct { unsigned short callerID; unsigned long ackOD; } dp = { 0, 0 };
    void **lib;
    unsigned i;
    int bad, probes;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    ParseFile();
    printf("file: version %u, dateline %u, width %u, zones %u, cities %u, "
	   "default %u/%u tz %u\n", F.version, F.dateline, F.width, F.nzones,
	   F.ncities, F.defHome, F.defDest, F.defTz);
    CHECK(F.ncities > 100 && F.nzones == 50 && F.width == 248);

    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "WCTOP");
    } else
	strcpy(top, "WCTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
	snprintf(path, sizeof(path), "%s%cPRIVDATA%cToken Database", top,
		 sep, sep);
	(void) ghal_fs_delete(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("USERDATA/WCLOCK", NULL, 0);
    Put("USERDATA/WCLOCK/WORLD.WCM", world_wcm, world_wcm_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, strlen(ini));
#define WC_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    WC_EMBEDDED(WC_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("wclock  "));
    app = Find("wclock  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    TimerSleep(150);			/* the data read, the UI set up */

    drv = GeodeLoad("wctest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(unsigned short)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->WCTS_attached);

    /* the exports of the app (wclock32.gp, in order) */
#define EXP(i)	ProcGetLibraryEntry(app, (i))
    {
	SavedHead *sv = EXP(6);
	short (*resolve)(short, short) = (short (*)(short, short)) EXP(7);
	void (*normalize)(WCDate *) = (void (*)(WCDate *)) EXP(8);
	unsigned short (*dim)(unsigned short, unsigned char) =
	    (unsigned short (*)(unsigned short, unsigned char)) EXP(9);
	unsigned short (*fmt)(const WCDate *, short, unsigned char, char *) =
	    (unsigned short (*)(const WCDate *, short, unsigned char, char *))
	    EXP(10);
	unsigned char **cityInfo = EXP(17);
	unsigned short **names = EXP(18);
	unsigned short *cityCount = EXP(23);
	unsigned short *countryCount = EXP(24);
	unsigned char *loaded = EXP(26);
	DataVars *dv = EXP(27);
	unsigned short *ccIdx = NULL;
	unsigned prev, k;

	(void) lib; (void) ccIdx;
	/* 1. the file as the app read it */
	CHECK(*loaded);
	printf("app: loaded %u, cities %u, countries %u, version %u, "
	       "dateline %d, width %u, zones %u\n", *loaded, *cityCount,
	       *countryCount, dv->versionWCM, dv->datelinePosition,
	       dv->worldWidth, dv->timeZoneCount);
	CHECK(dv->versionWCM == F.version && dv->datelinePosition == (short) F.dateline);
	CHECK(dv->worldWidth == F.width && dv->timeZoneCount == F.nzones);
	CHECK(dv->defaultHomeCity == F.defHome &&
	      dv->defaultDestinationCity == F.defDest &&
	      dv->defaultTimeZone == F.defTz);
	CHECK(*cityCount == F.ncities);

	/* 2. the names index: every city once, the names sorted */
	{
	    static unsigned char seen[1200];
	    unsigned dup = 0, unsorted = 0, wrongName = 0;

	    for (k = 0; k < *cityCount; k++) {
		unsigned off = (*names)[k];
		unsigned j;

		for (j = 0; j < F.ncities; j++)
		    if (F.cityOff[j] == off)
			break;
		if (j == F.ncities) {
		    wrongName++;
		    continue;
		}
		if (seen[j]++)
		    dup++;
		if (k) {
		    prev = (*names)[k - 1];
		    if (strcmp((const char *) *cityInfo + prev,
			       (const char *) *cityInfo + off) > 0 &&
			/* the order is by the GEOS character set: a plain
			 * ASCII name never comes out of order */
			!((unsigned char) (*cityInfo)[off] & 0x80))
			unsorted++;
		}
	    }
	    printf("names: not found %u, doubled %u, unsorted %u\n",
		   wrongName, dup, unsorted);
	    CHECK(!wrongName && !dup);
	    CHECK(unsorted * 20 < *cityCount);
	}

	/* 3. the time zones of places of the map: the polygons of the file
	 * against a test of its own */
	bad = 0;
	probes = 0;
	{
	    int x, y;

	    for (y = 0; y < 141; y += 3)
		for (x = 0; x < 248; x += 3) {
		    int want = -1;
		    short got;
		    unsigned z;

		    for (z = 0; z < F.nzones; z++)
			if (InPoly(Zone(z), x, y)) {
			    want = (short) rd(Zone(z));
			    break;
			}
		    got = resolve(x, y);
		    probes++;
		    if (got != (short) want)
			bad++;
		}
	}
	printf("map: %d places, %d differ from the polygon test\n", probes,
	       bad);
	/* only places on the borders of the polygons may differ (the
	 * asm's rounding of an edge): a few percent at most */
	CHECK(bad * 25 < probes);
	for (k = 0; k < 5; k++) {
	    unsigned x, y;
	    int want = -1;
	    unsigned z;

	    CityXY(k * 20, &x, &y);
	    for (z = 0; z < F.nzones; z++)
		if (InPoly(Zone(z), x, y)) {
		    want = (short) rd(Zone(z));
		    break;
		}
	    printf("city %s: place %u,%u zone %d (found %d)\n",
		   CityName(k * 20), x, y, want, resolve(x, y));
	}

	/* 4. the days of the months, a year against the calendar */
	{
	    unsigned y, m;
	    unsigned wrong = 0;

	    for (y = 1980; y < 2100; y++)
		for (m = 1; m <= 12; m++) {
		    long a = DaysFromCivil(y, m, 1);
		    long b = m == 12 ? DaysFromCivil(y + 1, 1, 1) :
					DaysFromCivil(y, m + 1, 1);

		    if (dim(y, m) != (unsigned) (b - a))
			wrong++;
		}
	    printf("days in month: %u wrong in 1980..2099\n", wrong);
	    CHECK(!wrong);
	}

	/* 5. NormalizeTimeDate against the calendar: every date of a few
	 * years with hours and minutes out of range by one step */
	{
	    long day;
	    unsigned wrong = 0, n = 0;
	    int dh, dm;

	    for (day = DaysFromCivil(1999, 12, 25);
		 day < DaysFromCivil(2001, 3, 5); day++) {
		long yy;
		int mm, dd;

		CivilFromDays(day, &yy, &mm, &dd);
		for (dh = -1; dh <= 24; dh += 5)
		    for (dm = -1; dm <= 60; dm += 61) {
			WCDate d;
			long t, y2;
			int m2, d2, minute, hour;

			d.year = yy;
			d.month = mm;
			d.day = dd;
			d.dayOfWeek = ModDays(4, day);	/* 1970-01-01 Thu */
			d.hours = dh;
			d.minutes = dm;
			normalize(&d);
			/* the minutes and the hours: the sum in minutes */
			t = (long) day * 1440 + dh * 60 + dm;
			{
			    long dayN = t >= 0 ? t / 1440 : -((-t + 1439) / 1440);
			    long rem = t - dayN * 1440;

			    hour = rem / 60;
			    minute = rem % 60;
			    CivilFromDays(dayN, &y2, &m2, &d2);
			    n++;
			    if (d.year != y2 || d.month != m2 || d.day != d2 ||
				d.hours != hour || d.minutes != minute ||
				d.dayOfWeek != ModDays(4, dayN))
				wrong++;
			}
		    }
	    }
	    printf("normalize: %u dates, %u wrong\n", n, wrong);
	    CHECK(n && !wrong);
	}

	/* 6. the time as text of a zone: the hour and the minutes of the
	 * zone are in it (12 or 24 hour clock), the date as short date */
	{
	    WCDate d = { 2026, 12, 23, 3, 22, 45 };
	    char buf[96];
	    unsigned n = fmt(&d, (short) (5 | (30 << 8)), 0, buf);	/* +5:30 */

	    printf("format: \"%s\" (%u)\n", buf, n);
	    CHECK(n == strlen(buf) && n > 8);
	    CHECK(strstr(buf, ":15") != NULL);	/* 22:45 + 5:30 = 4:15 */
	    CHECK(strstr(buf, "24") != NULL || strstr(buf, "12/24") ||
		  strstr(buf, "24/12") || strstr(buf, "2026"));
	    n = fmt(&d, (short) 0x00fd, 1, buf);	/* -3 and summer time */
	    printf("format: \"%s\"\n", buf);
	    CHECK(strstr(buf, ":45") != NULL);
	}

	/* 7. the state the app made: the default cities of the file */
	printf("state: home %u (zone %d, place %d,%d), dest %u (zone %d), "
	       "selected %d\n", sv->homeCityPtr, sv->homeCityTimeZone,
	       sv->homeCityX, sv->homeCityY, sv->destCityPtr,
	       sv->destCityTimeZone, sv->selectedTimeZone);
	CHECK(sv->homeCityPtr < F.ncities && sv->destCityPtr < F.ncities);
	{
	    unsigned x, y;
	    unsigned o = (*names)[sv->homeCityPtr];
	    unsigned j;

	    for (j = 0; j < F.ncities && F.cityOff[j] != o; j++)
		;
	    CHECK(j < F.ncities);
	    if (j < F.ncities) {
		CityXY(j, &x, &y);
		printf("home city %s, %s at %u,%u\n", CityName(j),
		       CityCountry(j), x, y);
		CHECK(sv->homeCityX == x && sv->homeCityY == y);
		CHECK(sv->homeCityTimeZone == resolve(x, y));
	    }
	}
    }

    /* 8. the monikers of the times of the cities */
    step(1);
    printf("monikers: home \"%s\", dest \"%s\", zone \"%s\", primary %u, "
	   "view %u\n", st->WCTS_home, st->WCTS_dest, st->WCTS_zone,
	   st->WCTS_vals[0], st->WCTS_vals[1]);
    CHECK(strchr(st->WCTS_home, ':') && strchr(st->WCTS_dest, ':'));
    CHECK(strchr(st->WCTS_zone, ':'));
    CHECK(st->WCTS_vals[0] && st->WCTS_vals[1]);

    /* 9. clicks on the map: the time zone under the click is selected, and
     * the clock under it shows that zone's time (the home city's time
     * plus the difference of the zones' offsets) */
    {
	SavedHead *sv = EXP(6);
	unsigned z, found = 0;
	int x, y;
	int homeOff = ZoneOffset(sv->homeCityTimeZone);

	printf("clicks: home zone %d (offset %d minutes)\n",
	       sv->homeCityTimeZone, homeOff);
	for (z = 0; z < F.nzones && found < 4; z += 7) {
	    int tz, off, hm, zm, wantDiff, gotDiff;
	    int ok = 0, px = 0, py = 0;

	    /* a place well inside the zone: it and its neighbours at 3
	     * pixels are in the same (first) zone of the file */
	    for (y = 6; y < 130 && !ok; y += 2)
		for (x = 6; x < 242 && !ok; x += 2) {
		    unsigned a;

		    if (ZoneAt(x, y) != (int) z)
			continue;
		    for (a = 0; a < 4; a++)
			if (ZoneAt(x + (a & 1 ? 3 : -3),
				   y + (a & 2 ? 3 : -3)) != (int) z)
			    break;
		    if (a == 4) {
			ok = 1;
			px = x;
			py = y;
			break;
		    }
		}
	    if (!ok)
		continue;
	    tz = (short) rd(Zone(z));
	    off = ZoneOffset(tz);
	    st->WCTS_in[0] = px;
	    st->WCTS_in[1] = py + 11;	/* (the daylight bar above the map) */
	    step(2);
	    TimerSleep(30);
	    step(1);
	    found++;
	    printf("click %d,%d (zone %u): selected %d (want %d), \"%s\"\n",
		   px, py, z, sv->selectedTimeZone, tz, st->WCTS_zone);
	    CHECK(sv->selectedTimeZone == tz);
	    hm = MonikerMinutes(st->WCTS_home);
	    zm = MonikerMinutes(st->WCTS_zone);
	    CHECK(hm >= 0 && zm >= 0);
	    wantDiff = ((off - homeOff) % 1440 + 1440) % 1440;
	    gotDiff = ((zm - hm) % 1440 + 1440) % 1440;
	    printf("  the zone's clock is %d minutes from home (want %d)\n",
		   gotDiff, wantDiff);
	    CHECK(gotDiff == wantDiff);
	}
	CHECK(found >= 3);

	/* a click on the daylight bar (above the map) changes nothing */
	{
	    short before = sv->selectedTimeZone;

	    st->WCTS_in[0] = 100;
	    st->WCTS_in[1] = 3;
	    step(2);
	    TimerSleep(10);
	    CHECK(sv->selectedTimeZone == before);
	}

	/* 10. the user city: its place is picked on the map, its name typed,
	 * the dialog applied */
	CHECK(!sv->userCityMode);
	step(3);
	TimerSleep(30);
	printf("user city mode: %u\n", sv->userCityMode);
	CHECK(sv->userCityMode && sv->userCityMode != 2);	/* (TRUE) */
	st->WCTS_in[0] = 120;
	st->WCTS_in[1] = 60 + 11;
	step(2);
	TimerSleep(30);
	printf("picked place %u,%u\n", sv->tempUserCityX, sv->tempUserCityY);
	CHECK(sv->tempUserCityX == 120 && sv->tempUserCityY == 60);
	step(4);
	step(6);			/* the OK of the place dialog */
	TimerSleep(60);
	printf("user city mode after OK: %u\n", sv->userCityMode);
	CHECK(!sv->userCityMode);
	step(5);			/* applied: name and place kept */
	TimerSleep(60);
	printf("user city: \"%s\" at %u,%u zone %d\n", sv->userCityName,
	       sv->userCityX, sv->userCityY, sv->userCityTimeZone);
	CHECK(!strcmp(sv->userCityName, "Testville"));
	CHECK(sv->userCityX == 120 && sv->userCityY == 60);
	{
	    int zi = ZoneAt(120, 60);

	    CHECK(zi >= 0 && sv->userCityTimeZone == (short) rd(Zone(zi)));
	}
    }

    printf("geode checks: %u, failed %u\n", st->WCTS_checks, st->WCTS_fails);
    CHECK(!st->WCTS_fails);

    /* quit: the only application, the UI shuts down with it */
    CObjMessageP(MF_FORCE_QUEUE, GeodeGetAppObject(Find("wclock  ")),
		 KMSG_META_QUIT, NULL, 0, NULL, 0);
    WAIT_FOR(!Find("wclock  "));
    printf("quit: wclock gone %u\n", !Find("wclock  "));
    CHECK(!Find("wclock  "));
    if (Find("wctest  "))
        CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("wctest  "));
    CHECK(!Find("wctest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    (void) i;
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
