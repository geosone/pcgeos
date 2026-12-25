/*
 * test_net.c -- the net library (Library/Net) with a network driver of the
 * test (Tests/Geode/ntdrv, the domain TESTNET) and the Standalone driver
 * (Driver/Net/Standalone, the domain STANDALONE).  geos.ini names the
 * drivers ("InitDrivers", loaded from SYSTEM/NET) and the default domain
 * ("DomainName").  The test calls the library's entries as a client does
 * (ProcGetLibraryEntry): the numbers of the entries (Preflo and the Saver
 * use 5 and 21), the user information, the servers, the semaphores, the
 * messaging (a socket with a callback), the print queues and the capture,
 * the properties, the text messages, the volumes and the drives, and what
 * the Standalone domain answers; with no driver for the domain the library
 * says so.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <lmem.h>
#include <chunkarr.h>
#include <thread.h>
#include <driver.h>
#include <geosdriver.h>
#include <net.h>
#include <Internal/netDrv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char net_geode[], ntdrv_geode[], standalone_geode[],
    ansic_geode[], math_geode[], ui_geode[];
extern const unsigned long net_geode_size, ntdrv_geode_size,
    standalone_geode_size, ansic_geode_size, math_geode_size, ui_geode_size;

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

/* the entries of net32.gp, in order */
enum {
    E_REGISTER_XIP, E_UNREGISTER_XIP, E_REGISTER, E_UNREGISTER,
    E_CONN_NUMBER, E_LOGIN_NAME, E_FULL_NAME, E_IN_GROUP, E_ENUM_CONNECTED,
    E_ENUM_USERS, E_OBJ_MESSAGE, E_OPEN_SEM, E_P_SEM, E_V_SEM, E_CLOSE_SEM,
    E_V_ALL_SEM, E_INFO_SEM, E_CREATE_HECB, E_UNPACK_HECB, E_ENUM_CALLBACK,
    E_DEFAULT_CONN, E_VERIFY_PASSWORD, E_SERVER_TABLE, E_CONN_TABLE,
    E_SCAN_SERVER, E_ATTACH, E_LOGIN, E_LOGOUT, E_CHANGE_PASSWORD,
    E_SERVER_VERIFY, E_NET_ADDR, E_WS_NET_ADDR, E_MAP_DRIVE, E_OPEN_PORT,
    E_CLOSE_PORT, E_CREATE_SOCKET, E_DESTROY_SOCKET, E_SEND_BUFFER,
    E_SET_TIMEOUT, E_ENUM_QUEUES, E_START_CAPTURE, E_END_CAPTURE,
    E_CANCEL_CAPTURE, E_FLUSH_CAPTURE, E_GET_CAPTURE_QUEUE, E_TEXT_SEND,
    E_TEXT_POLL, E_READ_PROPERTY, E_ENUM_PROPERTIES, E_VOLUME_NAME,
    E_GET_BANNER, E_SET_BANNER, E_SET_BANNER_STATUS, E_GET_BANNER_STATUS,
    E_GET_TIMEOUT, E_SET_TIMEOUT_PRINT, E_UNMAP_DRIVE, E_DRIVE_PATH,
    E_STATION_ADDRESS, E_LAST = E_STATION_ADDRESS
};

static void *fn[E_LAST + 1];
#define F(type, i) ((type) fn[i])

typedef word (_pascal *WordFn)();
typedef Boolean (_pascal *BoolFn)();
typedef void (_pascal *VoidFn)();
typedef ChunkHandle (_pascal *EnumFn)(NetEnumBufferType, MemHandle);
typedef char *(_pascal *PtrFn)(void);

/* the socket callback of the test */
static char sockData[80];
static word sockSize, sockExtra, sockOther;
static int sockCalls, sockDestroyed;

static void _pascal SockCallback(char *data, word size, word extra, word other)
{
    sockCalls++;
    sockSize = size;
    sockExtra = extra;
    sockOther = other;
    if (size == SOCKET_DESTROYED) {
	sockDestroyed++;
	return;
    }
    memcpy(sockData, data, size + 1);
}

