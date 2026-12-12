/*
 * test_pwrdrv.c -- the C ports of the DOS power drivers (Driver/Power:
 * NoPower, hltpwr, APM11, APM10 on Common and APMCommon) in the C
 * kernel.  argv[1] names the driver; the top GPW<name> has it in
 * SYSTEM/POWER and "[system] power = <file>" in its geos.ini, so the
 * boot loads it as the default driver and the idle loop calls its
 * DR_POWER_IDLE (ghal_idle's hook).
 *
 *   nopower  (every host) no warnings (all supported), no PowerStatus, no
 *            battery; the device notes ("[power] showDevices") need a UI:
 *            none here; the long term idle is the driver's (carry); the
 *            rest unsupported; the kernel idles with it
 *   hltpwr   (dos32) DR_POWER_IDLE halts in real mode until the next
 *            interrupt (the timer's), called directly and from the idle
 *            loop: the clock goes on and TimerSleep wakes
 *   apm11    (dos32, QEMU's SeaBIOS: APM 1.2) connects; the version
 *            (POWER_ESC_GET_VERSION), the AC line, no battery
 *            percentage or time, the BIOS events polled (none); a
 *            parallel port in use stops the long term idle, off again
 *            it is the screen saver's (on the mains); ten on/off
 *            routines, not eleven; the suspend is asked for
 *            (POWER_ESC_SUSPEND) but waits for a UI, so the machine is
 *            never suspended
 *   apm10    (dos32) refuses a BIOS that is not APM 1.0, as the asm did:
 *            no default driver
 *
 * Every driver: GeodeFreeDriver unhooks SST_DEVICE_POWER.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/powerDr.h>
#include <system.h>
#include <timer.h>
#include <sysstats.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char nopower_geode[];
extern const unsigned long nopower_geode_size;
#ifdef GEOS_HOST_DOS32
extern const unsigned char hltpwr_geode[], apm11_geode[], apm10_geode[];
extern const unsigned long hltpwr_geode_size, apm11_geode_size,
    apm10_geode_size;
#endif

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

static DriverInfoStruct *dis;

static Boolean Call(word function, DriverRegs *r)
{
    return DriverCall(dis, function, r);
}

static Boolean Status(word type, DriverRegs *r)
{
    memset(r, 0, sizeof(*r));
    r->DR_ax = type;
    return Call(DR_POWER_GET_STATUS, r);
}

static Boolean Device(word type, word unit, Boolean on)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = type;
    r.DR_bx = unit;
    r.DR_cx = on;
    return Call(DR_POWER_DEVICE_ON_OFF, &r);
}

static Boolean Esc(word command, DriverRegs *r)
{
    memset(r, 0, sizeof(*r));
    r->DR_si = command;
    return Call(DR_POWER_ESC_COMMAND, r);
}

static int notified;
static void Noop(PowerNotifyChange c)
{
    (void) c;
    notified++;
}

/* the kernel idles: the clock goes on, the sleeper wakes */
static void Idles(void)
{
    dword t0 = TimerGetCount();

    TimerSleep(30);
    CHECK(TimerGetCount() - t0 >= 30);
}

static void NoPower(void)
{
    DriverRegs r;

    CHECK(!Status(PGST_POWER_ON_WARNINGS, &r));
    CHECK(r.DR_ax == 0 && r.DR_bx == 0xffff);
    CHECK(!Status(PGST_POLL_WARNINGS, &r) && r.DR_ax == 0);
    CHECK(!Status(PGST_STATUS, &r) && r.DR_ax == 0 && r.DR_bx == 0);
    CHECK(Status(PGST_BATTERY_CHARGE_PERCENT, &r));
    CHECK(Status(PGST_BATTERY_CHARGE_MINUTES, &r));
    CHECK(!Device(PDT_SERIAL_PORT, 0, TRUE));		/* no UI: no note */
    CHECK(!Device(PDT_SERIAL_PORT, 0x8001, TRUE));	/* passive COM2 */
    CHECK(!Device(PDT_PARALLEL_PORT, 3, TRUE));		/* no LPT4 string */
    CHECK(!Device(PDT_PARALLEL_PORT, 9, TRUE));		/* off the table */
    CHECK(!Device(PDT_SERIAL_PORT, 0, FALSE));
    memset(&r, 0, sizeof(r));
    CHECK(Call(DR_POWER_LONG_TERM_IDLE, &r));		/* dealt with */
    CHECK(!Call(DR_POWER_IDLE, &r));
    CHECK(!Call(DR_POWER_NOT_IDLE, &r));
    CHECK(Call(DR_POWER_SET_STATUS, &r));
    r.DR_farPtr = (void *) Noop;
    CHECK(Call(DR_POWER_ON_OFF_NOTIFY, &r));
    CHECK(Esc(0, &r));
    CHECK(Call(DR_POWER_LONG_TERM_IDLE_END, &r));
    /* DR_SUSPEND unhooks, DR_UNSUSPEND hooks again */
    CHECK(!Call(DR_SUSPEND, &r));
    CHECK(!Call(DR_UNSUSPEND, &r));
    CHECK(!SysIgnoreNotification(SST_DEVICE_POWER));
    Idles();
}

