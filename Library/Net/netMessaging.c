/*
 * netMessaging.c -- after netMessaging.asm and the messaging C stubs of
 * netC.asm: ports and sockets of the network driver (a serial line; a
 * socket is a numbered connection with a callback for the arriving
 * buffers; NetMsgCreateSocket is in netC.c).
 */
#include "netInt.h"
#include <Ansi/string.h>

static void Regs(DriverRegs *r, word sub)
{
    memset(r, 0, sizeof(*r));
    r->DR_ax = sub;
}

/* NetMsgOpenPort: the port token (bx of the driver), 0 for none */
word _pascal NetMsgOpenPort(PortInfoStruct *portInfo)
{
    DriverRegs r;

    Regs(&r, NMF_OPEN_PORT);
    r.DR_dsSi = portInfo;
    r.DR_cx = sizeof(PortInfoStruct);
    (void) NetCallDriver(DR_NET_MESSAGING, &r);
    return (word) r.DR_bx;
}

/* the results of the following are ax of the driver (an error with the
 * carry) */
word _pascal NetMsgClosePort(word portToken)
{
    DriverRegs r;

    Regs(&r, NMF_CLOSE_PORT);
    r.DR_bx = portToken;
    (void) NetCallDriver(DR_NET_MESSAGING, &r);
    return (word) r.DR_ax;
}

word _pascal NetMsgDestroySocket(word portToken, word socketToken)
{
    DriverRegs r;

    Regs(&r, NMF_DESTROY_SOCKET);
    r.DR_bx = portToken;
    r.DR_dx = socketToken;
    (void) NetCallDriver(DR_NET_MESSAGING, &r);
    return (word) r.DR_ax;
}

word _pascal NetMsgSendBuffer(word portToken, word socketToken,
			      word extraData, word dataSize, char *data)
{
    DriverRegs r;

    Regs(&r, NMF_CALL_SERVICE);
    r.DR_bx = portToken;
    r.DR_dx = socketToken;
    r.DR_cx = dataSize;
    r.DR_dsSi = data;
    r.DR_bp = extraData;
    (void) NetCallDriver(DR_NET_MESSAGING, &r);
    return (word) r.DR_ax;
}

word _pascal NetMsgSetTimeOut(word portToken, word socketToken, word timeOut)
{
    DriverRegs r;

    Regs(&r, NMF_SET_TIMEOUT);
    r.DR_bx = portToken;
    r.DR_dx = socketToken;
    r.DR_cx = timeOut;
    (void) NetCallDriver(DR_NET_MESSAGING, &r);
    return (word) r.DR_ax;
}