/* a chunk array of strings: how many, and element i */
static int Count(MemHandle mh, ChunkHandle ch)
{
    return ChunkArrayGetCount(ConstructOptr(mh, ch));
}

static const char *Elem(MemHandle mh, ChunkHandle ch, int i)
{
    return ChunkArrayElementToPtr(ConstructOptr(mh, ch), i, NULL);
}

static Boolean UserFullName(const char *l, char *f, word *e)
{
    return F(BoolFn, E_FULL_NAME)(l, f, e);
}

static Boolean CapStart(word p, const char *q, word *e)
{
    return F(BoolFn, E_START_CAPTURE)(p, q, e);
}

static Boolean CapEnd(word p, word *e)
{
    return F(BoolFn, E_END_CAPTURE)(p, e);
}

static Boolean CapCancel(word p, word *e)
{
    return F(BoolFn, E_CANCEL_CAPTURE)(p, e);
}

static Boolean CapFlush(word p, word *e)
{
    return F(BoolFn, E_FLUSH_CAPTURE)(p, e);
}

static Boolean CapQueue(word p, char *b, word *e)
{
    return F(BoolFn, E_GET_CAPTURE_QUEUE)(p, b, e);
}

static void UserTests(void)
{
    char buf[80], full[80];
    MemHandle mh;
    ChunkHandle ch;
    word err = 0xffff;

    memset(buf, 0, sizeof(buf));
    F(VoidFn, E_LOGIN_NAME)(buf);
    CHECK(!strcmp(buf, "mario"));
    full[0] = 0;
    CHECK(!UserFullName("mario", full, &err));
    CHECK(!strcmp(full, "Mario Test"));
    CHECK(UserFullName("nobody", full, &err));
    CHECK(F(WordFn, E_CONN_NUMBER)() == 7);
    CHECK(F(WordFn, E_IN_GROUP)("mario", "staff") == 0);
    CHECK(F(WordFn, E_IN_GROUP)("mario", "other") != 0);
    CHECK(F(WordFn, E_DEFAULT_CONN)() == 3);
    CHECK(F(WordFn, E_VERIFY_PASSWORD)("mario", "secret", 5, 6) ==
	  NRC_GENERAL_SUCCESSFUL);
    CHECK(F(WordFn, E_VERIFY_PASSWORD)("mario", "secret", 5, 5) !=
	  NRC_GENERAL_SUCCESSFUL);
    CHECK(F(WordFn, E_VERIFY_PASSWORD)("mario", "wrong!", 5, 6) !=
	  NRC_GENERAL_SUCCESSFUL);

    mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    MemLock(mh);
    ch = F(EnumFn, E_ENUM_USERS)(NEBT_CHUNK_ARRAY_VAR_SIZED, mh);
    CHECK(ch && Count(mh, ch) == 3);
    CHECK(!strcmp(Elem(mh, ch, 0), "alice") && !strcmp(Elem(mh, ch, 1), "bob")
	  && !strcmp(Elem(mh, ch, 2), "carol"));
    ch = F(EnumFn, E_ENUM_CONNECTED)(NEBT_CHUNK_ARRAY_VAR_SIZED, mh);
    CHECK(ch && Count(mh, ch) == 1 && !strcmp(Elem(mh, ch, 0), "alice"));
    ch = F(EnumFn, E_ENUM_PROPERTIES)(NEBT_CHUNK_ARRAY_VAR_SIZED, mh);
    CHECK(ch && Count(mh, ch) == 2 && !strcmp(Elem(mh, ch, 1), "GROUPS"));
    ch = F(EnumFn, E_ENUM_QUEUES)(NEBT_CHUNK_ARRAY_VAR_SIZED, mh);
    CHECK(ch && Count(mh, ch) == 2 && !strcmp(Elem(mh, ch, 0), "PQ_ONE")
	  && !strcmp(Elem(mh, ch, 1), "PQ_TWO"));
    MemUnlock(mh);
    MemFree(mh);
}

