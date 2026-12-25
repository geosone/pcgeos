/*
 * netServer.c -- after netServer.asm and the C stubs of netC.asm: the
 * entry points that take a server name.
 */
#include "netInt.h"
#include <Ansi/string.h>

static void Regs(DriverRegs *r)
{
    memset(r, 0, sizeof(*r));
}

/* NetServerAttach: a NetWare-style attach to the file server; al */
word _pascal NetServerAttach(char *server)
{
    DriverRegs r;

    Regs(&r);
    r.DR_dsSi = server;
    (void) NetCallDriver(DR_NET_SERVER_ATTACH, &r);
    return (word) r.DR_ax;
}

/* NetServerChangeUserPassword: al = the return code, ah cleared */
word _pascal NetServerChangeUserPassword(char *server, char *userName,
					 char *oldPassword, char *newPassword)
{
    DriverRegs r;
    NetServerChangeUserPasswordFrame frame;

    Regs(&r);
    frame.NSCUPF_serverName = server;
    frame.NSCUPF_userName = userName;
    frame.NSCUPF_oldPassword = oldPassword;
    frame.NSCUPF_newPassword = newPassword;
    r.DR_bpPtr = &frame;
    (void) NetCallDriver(DR_NET_SERVER_CHANGE_USER_PASSWORD, &r);
    return (word) r.DR_ax;
}

/* NetServerVerifyUserPassword: al */
word _pascal NetServerVerifyUserPassword(char *server, char *login,
					 char *passwd)
{
    DriverRegs r;

    Regs(&r);
    r.DR_dsSi = server;
    r.DR_esDi = login;
    r.DR_farPtr = passwd;
    (void) NetCallDriver(DR_NET_SERVER_VERIFY_USER_PASSWORD, &r);
    return (word) r.DR_ax;
}

/* NetServerLogin: the return code in al, ah cleared */
word _pascal NetServerLogin(char *server, char *login, char *passwd,
			    Boolean reopenFiles)
{
    DriverRegs r;
    NetServerLoginFrame frame;

    Regs(&r);
    frame.NSLF_serverName = server;
    frame.NSLF_userName = login;
    frame.NSLF_password = passwd;
    frame.NSLF_reopenFiles = (byte) reopenFiles;
    r.DR_bpPtr = &frame;
    (void) NetCallDriver(DR_NET_SERVER_LOGIN, &r);
    return (word) (r.DR_ax & 0xff);
}

/* NetServerLogout: 0 if successful, 1 if there is no such server */
word _pascal NetServerLogout(char *server)
{
    DriverRegs r;

    Regs(&r);
    r.DR_dsSi = server;
    (void) NetCallDriver(DR_NET_SERVER_LOGOUT, &r);
    return (word) r.DR_ax;
}

/* NetServerGetNetAddr, NetServerGetWSNetAddr: the address in *np */
word _pascal NetServerGetNetAddr(char *server, NovellNodeSocketAddr *np)
{
    DriverRegs r;

    Regs(&r);
    r.DR_dsSi = server;
    r.DR_farPtr = np;
    (void) NetCallDriver(DR_NET_SERVER_GET_NET_ADDR, &r);
    return (word) r.DR_ax;
}

word _pascal NetServerGetWSNetAddr(char *server, NovellNodeSocketAddr *np)
{
    DriverRegs r;

    Regs(&r);
    r.DR_dsSi = server;
    r.DR_farPtr = np;
    (void) NetCallDriver(DR_NET_SERVER_GET_WS_NET_ADDR, &r);
    return (word) r.DR_ax;
}

/* NetGetStationAddress: the workstation's address, unique everywhere */
void _pascal NetGetStationAddress(word *a, word *b, word *c)
{
    DriverRegs r;

    Regs(&r);
    (void) NetCallDriver(DR_NET_GET_STATION_ADDRESS, &r);
    *a = (word) r.DR_ax;
    *b = (word) r.DR_bx;
    *c = (word) r.DR_cx;
}

/* NetMapDrive, NetUnmapDrive: a drive letter to a network directory */
word _pascal NetMapDrive(char letter, char *path, char *driveName)
{
    DriverRegs r;

    Regs(&r);
    r.DR_bx = (byte) letter;
    r.DR_dsSi = path;
    r.DR_farPtr = driveName;
    (void) NetCallDriver(DR_NET_MAP_DRIVE, &r);
    return (word) r.DR_ax;
}

word _pascal NetUnmapDrive(char letter)
{
    DriverRegs r;

    Regs(&r);
    r.DR_bx = (byte) letter;
    (void) NetCallDriver(DR_NET_UNMAP_DRIVE, &r);
    return (word) (r.DR_ax & 0xff);
}
