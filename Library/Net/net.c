/*
 * net.c -- after net.asm and netVariable.def: the net library's
 * variables.  The library lets applications reach the network drivers:
 * user information, servers, semaphores, printing, messaging
 * (Port32/ABI.md 13fx).
 *
 * The files of the library: init.c (entry, domains), netUtils.c (the call
 * of the driver), netUserInfo.c, netServer.c, semaphore.c, netPrint.c,
 * netMessaging.c, netObject.c, netDir.c, netEnum.c, netC.c (the C
 * stubs) and netEC.c.  alert.asm and netSocket.asm hold no code;
 * hecb.asm and msg.asm (NetCreateHECB, NetObjMessage and
 * NetUnpackHugeECBAndDispatchLocalMessage: the IPX/SPX packet of a
 * NetWare driver) are not ported (ABI.md 13fx).
 */
#include "netInt.h"

SemaphoreHandle netDriverSem;	/* driverSem: one driver call at a time */