static void ServerTests(void)
{
    char name[NW_USER_NAME_LENGTH + 4];
    NetWareBinderyObjectID id = 0xffffffff;
    NovellNodeSocketAddr a;
    char *t;
    NetWareConnectionIDTableItem *ct;
    int n = 0;

    t = F(PtrFn, E_SERVER_TABLE)();
    CHECK(t && !strcmp(t, "SRV1") && !strcmp(t + NW_USER_NAME_LENGTH, "SRV2"));
    ct = (NetWareConnectionIDTableItem *) F(PtrFn, E_CONN_TABLE)();
    CHECK(ct && ct[0].NCITI_connectionNumber == 7);
    while (F(WordFn, E_SCAN_SERVER)(id, name, &id) == NRC_GENERAL_SUCCESSFUL
	   && n < 5) {
	CHECK(n < 2 && !strcmp(name, n ? "SRV2" : "SRV1"));
	n++;
    }
    CHECK(n == 2);
    CHECK(F(WordFn, E_ATTACH)("SRV1") == NRC_GENERAL_SUCCESSFUL);
    CHECK(F(WordFn, E_ATTACH)("OTHER") != NRC_GENERAL_SUCCESSFUL);
    CHECK(F(WordFn, E_LOGIN)("SRV1", "mario", "secret", TRUE) ==
	  NRC_GENERAL_SUCCESSFUL);
    CHECK(F(WordFn, E_LOGIN)("SRV1", "mario", "bad", TRUE) ==
	  NRC_LOGIN_DENIED);
    CHECK(F(WordFn, E_LOGOUT)("SRV1") == 0 && F(WordFn, E_LOGOUT)("X") == 1);
    CHECK(F(WordFn, E_CHANGE_PASSWORD)("SRV1", "mario", "secret", "newer") ==
	  NRC_GENERAL_SUCCESSFUL);
    CHECK(F(WordFn, E_CHANGE_PASSWORD)("SRV1", "mario", "wrong", "newer") !=
	  NRC_GENERAL_SUCCESSFUL);
    CHECK(F(WordFn, E_SERVER_VERIFY)("SRV1", "mario", "secret") ==
	  NRC_GENERAL_SUCCESSFUL);
    CHECK(F(WordFn, E_SERVER_VERIFY)("SRV1", "mario", "x") !=
	  NRC_GENERAL_SUCCESSFUL);
    memset(&a, 0xff, sizeof(a));
    CHECK(F(WordFn, E_NET_ADDR)("SRV1", &a) == 0);
    CHECK(a.NNSAS_network.NNA_address[3] == 1 && a.NNSAS_node.NNOA_address[5]
	  == 0x55 && a.NNSAS_socket == 0x4567);
    CHECK(F(WordFn, E_WS_NET_ADDR)("SRV1", &a) == 0 &&
	  a.NNSAS_network.NNA_address[3] == 2);
    CHECK(F(WordFn, E_MAP_DRIVE)('K', "SYS:PUBLIC", "PUBLIC") == 0);
    CHECK(F(WordFn, E_MAP_DRIVE)('K', "SYS:X", "PUBLIC") != 0);
    CHECK(F(WordFn, E_UNMAP_DRIVE)('K') == 0);
    CHECK(F(WordFn, E_UNMAP_DRIVE)('L') != 0);
}

static void SemTests(void)
{
    MemHandle s;

    s = F(WordFn, E_OPEN_SEM)("SEM_A", 1, 18);
    CHECK(s == 5);
    CHECK(F(WordFn, E_OPEN_SEM)("SEM_B", 1, 18) == 0);
    CHECK(F(BoolFn, E_P_SEM)(s, 10));		/* got it */
    CHECK(!F(BoolFn, E_P_SEM)(s, 10));		/* timeout */
    F(VoidFn, E_V_SEM)(s);
    CHECK(F(BoolFn, E_P_SEM)(s, 10));
    F(VoidFn, E_V_ALL_SEM)(s);
    F(VoidFn, E_INFO_SEM)(s);
    F(VoidFn, E_CLOSE_SEM)(s);
    CHECK(!F(BoolFn, E_P_SEM)(s, 10));
}

