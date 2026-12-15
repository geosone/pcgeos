/*
 * test_printvariants.c -- the printer drivers of the Zoomer, JEDI and
 * Pizza (Japanese) devices: the code of the desktop drivers with the
 * devices of their own DriverInfo.  Each is loaded by the kernel, its
 * device table (made of DriverDevices, ABI.md 7.2) is checked against the
 * asm's DefPrinter lines (the count, the first and the last name), and the
 * first device is set and asked for its PrinterInfo and the driver for its
 * PrintDriverInfo.  Nothing is printed and no printer is touched.
 */
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <library.h>
#include <lmem.h>
#include <file.h>
#include <print.h>
#include <Internal/printDr.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define V(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
V(canon48j) V(canon48z) V(eplx9z) V(epshi24p) V(epshi24z) V(epson24j)
V(epson24p) V(epson24z) V(epson48j) V(epson48p) V(epson48z) V(epson9j)
V(epson9z) V(grpr9j) V(grpr9z) V(nec24z) V(ppds24z) V(prop9z) V(propx24j)
V(propx24z) V(deskjetj) V(deskjetz) V(dj500cp) V(lbpz) V(pcl4j) V(pcl4z)
V(pscriptj) V(pscriptz)
extern const unsigned char spool_geode[], ui_geode[];
extern const unsigned long spool_geode_size, ui_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static const struct {
    const char *file;			/* in PRINTER, or PIZZA/PRINTER */
    const unsigned char *geode;
    const unsigned long *size;
    word devices;			/* the DefPrinter lines of the asm */
    const char *first, *last;
} drivers[] = {
#define D(n, dev, a, b) { #n ".geo", n##_geode, &n##_geode_size, dev, a, b }
    D(canon48j, 1, "Canon BubbleJet", "Canon BubbleJet"),
    D(canon48z, 2, "Canon BJ-10e", "Tandy JP 250 (Canon)"),
    D(eplx9z, 4, "Epson FX-100", "Epson JX-80 (Color)"),
    D(epshi24p, 15, "Toshiba DynaPrinter(Epson Mode)",
      "Toshiba LBP H (Epson Mode)"),
    D(epshi24z, 19, "Epson LQ-1050", "Tandy JP 250 (Epson)"),
    D(epson24j, 1, "Epson 24-pin", "Epson 24-pin"),
    D(epson24p, 3, "Toshiba InkJet Printer(Epson Mode)",
      "HP DeskJet 505J (B/W, Epson Mode)"),
    D(epson24z, 6, "Epson LQ-1000", "Epson LQ-850 (Early Version)"),
    D(epson48j, 1, "Epson InkJet", "Epson InkJet"),
    D(epson48p, 14, "Canon BJ-10v Lite (Epson Mode)",
      "Toshiba DynaBook Printer PR-48E"),
    D(epson48z, 2, "Canon BJC-800 (Color)", "Canon BJC-800 (B/W)"),
    D(epson9j, 1, "Epson 9-pin", "Epson 9-pin"),
    D(epson9z, 14, "Epson EX-1000 (B/W)", "Tandy DMP 2130 (Epson)"),
    D(grpr9j, 1, "IBM Proprinter 9-pin", "IBM Proprinter 9-pin"),
    D(grpr9z, 7, "IBM Graphics Printer", "Tandy DMP 2120 (IBM)"),
    D(nec24z, 4, "NEC P6 (B/W)", "NEC P7 (Color)"),
    D(ppds24z, 2, "IBM 2390", "IBM 2391"),
    D(prop9z, 8, "IBM Proprinter II", "Tandy DMP 2130 (IBM)"),
    D(propx24j, 1, "IBM Proprinter 24-pin", "IBM Proprinter 24-pin"),
    D(propx24z, 13, "IBM Proprinter X24", "Tandy JP 250 (IBM)"),
    D(deskjetj, 1, "HP DeskJet", "HP DeskJet"),
    D(deskjetz, 1, "HP DeskJet", "HP DeskJet"),
    D(dj500cp, 1, "HP DeskJet 505J Plus (Color, PCL Mode)",
      "HP DeskJet 505J Plus (Color, PCL Mode)"),
    D(lbpz, 2, "Canon LBP-4 (1.5Mbyte)", "Canon LBP-8 Mark III"),
    D(pcl4j, 1, "HP LaserJet", "HP LaserJet"),
    D(pcl4z, 15, "HP LaserJet PLUS", "Tandy LP 1000 (HP)"),
    D(pscriptj, 1, "PostScript Compatible", "PostScript Compatible"),
    D(pscriptz, 10, "Apple LaserWriter", "Tandy LP 800 (PostScript)"),
};
#define NDRIVERS ((int) (sizeof(drivers) / sizeof(drivers[0])))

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
    ghal_fs_close(f);
    CHECK(done == size);
}

