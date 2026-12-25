/*
 * ntdrv.c -- a network driver for the test of the net library
 * (Port32/Tests/Library/test_net.c): the domain TESTNET.  It answers the
 * library's calls with data of its own and checks how they arrive (the
 * registers of Internal/netDrv.h).
 */
#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <geosdriver.h>
#include <heap.h>
#include <Internal/netDrv.h>
#include <string.h>

static Boolean NtStrategy(word function, DriverRegs *r);

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(NtStrategy), 0, DRIVER_TYPE_NETWORK
};

static const char domain[] = "TESTNET";
static const char *const users[] = { "alice", "bob", "carol" };
static const char *const queues[] = { "PQ_ONE", "PQ_TWO" };
static const char *const servers[] = { "SRV1", "SRV2" };
static char serverNames[8][NW_USER_NAME_LENGTH];
static NetWareConnectionIDTableItem connTable[8];
static char captureQueue[NET_OBJECT_NAME_SIZE];
static char banner[NET_BANNER_TEXT_SIZE];
static word bannerStatus, printTimeout;
static char pending[NET_TEXT_MESSAGE_BUFFER_SIZE];
static int semValue = -1;
static NetMsgDriverCallback *sockCallback;
static word sockData;
static char mappedLetter;

static void Enum(DriverRegs *r, const char *const *list, int n)
{
    NetEnumCallbackData *d = r->DR_dsSi;
    int i;

    for (i = 0; i < n; i++) {
	d->NECD_curElement = (char *) list[i];
	NetEnumCallback(d);
    }
}

static Boolean User(DriverRegs *r)
{
    switch (r->DR_ax & 0xff) {
    case NUF_GET_LOGIN_NAME:
	strcpy(r->DR_dsSi, "mario");
	return FALSE;
    case NUF_GET_FULL_NAME:
	if (strcmp(r->DR_dsSi, "mario"))
	    return TRUE;
	strcpy(r->DR_farPtr, "Mario Test");
	return FALSE;
    case NUF_ENUM_CONNECTED_USERS:
	Enum(r, users, 1);
	return FALSE;
    case NUF_ENUM_USERS:
	Enum(r, users, 3);
	return FALSE;
    case NUF_VERIFY_PASSWORD: {
	NetVerifyPasswordParams *p = r->DR_bpPtr;

	/* dl, dh: the lengths */
	r->DR_ax = (!strcmp(p->NVPP_loginName, "mario") &&
		    !strcmp(p->NVPP_password, "secret") &&
		    (r->DR_dx & 0xff) == 5 && (r->DR_dx >> 8) == 6)
	    ? NRC_GENERAL_SUCCESSFUL : NRC_BINDERY_FAILURE;
	return FALSE;
    }
    case NUF_GET_CONNECTION_NUMBER:
	r->DR_cx = 7;
	return FALSE;
    case NUF_CHECK_IF_IN_GROUP:
	if (!strcmp(r->DR_dsSi, "mario") && !strcmp(r->DR_farPtr, "staff"))
	    return FALSE;
	r->DR_ax = NET_ERR_INVALID_PORT;
	return TRUE;
    }
    return TRUE;
}

static Boolean Semaphore(DriverRegs *r)
{
    switch (r->DR_ax & 0xff) {
    case NSF_OPEN:
	if (strcmp(r->DR_dsSi, "SEM_A")) {
	    r->DR_ax = NET_ERROR_UNSUPPORTED_FUNCTION;
	    return TRUE;
	}
	semValue = (int) r->DR_cx;
	r->DR_cx = 5;
	return FALSE;
    case NSF_P:
	if (r->DR_cx != 5 || semValue <= 0)
	    return TRUE;		/* timeout */
	semValue--;
	return FALSE;
    case NSF_V:
	semValue++;
	return FALSE;
    case NSF_CLOSE:
	semValue = -1;
	return FALSE;
    }
    return TRUE;
}