#ifdef GEOS_HOST_DOS32
static void HltPower(void)
{
    DriverRegs r;
    uint64_t t0;
    int i;

    CHECK(!Status(PGST_POWER_ON_WARNINGS, &r) && r.DR_ax == 0);
    CHECK(!Status(PGST_STATUS, &r) && r.DR_ax == 0 && r.DR_bx == 0);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DR_POWER_LONG_TERM_IDLE, &r));		/* screen saver */
    CHECK(!Device(PDT_SERIAL_PORT, 0, TRUE));
    CHECK(Esc(0, &r));
    /* the halt returns at the next interrupt: ten of them pass */
    t0 = ghal_time_monotonic_ns();
    for (i = 0; i < 10; i++) {
	memset(&r, 0, sizeof(r));
	CHECK(!Call(DR_POWER_IDLE, &r));
    }
    CHECK(ghal_time_monotonic_ns() - t0 < 2000000000ull);
    Idles();
}

static void Apm11(void)
{
    DriverRegs r;
    int i;

    CHECK(!Esc(22, &r));				/* GET_VERSION */
    printf("APM BIOS version %x.%02x\n", (unsigned) (r.DR_ax >> 8),
	   (unsigned) (r.DR_ax & 0xff));
    CHECK((r.DR_ax >> 8) == 1 && (r.DR_ax & 0xff) >= 1);
    /* SeaBIOS: on the mains, the battery unknown */
    CHECK(!Status(PGST_STATUS, &r));
    printf("status ax %04x bx %04x\n", (unsigned) r.DR_ax,
	   (unsigned) r.DR_bx);
    CHECK((r.DR_bx & PS_AC_ADAPTER_CONNECTED) &&
	  (r.DR_ax & PS_AC_ADAPTER_CONNECTED));
    CHECK(Status(PGST_BATTERY_CHARGE_PERCENT, &r));
    CHECK(Status(PGST_BATTERY_CHARGE_MINUTES, &r));
    CHECK(Status(PGST_BATTERY_CHARGE_PERCENT_BACKUP, &r));
    CHECK(!Status(PGST_POLL_WARNINGS, &r));
    CHECK(r.DR_ax == 0 && r.DR_bx == (PW_MAIN_BATTERY | 0x0200 | 0x0100 |
				      0x0080));
    /* devices: COM2 is on (the notification of main) */
    memset(&r, 0, sizeof(r));
    CHECK(Call(DR_POWER_LONG_TERM_IDLE, &r));		/* COM2 in use */
    CHECK(!Device(PDT_SERIAL_PORT, 1, FALSE));
    CHECK(!Device(PDT_PARALLEL_PORT, 0, TRUE));
    memset(&r, 0, sizeof(r));
    CHECK(Call(DR_POWER_LONG_TERM_IDLE, &r));		/* LPT1 in use */
    CHECK(!Device(PDT_PARALLEL_PORT, 0, FALSE));
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DR_POWER_LONG_TERM_IDLE, &r));	/* on the mains */
    CHECK(!Device(PDT_SERIAL_PORT, 0x8001, TRUE));	/* passive COM2 */
    CHECK(!Device(PDT_SERIAL_PORT, 0x8001, FALSE));
    CHECK(!Device(PDT_DISPLAY, 0, TRUE));
    CHECK(!Device(PDT_KEYBOARD, 0, TRUE));
    CHECK(Device(PDT_PARALLEL_PORT, 4, TRUE));		/* no LPT5 */
    CHECK(Device(PDT_CPU, 0, TRUE));
    /* the idle: CPU idle calls to the BIOS, and the kernel's */
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DR_POWER_IDLE, &r));
    CHECK(!Call(DR_POWER_NOT_IDLE, &r));
    Idles();
    /* on/off routines: ten */
    for (i = 0; i < 10; i++) {
	memset(&r, 0, sizeof(r));
	r.DR_farPtr = (void *) Noop;
	CHECK(!Call(DR_POWER_ON_OFF_NOTIFY, &r));
    }
    CHECK(Call(DR_POWER_ON_OFF_NOTIFY, &r));
    CHECK(!Call(DR_POWER_ON_OFF_UNREGISTER, &r));
    CHECK(!Call(DR_POWER_ON_OFF_NOTIFY, &r));
    r.DR_farPtr = (void *) Idles;
    CHECK(Call(DR_POWER_ON_OFF_UNREGISTER, &r));
    CHECK(notified == 0);
    /* unsupported */
    CHECK(Call(DR_POWER_SET_STATUS, &r));
    CHECK(Esc(14, &r));					/* reload prefs */
    CHECK(Esc(26, &r));
    CHECK(!Esc(6, &r));					/* PASSWORD_OK */
    /* the suspend: pending till a UI takes it; nothing is suspended */
    CHECK(!Esc(24, &r));
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DR_POWER_IDLE, &r));
    Idles();
    CHECK(notified == 0);
}
#endif

