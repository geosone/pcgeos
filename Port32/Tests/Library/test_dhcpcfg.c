/*
 * test_dhcpcfg.c -- the DHCP library (Library/DHCP): the process geode dhtest
 * (Tests/Geode/dhtest.goc) has an access point and a DHCP server thread on
 * the socket library; the TCP/IP driver runs over the test's mirror link
 * (Tests/Geode/lnkdrv.c: every packet comes back with the two addresses
 * swapped, so the request to the broadcast address meets the server and the
 * answer the client).  DHCPConfigure asks for the subnet mask and the name
 * servers: the server's first answer is a NAK, the second has a wrong
 * transaction id, the third is the ACK; the properties of the access point
 * are the result.  Port32/ABI.md 13fo.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <timer.h>
#include <thread.h>
#include <driver.h>
#include <geosdriver.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char socket_geode[], netutils_geode[], tcpip_geode[],
    resolver_geode[], accpnt_geode[], ansic_geode[], math_geode[],
    ui_geode[], config_geode[], color_geode[], lnkdrv_geode[],
    dhcp_geode[], dhtest_geode[];
extern const unsigned long socket_geode_size, netutils_geode_size,
    tcpip_geode_size, resolver_geode_size, accpnt_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, lnkdrv_geode_size, dhcp_geode_size, dhtest_geode_size;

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

/* the geode's state (Tests/Geode/dhtest.goc) */
typedef struct {
    word	DTS_attached, DTS_done;
    word	DTS_result;
    word	DTS_requests;
    word	DTS_reqOk;
    word	DTS_reqSize;
    unsigned char DTS_srcAddr[12];
    char	DTS_mask[20], DTS_dns1[20], DTS_dns2[20];
    word	DTS_gets;
    word	DTS_medium;
} DTState;

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic, app;
    DTState *st;
    int w;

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
    strcat(top, "DHCPTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("SYSTEM/socket.geo", socket_geode, socket_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/tcpip.geo", tcpip_geode, tcpip_geode_size);
    Put("SYSTEM/resolver.geo", resolver_geode, resolver_geode_size);
    Put("SYSTEM/accpnt.geo", accpnt_geode, accpnt_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/config.geo", config_geode, config_geode_size);
    Put("SYSTEM/color.geo", color_geode, color_geode_size);
    Put("SYSTEM/dhcp.geo", dhcp_geode, dhcp_geode_size);
    Put("SYSTEM/SOCKET/lnkdrv.geo", lnkdrv_geode, lnkdrv_geode_size);
    Put("SYSTEM/dhtest.geo", dhtest_geode, dhtest_geode_size);
    {
	char ini[300];

	sprintf(ini, "%s%cgeos.ini", top, sep);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    InitFileWriteStringSection("socket", "domains", "tcpip");
    InitFileWriteInteger("socket", "driverCloseDelay", 1);
    InitFileWriteString("tcpip", "driver", "tcpip.geo");
    InitFileWriteInteger("tcpip", "driverType", 0);
    InitFileWriteString("tcpip", "link", "lnkdrv.geo");
    /* the address the requests go to */
    InitFileWriteString("DHCP", "broadcast address", "10.0.0.255");
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    CHECK(GeodeUseLibrary("config.geo", 0, 0, &e) != 0);
    lib = GeodeUseLibrary("socket.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("socket.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    app = GeodeLoad("dhtest.geo", GA_PROCESS, 0, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("dhtest.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    for (w = 0; w < 300 && !st->DTS_done; w++)
	TimerSleep(10);
    printf("done %u, result %u, requests %u (ok %u, size %u), "
	   "source size %u: %u %u %u %u %u %u %u %u %u\n", st->DTS_done, st->DTS_result,
	   st->DTS_requests, st->DTS_reqOk, st->DTS_reqSize,
	   st->DTS_srcAddr[0], st->DTS_srcAddr[1], st->DTS_srcAddr[2], st->DTS_srcAddr[3], st->DTS_srcAddr[4], st->DTS_srcAddr[5], st->DTS_srcAddr[6], st->DTS_srcAddr[7],
	   st->DTS_srcAddr[8], st->DTS_srcAddr[9]);
    printf("mask '%s' dns1 '%s' dns2 '%s' (property errors %u)\n",
	   st->DTS_mask, st->DTS_dns1, st->DTS_dns2, st->DTS_gets);
    CHECK(st->DTS_done && st->DTS_result == 0);
    /* three requests: the NAK, the wrong id, the ACK; each as the library
     * builds them (300 bytes, a serial link address of the host's) */
    CHECK(st->DTS_requests == 3 && st->DTS_reqOk == 3);
    /* the request went to the broadcast address of the init file (the
     * mirror link makes it the source address) */
    CHECK(st->DTS_srcAddr[1] == 10 && st->DTS_srcAddr[2] == 0 &&
	  st->DTS_srcAddr[3] == 0 && st->DTS_srcAddr[4] == 255);
    CHECK(!st->DTS_medium);
    CHECK(!st->DTS_gets);
    CHECK(!strcmp(st->DTS_mask, "255.255.255.0"));
    CHECK(!strcmp(st->DTS_dns1, "10.1.2.3"));
    CHECK(!strcmp(st->DTS_dns2, "10.1.2.4"));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