static Boolean Messaging(DriverRegs *r)
{
    switch (r->DR_ax & 0xff) {
    case NMF_OPEN_PORT: {
	PortInfoStruct *p = r->DR_dsSi;

	if (r->DR_cx != sizeof(PortInfoStruct) || p->portNum != 2 ||
	    p->baudRate != 9600) {
	    r->DR_ax = NET_ERR_INVALID_PORT;
	    return TRUE;
	}
	r->DR_bx = 11;
	return FALSE;
    }
    case NMF_CLOSE_PORT:
	r->DR_ax = r->DR_bx == 11 ? NET_STATUS_OK : NET_ERR_INVALID_PORT_TOKEN;
	return r->DR_bx != 11;
    case NMF_CREATE_SOCKET:
	if (r->DR_bx != 11 || r->DR_cx != SID_TALK || r->DR_bp != SID_RFSD) {
	    r->DR_ax = NET_ERR_INVALID_PORT_TOKEN;
	    return TRUE;
	}
	sockCallback = r->DR_farPtr;
	sockData = (word) r->DR_si;
	r->DR_ax = 21;
	return FALSE;
    case NMF_CALL_SERVICE:
	if (r->DR_bx != 11 || r->DR_dx != 21) {
	    r->DR_ax = NET_ERR_INVALID_SOCKET_TOKEN;
	    return TRUE;
	}
	/* the buffer comes back, upper case, to the callback */
	{
	    char echo[40];
	    word i, n = (word) r->DR_cx;
	    const char *s = r->DR_dsSi;

	    for (i = 0; i < n && i < sizeof(echo) - 1; i++)
		echo[i] = (s[i] >= 'a' && s[i] <= 'z') ? s[i] - 32 : s[i];
	    echo[i] = 0;
	    sockCallback(echo, i, (word) r->DR_bp, sockData);
	}
	r->DR_ax = NET_STATUS_OK;
	return FALSE;
    case NMF_DESTROY_SOCKET:
	if (r->DR_bx != 11 || r->DR_dx != 21) {
	    r->DR_ax = NET_ERR_INVALID_SOCKET_TOKEN;
	    return TRUE;
	}
	sockCallback(NULL, SOCKET_DESTROYED, 0, sockData);
	r->DR_ax = NET_STATUS_OK;
	return FALSE;
    case NMF_SET_TIMEOUT:
	r->DR_ax = (r->DR_bx == 11 && r->DR_dx == 21 && r->DR_cx == 99)
	    ? NET_STATUS_OK : NET_ERR_SEND_TIMEOUT;
	return r->DR_ax != NET_STATUS_OK;
    }
    return TRUE;
}

static Boolean Print(DriverRegs *r)
{
    switch (r->DR_ax & 0xff) {
    case NPF_ENUM_PRINT_QUEUES:
	Enum(r, queues, 2);
	return FALSE;
    case NPF_START_CAPTURE:
	if (r->DR_bx != 1) {
	    r->DR_ax = NET_ERR_INVALID_PORT;
	    return TRUE;
	}
	strcpy(captureQueue, r->DR_farPtr);
	return FALSE;
    case NPF_CANCEL_CAPTURE:
    case NPF_END_CAPTURE:
	captureQueue[0] = 0;
	return FALSE;
    case NPF_FLUSH_CAPTURE:
	return FALSE;
    case NPF_GET_CAPTURE_QUEUE:
	strcpy(r->DR_dsSi, captureQueue);
	return FALSE;
    case NPF_SET_BANNER:
	strncpy(banner, r->DR_dsSi, sizeof(banner) - 1);
	return FALSE;
    case NPF_GET_BANNER:
	strcpy(r->DR_dsSi, banner);
	return FALSE;
    case NPF_SET_BANNER_STATUS:
	bannerStatus = (word) r->DR_bx;
	return FALSE;
    case NPF_GET_BANNER_STATUS:
	r->DR_bx = bannerStatus;
	return FALSE;
    case NPF_SET_TIMEOUT:
	printTimeout = (word) r->DR_bx;
	return FALSE;
    case NPF_GET_TIMEOUT:
	r->DR_bx = printTimeout;
	return FALSE;
    }
    return TRUE;
}

static Boolean Object(DriverRegs *r)
{
    static const char *const props[] = { "IDENTIFICATION", "GROUPS" };

    switch (r->DR_ax & 0xff) {
    case NOF_READ_PROPERTY_VALUE: {
	NetObjectReadPropertyValueStruct *p = r->DR_bpPtr;

	if (p->NORPVS_objectType != NOT_USER)
	    return TRUE;
	strncpy(p->NORPVS_buffer, p->NORPVS_propertyName, p->NORPVS_bufferSize);
	strncat(p->NORPVS_buffer, "@", p->NORPVS_bufferSize);
	strncat(p->NORPVS_buffer, p->NORPVS_objectName, p->NORPVS_bufferSize);
	return FALSE;
    }
    case NOF_ENUM_PROPERTIES:
	Enum(r, props, 2);
	return FALSE;
    }
    return TRUE;
}