int main(int argc, char **argv)
{
    char *slash, ini[120], file[40];
    const char *name = argc > 1 ? argv[1] : "nopower";
    const unsigned char *geode = nopower_geode;
    unsigned long size = nopower_geode_size;
    GeodeLoadError e;
    GeodeHandle drv;

    setvbuf(stdout, NULL, _IONBF, 0);
    sprintf(file, "%s.geo", name);
#ifdef GEOS_HOST_DOS32
    if (!strcmp(name, "hltpwr")) {
	geode = hltpwr_geode;
	size = hltpwr_geode_size;
    } else if (!strcmp(name, "apm11")) {
	geode = apm11_geode;
	size = apm11_geode_size;
    } else if (!strcmp(name, "apm10")) {
	geode = apm10_geode;
	size = apm10_geode_size;
	strcpy(file, "apmpwr.geo");
    }
#endif
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "GPW");
    strncat(top, name, 6);
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/POWER", NULL, 0);
    {
	char rel[80];

	sprintf(rel, "SYSTEM/POWER/%s", file);
	Put(rel, geode, size);
    }
    sprintf(ini, "[system]\r\npower = %s\r\n[power]\r\nshowDevices = "
	    "false\r\n", file);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    drv = GeodeGetDefaultDriver(GDDT_POWER_MANAGEMENT);
    if (!strcmp(name, "apm10")) {
	CHECK(drv == 0);			/* not an APM 1.0 BIOS */
	CHECK(SysIgnoreNotification(SST_DEVICE_POWER));
	printf("%s\n", fails ? "FAILED" : "power apm10: ok");
	return fails != 0;
    }
    CHECK(drv != 0);
    if (!drv) {
	printf("FAILED: %s did not load\n", file);
	return 1;
    }
    dis = GeodeInfoDriver(drv);
    CHECK(dis->DIS_driverType == DRIVER_TYPE_POWER_MANAGEMENT);
    CHECK(!SysIgnoreNotification(SST_DEVICE_POWER));	/* hooked */
    SysSendNotification(SST_DEVICE_POWER, 0, PDT_SERIAL_PORT, 1, 1, 0);

    if (!strcmp(name, "nopower"))
	NoPower();
#ifdef GEOS_HOST_DOS32
    else if (!strcmp(name, "hltpwr"))
	HltPower();
    else if (!strcmp(name, "apm11"))
	Apm11();
#endif

    GeodeSetDefaultDriver(GDDT_POWER_MANAGEMENT, 0);
    GeodeFreeDriver(drv);
    CHECK(SysIgnoreNotification(SST_DEVICE_POWER));	/* unhooked */
    Idles();					/* no hook any more */

    printf("%s\n", fails ? "FAILED" : "power drivers: ok");
    return fails != 0;
}