static void MessagingTests(void)
{
    PortInfoStruct pi;
    word port, sock;

    memset(&pi, 0, sizeof(pi));
    pi.portNum = 1;
    memset(&pi, 0, sizeof(pi));
    pi.portNum = 2;
    pi.baudRate = 9600;
    port = F(WordFn, E_OPEN_PORT)(&pi);
    CHECK(port == 11);
    sock = F(WordFn, E_CREATE_SOCKET)(port, SID_TALK, SID_RFSD, SockCallback,
				      0x1234);
    CHECK(sock == 21);
    CHECK(F(WordFn, E_SEND_BUFFER)(port, sock, 77, 5, "hello") ==
	  NET_STATUS_OK);
    CHECK(sockCalls == 1 && sockSize == 5 && !strcmp(sockData, "HELLO") &&
	  sockExtra == 77 && sockOther == 0x1234);
    CHECK(F(WordFn, E_SET_TIMEOUT)(port, sock, 99) == NET_STATUS_OK);
    CHECK(F(WordFn, E_SET_TIMEOUT)(port, sock, 98) != NET_STATUS_OK);
    CHECK(F(WordFn, E_DESTROY_SOCKET)(port, sock) == NET_STATUS_OK);
    CHECK(sockDestroyed == 1);
    CHECK(F(WordFn, E_CLOSE_PORT)(port) == NET_STATUS_OK);
    CHECK(F(WordFn, E_CLOSE_PORT)(port + 1) != NET_STATUS_OK);
}

static void PrintTests(void)
{
    char buf[80];
    word err = 0;

    CHECK(!CapStart(1, "PQ_ONE", &err));
    CHECK(CapStart(2, "PQ_ONE", &err) && err == NET_ERR_INVALID_PORT);
    CHECK(!CapQueue(1, buf, &err) && !strcmp(buf, "PQ_ONE"));
    CHECK(!CapFlush(1, &err));
    CHECK(!CapEnd(1, &err));
    CHECK(!CapQueue(1, buf, &err) && !buf[0]);
    CHECK(!CapStart(1, "PQ_TWO", &err));
    CHECK(!CapCancel(1, &err));
    F(VoidFn, E_SET_BANNER)("Hello banner");
    F(VoidFn, E_GET_BANNER)(buf);
    CHECK(!strcmp(buf, "Hello banner"));
    F(VoidFn, E_SET_BANNER_STATUS)(1);
    CHECK(F(WordFn, E_GET_BANNER_STATUS)() == 1);
    F(VoidFn, E_SET_TIMEOUT_PRINT)(45);
    CHECK(F(WordFn, E_GET_TIMEOUT)() == 45);
}

static void MiscTests(void)
{
    NetObjectReadPropertyValueStruct p;
    char out[80], buf[NET_TEXT_MESSAGE_BUFFER_SIZE];
    word a = 0, b = 0, c = 0;

    memset(&p, 0, sizeof(p));
    p.NORPVS_objectName = "mario";
    p.NORPVS_objectType = NOT_USER;
    p.NORPVS_propertyName = "IDENTIFICATION";
    p.NORPVS_buffer = out;
    p.NORPVS_bufferSize = sizeof(out);
    out[0] = 0;
    CHECK(!F(BoolFn, E_READ_PROPERTY)(&p));
    CHECK(!strcmp(out, "IDENTIFICATION@mario"));

    CHECK(!F(BoolFn, E_TEXT_POLL)(buf));
    CHECK(F(BoolFn, E_TEXT_SEND)("zed", "hi"));
    CHECK(!F(BoolFn, E_TEXT_SEND)("bob", "hello bob"));
    CHECK(F(BoolFn, E_TEXT_POLL)(buf) && !strcmp(buf, "hello bob"));
    CHECK(!F(BoolFn, E_TEXT_POLL)(buf));

    F(VoidFn, E_VOLUME_NAME)(out, 2);
    CHECK(!strcmp(out, "SYS2"));
    CHECK(F(WordFn, E_DRIVE_PATH)(out, 'Y') == 0 &&
	  !strcmp(out, "SYS:USERS\\MARIO"));
    CHECK(F(WordFn, E_DRIVE_PATH)(out, 'Z') != 0);
    F(VoidFn, E_STATION_ADDRESS)(&a, &b, &c);
    CHECK(a == 0x1111 && b == 0x2222 && c == 0x3333);

    /* the packets of a NetWare driver are not here */
    CHECK(F(WordFn, E_OBJ_MESSAGE)() == NET_ERROR_UNSUPPORTED_FUNCTION);
}
/* LoadNet: the library with the default domain; fn[] is the entries */
static GeodeHandle LoadNet(const char *domain)
{
    GeodeLoadError e;
    GeodeHandle lib;
    int i;

    InitFileWriteString("Net library", "DomainName", domain);
    InitFileCommit();
    lib = GeodeUseLibrary("net.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("net.geo: GeodeLoadError %d\n", (int) e);
	return 0;
    }
    for (i = 0; i <= E_LAST; i++)
	fn[i] = ProcGetLibraryEntry(lib, i);
    return lib;
}