static Boolean NtStrategy(word function, DriverRegs *r)
{
    int i;

    switch (function) {
    case DR_INIT:
	for (i = 0; i < 2; i++)
	    strcpy(serverNames[i], servers[i]);
	connTable[0].NCITI_slotInUse = 0xff;
	connTable[0].NCITI_connectionNumber = 7;
	NetRegisterDomain(domain, NtStrategy, (GeodeHandle) r->DR_bx);
	return FALSE;
    case DR_EXIT:
	NetUnregisterDomain(domain);
	return FALSE;
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	return FALSE;
    case DR_NET_USER_FUNCTION:
	return User(r);
    case DR_NET_SEMAPHORE_FUNCTION:
	return Semaphore(r);
    case DR_NET_GET_DEFAULT_CONNECTION_ID:
	r->DR_ax = 3;
	return FALSE;
    case DR_NET_GET_SERVER_NAME_TABLE:
	r->DR_dsSi = serverNames;
	return FALSE;
    case DR_NET_GET_CONNECTION_ID_TABLE:
	r->DR_esSi = connTable;
	return FALSE;
    case DR_NET_SCAN_FOR_SERVER: {
	dword id = ((dword) r->DR_cx << 16) | (r->DR_dx & 0xffff);

	if (id == 0xffffffff)
	    id = 0;
	if (id >= 2) {
	    r->DR_ax = NRC_NO_SUCH_OBJECT;
	    return TRUE;
	}
	strcpy(r->DR_dsSi, servers[id]);
	id++;
	r->DR_cx = id >> 16;
	r->DR_dx = id & 0xffff;
	r->DR_ax = NRC_GENERAL_SUCCESSFUL;
	return FALSE;
    }
    case DR_NET_SERVER_ATTACH:
	r->DR_ax = strcmp(r->DR_dsSi, "SRV1") ? NRC_NO_SUCH_OBJECT
	    : NRC_GENERAL_SUCCESSFUL;
	return FALSE;
    case DR_NET_SERVER_LOGIN: {
	NetServerLoginFrame *f = r->DR_bpPtr;

	r->DR_ax = (!strcmp(f->NSLF_serverName, "SRV1") &&
		    !strcmp(f->NSLF_userName, "mario") &&
		    !strcmp(f->NSLF_password, "secret") && f->NSLF_reopenFiles)
	    ? NRC_GENERAL_SUCCESSFUL : NRC_LOGIN_DENIED;
	return FALSE;
    }
    case DR_NET_SERVER_LOGOUT:
	r->DR_ax = strcmp(r->DR_dsSi, "SRV1") ? 1 : 0;
	return FALSE;
    case DR_NET_SERVER_CHANGE_USER_PASSWORD: {
	NetServerChangeUserPasswordFrame *f = r->DR_bpPtr;

	r->DR_ax = (!strcmp(f->NSCUPF_serverName, "SRV1") &&
		    !strcmp(f->NSCUPF_userName, "mario") &&
		    !strcmp(f->NSCUPF_oldPassword, "secret") &&
		    !strcmp(f->NSCUPF_newPassword, "newer"))
	    ? NRC_GENERAL_SUCCESSFUL : NRC_BINDERY_FAILURE;
	return FALSE;
    }
    case DR_NET_SERVER_VERIFY_USER_PASSWORD:
	r->DR_ax = (!strcmp(r->DR_dsSi, "SRV1") &&
		    !strcmp(r->DR_esDi, "mario") &&
		    !strcmp(r->DR_farPtr, "secret"))
	    ? NRC_GENERAL_SUCCESSFUL : NRC_BINDERY_FAILURE;
	return FALSE;
    case DR_NET_SERVER_GET_NET_ADDR:
    case DR_NET_SERVER_GET_WS_NET_ADDR: {
	NovellNodeSocketAddr *a = r->DR_farPtr;

	memset(a, 0, sizeof(*a));
	a->NNSAS_network.NNA_address[3] = function == DR_NET_SERVER_GET_NET_ADDR
	    ? 1 : 2;
	a->NNSAS_node.NNOA_address[5] = 0x55;
	a->NNSAS_socket = 0x4567;
	r->DR_ax = 0;
	return FALSE;
    }
    case DR_NET_MAP_DRIVE:
	mappedLetter = (char) (r->DR_bx & 0xff);
	r->DR_ax = (!strcmp(r->DR_dsSi, "SYS:PUBLIC") &&
		    !strcmp(r->DR_farPtr, "PUBLIC")) ? 0 : 0x98;
	return FALSE;
    case DR_NET_UNMAP_DRIVE:
	r->DR_ax = (char) (r->DR_bx & 0xff) == mappedLetter ? 0 : 0x98;
	return FALSE;
    case DR_NET_MESSAGING:
	return Messaging(r);
    case DR_NET_PRINT_FUNCTION:
	return Print(r);
    case DR_NET_OBJECT_FUNCTION:
	return Object(r);
    case DR_NET_TEXT_MESSAGE_FUNCTION:
	if ((r->DR_ax & 0xff) == NTMF_SEND_MESSAGE) {
	    if (strcmp(r->DR_dsSi, "bob"))
		return TRUE;
	    strncpy(pending, r->DR_farPtr, sizeof(pending) - 1);
	    return FALSE;
	}
	if (!pending[0]) {
	    r->DR_ax = NET_ERR_REPLY_ERROR;	/* no message: carry set, ax != OK */
	    return TRUE;
	}
	strcpy(r->DR_dsSi, pending);
	pending[0] = 0;
	r->DR_ax = NET_STATUS_OK;
	return TRUE;			/* a message: the carry and ax OK */
    case DR_NET_GET_VOLUME_NAME:
	strcpy(r->DR_dsSi, "SYS");
	((char *) r->DR_dsSi)[3] = (char) ('0' + (r->DR_dx & 0xff));
	((char *) r->DR_dsSi)[4] = 0;
	return FALSE;
    case DR_NET_GET_DRIVE_CURRENT_PATH:
	strcpy(r->DR_dsSi, "SYS:USERS\\MARIO");
	r->DR_ax = (r->DR_dx & 0xff) == 'Y' ? 0 : 0x98;
	return FALSE;
    case DR_NET_GET_STATION_ADDRESS:
	r->DR_ax = 0x1111;
	r->DR_bx = 0x2222;
	r->DR_cx = 0x3333;
	return FALSE;
    }
    return TRUE;
}