static void TestDriver(int n)
{
    GeodeLoadError e;
    GeodeHandle drv;
    DriverInfoStruct *dis;
    DriverExtendedInfoStruct *deis;
    DriverExtendedInfoTable *t;
    const PrintDriverInfo *pdi;
    const PrinterInfo *pi;
    DriverRegs r;
    MemHandle pstate;
    word *names;
    const char *first, *last;
    int ok;

    drv = GeodeUseDriver(drivers[n].file, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("%s: GeodeLoadError %d\n", drivers[n].file, (int) e);
	return;
    }
    dis = GeodeInfoDriver(drv);
    deis = (DriverExtendedInfoStruct *) dis;
    CHECK(dis->DIS_driverType == DRIVER_TYPE_PRINTER &&
	  (dis->DIS_driverAttributes & DA_HAS_EXTENDED_INFO) &&
	  deis->DEIS_resource != 0);
    if (!deis->DEIS_resource) {
	GeodeFreeDriver(drv);
	return;
    }

    /* the device table: the count, the first and the last name */
    t = MemLock(deis->DEIS_resource);
    names = LMemDerefHandles(deis->DEIS_resource, t->DEIT_ChunkHandle);
    first = LMemDerefHandles(deis->DEIS_resource, names[0]);
    last = LMemDerefHandles(deis->DEIS_resource,
			    names[t->DEIT_numDevices - 1]);
    ok = t->DEIT_numDevices == drivers[n].devices &&
	 !strcmp(first, drivers[n].first) && !strcmp(last, drivers[n].last) &&
	 names[t->DEIT_numDevices] == 0 && t->DEIT_infoTable;
    printf("%-12s %2u devices, \"%s\" ... \"%s\"%s\n", drivers[n].file,
	   t->DEIT_numDevices, first, last, ok ? "" : "  <-- WRONG");
    CHECK(ok);
    MemUnlock(deis->DEIS_resource);

    /* the driver's info and the first device's, as the spooler asks */
    pstate = MemAlloc(sizeof(PState) + sizeof(JobParameters), HF_DYNAMIC,
		      HAF_ZERO_INIT);
    memset(&r, 0, sizeof(r));
    r.DR_bx = pstate;
    r.DR_dsSi = (void *) drivers[n].first;
    CHECK(!DriverCall(dis, DRE_SET_DEVICE, &r) && r.DR_ax == DP_PRESENT);
    memset(&r, 0, sizeof(r));
    r.DR_bx = pstate;
    CHECK(!DriverCall(dis, DR_PRINT_DRIVER_INFO, &r) && r.DR_dsSi);
    pdi = r.DR_dsSi;
    CHECK(pdi && pdi->PDI_driverType == PDT_PRINTER);
    memset(&r, 0, sizeof(r));
    r.DR_bx = pstate;
    CHECK(!DriverCall(dis, DR_PRINT_DEVICE_INFO, &r) && r.DR_dsSi);
    pi = r.DR_dsSi;
    CHECK(pi && pi->PI_paperWidth > 0 && pi->PI_hiRes + pi->PI_lowRes >= 0);
    memset(&r, 0, sizeof(r));
    r.DR_bx = pstate;
    r.DR_dsSi = (void *) "No Such Printer";
    CHECK(DriverCall(dis, DRE_SET_DEVICE, &r) && r.DR_ax == DP_INVALID_DEVICE);
    /* the last device too */
    memset(&r, 0, sizeof(r));
    r.DR_bx = pstate;
    r.DR_dsSi = (void *) drivers[n].last;
    CHECK(!DriverCall(dis, DRE_SET_DEVICE, &r) && r.DR_ax == DP_PRESENT);
    MemFree(pstate);
    GeodeFreeDriver(drv);
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GPVTOP");
    } else
	strcpy(top, "GPVTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/PRINTER", NULL, 0);
    /* the spooler, which the drivers import (and the UI it needs) */
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    for (i = 0; i < NDRIVERS; i++) {
	char rel[64];

	sprintf(rel, "SYSTEM/PRINTER/%s", drivers[i].file);
	Put(rel, drivers[i].geode, *drivers[i].size);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_PRINTER_DRIVERS);
    for (i = 0; i < NDRIVERS; i++)
	TestDriver(i);
    printf("%s: %d drivers, %d failures\n", fails ? "FAIL" : "PASS",
	   NDRIVERS, fails);
    return fails ? 1 : 0;
}