/* the Standalone domain: no network */
static void StandaloneTests(void)
{
    char full[80];
    word err = 0;
    MemHandle mh;
    ChunkHandle ch;
    GeodeHandle lib = LoadNet("STANDALONE");

    if (!lib)
	return;
    full[0] = 0;
    CHECK(!UserFullName("mario", full, &err));
    CHECK(!strcmp(full, "mario"));
    CHECK(F(WordFn, E_IN_GROUP)("mario", "staff") == 0);
    /* every other function: the driver's stub, with the carry set */
    CHECK(F(BoolFn, E_TEXT_SEND)("bob", "x"));
    mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    MemLock(mh);
    ch = F(EnumFn, E_ENUM_USERS)(NEBT_CHUNK_ARRAY_VAR_SIZED, mh);
    CHECK(ch && Count(mh, ch) == 0);
    MemUnlock(mh);
    MemFree(mh);
    GeodeFreeLibrary(lib);

    /* a domain with no driver: the library says so */
    lib = LoadNet("NOSUCH");
    if (!lib)
	return;
    err = 0;
    CHECK(F(BoolFn, E_TEXT_SEND)("bob", "x"));
    CHECK(!UserFullName("mario", full, &err) == 0 &&
	  err == NET_ERROR_DRIVER_NOT_FOUND);
    GeodeFreeLibrary(lib);
}


int main(int argc, char **argv)
{
    GeodeLoadError e;
    GeodeHandle lib, ansic, nlib;
    char *slash;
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
    strcat(top, "NETTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/NET", NULL, 0);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/net.geo", net_geode, net_geode_size);
    Put("SYSTEM/NET/ntdrv.geo", ntdrv_geode, ntdrv_geode_size);
    Put("SYSTEM/NET/standal.geo", standalone_geode, standalone_geode_size);
    {
	char ini[300];

	sprintf(ini, "%s%cgeos.ini", top, sep);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);

    /* no "InitDrivers": the library does not load */
    nlib = GeodeUseLibrary("net.geo", 0, 0, &e);
    CHECK(nlib == 0);

    InitFileWriteStringSection("Net library", "InitDrivers", "ntdrv.geo");
    InitFileWriteStringSection("Net library", "InitDrivers", "standal.geo");
    InitFileCommit();
    lib = nlib = LoadNet("TESTNET");
    if (!nlib)
	return 1;
    for (i = 0; i <= E_LAST; i++)
	CHECK(fn[i] != NULL);
    /* what Preflo and the Saver count on */
    CHECK(fn[5] == fn[E_LOGIN_NAME] && fn[21] == fn[E_VERIFY_PASSWORD]);
    CHECK(fn[0] == fn[2] && fn[1] == fn[3]);

    UserTests();
    ServerTests();
    SemTests();
    MessagingTests();
    PrintTests();
    MiscTests();
    GeodeFreeLibrary(lib);
    StandaloneTests();

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
