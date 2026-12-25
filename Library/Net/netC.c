/*
 * netC.c -- after netC.asm: the C stubs.  Most stubs of the asm took the
 * C arguments into registers for the library's register-based
 * routines; the library's entry points here have the C arguments
 * already (netUserInfo.c, netServer.c, semaphore.c, netPrint.c,
 * netMessaging.c).  What stays is NetMsgCreateSocket with its callback
 * intercept.
 */
#include "netInt.h"
#include <Ansi/string.h>

/* NetMsgCreateSocket's block: the caller's callback and its word */
typedef struct {
    NetSocketCallback	*NMCC_Callback;
    word		NMCC_Other;
} NetMsgCCallbackStruct;

/*
 * CallbackIntercept: the driver's callback of every socket; it calls the
 * caller's callback with the caller's word and frees the block when the
 * socket is destroyed (size 0).
 */
static void CallbackIntercept(char *data, word size, word extraData,
			      word driverData)
{
    MemHandle mh = (MemHandle) driverData;
    NetMsgCCallbackStruct *cb = MemLock(mh);
    NetSocketCallback *callback = cb->NMCC_Callback;
    word other = cb->NMCC_Other;

    callback(data, size, extraData, other);
    if (size == SOCKET_DESTROYED)
	MemFree(mh);
    else
	MemUnlock(mh);
}

/*
 * NetMsgCreateSocket: a socket on the port with our ID and the
 * destination ID; the callback is for the arriving buffers.  Returns the
 * socket token (ax of the driver).
 */
word _pascal NetMsgCreateSocket(word portToken, SocketID socketID,
				SocketID destID, NetSocketCallback *callback,
				word callbackData)
{
    DriverRegs r;
    MemHandle mh;
    NetMsgCCallbackStruct *cb;

    mh = MemAlloc(sizeof(NetMsgCCallbackStruct), HF_SHARABLE,
		  HAF_STANDARD_NO_ERR_LOCK);
    cb = MemDeref(mh);
    cb->NMCC_Callback = callback;
    cb->NMCC_Other = callbackData;
    MemUnlock(mh);
    memset(&r, 0, sizeof(r));
    r.DR_ax = NMF_CREATE_SOCKET;
    r.DR_bx = portToken;
    r.DR_cx = (dword) socketID;
    r.DR_bp = (dword) destID;
    r.DR_farPtr = (void *) CallbackIntercept;
    r.DR_si = mh;
    if (NetCallDriver(DR_NET_MESSAGING, &r))
	MemFree(mh);		/* no socket, no callback (the asm lost it) */
    return (word) r.DR_ax;
}

/*
 * NetObjMessage, NetCreateHECB, NetUnpackHugeECBAndDispatchLocalMessage:
 * IPX/SPX packets of a NetWare driver (hecb.asm, msg.asm), not ported.  The
 * entries are there so that the numbers of the others are the asm's; they
 * return the error of a driver that does not do it.
 */
word _pascal NetObjMessage(void)
{
    return NET_ERROR_UNSUPPORTED_FUNCTION;
}

word _pascal NetCreateHECB(void)
{
    return NET_ERROR_UNSUPPORTED_FUNCTION;
}

word _pascal NetUnpackHugeECBAndDispatchLocalMessage(void)
{
    return NET_ERROR_UNSUPPORTED_FUNCTION;
}
