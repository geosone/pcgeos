/*
 * netUserInfo.c -- after netUserInfo.asm and the C stubs of netC.asm:
 * the workstation's and the user's information.  The asm's functions
 * took registers; the library's entry points here take the C stubs'
 * arguments (CInclude/net.h, Internal/netDrv.h).
 */
#include "netInt.h"
#include <Ansi/string.h>

static void Regs(DriverRegs *r, word sub)
{
    memset(r, 0, sizeof(*r));
    r->DR_ax = sub;
}

/* NetUserGetLoginName: the user's login name into `buffer' (NetLoginName) */
void _pascal NetUserGetLoginName(char *buffer)
{
    DriverRegs r;

    Regs(&r, NUF_GET_LOGIN_NAME);
    r.DR_dsSi = buffer;
    (void) NetCallDriver(DR_NET_USER_FUNCTION, &r);
}

/*
 * NetUserCheckIfInGroup: 0 if the user is in the group, else the NetError
 * (-1 if the driver set the carry without an error).
 */
word _pascal NetUserCheckIfInGroup(char *userName, char *groupName)
{
    DriverRegs r;

    Regs(&r, NUF_CHECK_IF_IN_GROUP);
    r.DR_dsSi = userName;
    r.DR_farPtr = groupName;
    if (!NetCallDriver(DR_NET_USER_FUNCTION, &r))
	return 0;
    return (word) r.DR_ax ? (word) r.DR_ax : (word) -1;
}

/* NetUserGetFullName: the full name of the user (NetUserFullName) */
Boolean _pascal NetUserGetFullName(const char *loginName, char *fullName,
				   word *error)
{
    DriverRegs r;
    Boolean carry;

    Regs(&r, NUF_GET_FULL_NAME);
    r.DR_dsSi = (void *) loginName;
    r.DR_farPtr = fullName;
    carry = NetCallDriver(DR_NET_USER_FUNCTION, &r);
    if (error)
	*error = (word) r.DR_ax;
    return carry;
}

/* NetGetDefaultConnectionID: the connection of the default server (1-8) */
NetWareConnectionID _pascal NetGetDefaultConnectionID(void)
{
    DriverRegs r;

    Regs(&r, 0);
    (void) NetCallDriver(DR_NET_GET_DEFAULT_CONNECTION_ID, &r);
    return (NetWareConnectionID) r.DR_ax;
}

/* NetGetConnectionNumber: the number of the connection (1-250) */
NetWareConnectionNumber _pascal NetGetConnectionNumber(void)
{
    DriverRegs r;

    Regs(&r, NUF_GET_CONNECTION_NUMBER);
    (void) NetCallDriver(DR_NET_USER_FUNCTION, &r);
    return (NetWareConnectionNumber) r.DR_cx;
}

/*
 * NetVerifyUserPassword: is the password the user's?  The return code
 * is the driver's al (NRC_GENERAL_SUCCESSFUL).  The lengths: the C stub
 * of the asm loaded al and ah with them, where the library expects them in
 * dl and dh; they are in dl and dh here.
 */
NetWareReturnCode _pascal NetVerifyUserPassword(char *userName, char *password,
						byte nameSize, byte passwordSize)
{
    DriverRegs r;
    NetVerifyPasswordParams params;

    Regs(&r, NUF_VERIFY_PASSWORD);
    params.NVPP_loginName = userName;
    params.NVPP_password = password;
    r.DR_bpPtr = &params;
    r.DR_dx = (dword) nameSize | ((dword) passwordSize << 8);
    (void) NetCallDriver(DR_NET_USER_FUNCTION, &r);
    return (NetWareReturnCode) r.DR_ax;
}

/* NetGetServerNameTable: the shell's table of eight server names */
char *_pascal NetGetServerNameTable(void)
{
    DriverRegs r;

    Regs(&r, 0);
    (void) NetCallDriver(DR_NET_GET_SERVER_NAME_TABLE, &r);
    return r.DR_dsSi;
}

/* NetGetConnectionIDTable: the shell's table of eight connections */
NetWareConnectionIDTableItem *_pascal NetGetConnectionIDTable(void)
{
    DriverRegs r;

    Regs(&r, 0);
    (void) NetCallDriver(DR_NET_GET_CONNECTION_ID_TABLE, &r);
    return r.DR_esSi;
}

/* NetScanForServer: the next server after `oldID' (0xffffffff: the first) */
NetWareReturnCode _pascal NetScanForServer(NetWareBinderyObjectID oldID,
					   char *nameBuffer,
					   NetWareBinderyObjectID *ID)
{
    DriverRegs r;

    Regs(&r, 0);
    r.DR_cx = oldID >> 16;
    r.DR_dx = oldID & 0xffff;
    r.DR_dsSi = nameBuffer;
    (void) NetCallDriver(DR_NET_SCAN_FOR_SERVER, &r);
    *ID = ((NetWareBinderyObjectID) (r.DR_cx & 0xffff) << 16) |
	    (r.DR_dx & 0xffff);
    return (NetWareReturnCode) r.DR_ax;
}

/* NetEnumConnectedUsers, NetEnumUsers: the chunk array in the block mh */
ChunkHandle _pascal NetEnumConnectedUsers(NetEnumBufferType bt, MemHandle mh)
{
    DriverRegs r;
    ChunkHandle chunk;

    memset(&r, 0, sizeof(r));
    (void) NetEnum(DR_NET_USER_FUNCTION, NUF_ENUM_CONNECTED_USERS, &r, bt,
		   mh, &chunk);
    return chunk;
}

ChunkHandle _pascal NetEnumUsers(NetEnumBufferType bt, MemHandle mh)
{
    DriverRegs r;
    ChunkHandle chunk;

    memset(&r, 0, sizeof(r));
    (void) NetEnum(DR_NET_USER_FUNCTION, NUF_ENUM_USERS, &r, bt, mh, &chunk);
    return chunk;
}

/*
 * NetTextMessageSend, NetTextMessagePoll: a text message to a user; the
 * message waiting.  Poll: TRUE if there is a message (in `buffer',
 * NET_TEXT_MESSAGE_BUFFER_SIZE bytes); a driver error is "no message".
 */
Boolean _pascal NetTextMessageSend(const char *user, const char *message)
{
    DriverRegs r;

    Regs(&r, NTMF_SEND_MESSAGE);
    r.DR_dsSi = (void *) user;
    r.DR_farPtr = (void *) message;
    return NetCallDriver(DR_NET_TEXT_MESSAGE_FUNCTION, &r);
}

Boolean _pascal NetTextMessagePoll(char *buffer)
{
    DriverRegs r;

    Regs(&r, NTMF_POLL_FOR_MESSAGE);
    r.DR_dsSi = buffer;
    if (!NetCallDriver(DR_NET_TEXT_MESSAGE_FUNCTION, &r))
	return FALSE;
    return (word) r.DR_ax == NET_STATUS_OK;
}
