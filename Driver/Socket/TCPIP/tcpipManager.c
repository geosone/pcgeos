/*
 * tcpipManager.c -- after tcpipManager.asm: the driver table of the TCP/IP
 * driver.  SDPO_TYPE, SDPO_ADDRESS, SDPO_SUBLAYER, SDPO_MAX_PKT: the
 * preferences the driver has (the asm's SocketDriverPrefOptions).
 */
#include "tcpipInt.h"

#define SDPO_TYPE	0x8000
#define SDPO_ADDRESS	0x4000
#define SDPO_SUBLAYER	0x2000
#define SDPO_MAX_PKT	0x1000

SocketDriverInfoStruct DriverTable = {
    { DRIVER_STRATEGY(TcpipStrategy), 0, DRIVER_TYPE_SOCKET },
    (void *) TcpipClientStrategy,
    SDPO_TYPE | SDPO_ADDRESS | SDPO_SUBLAYER | SDPO_MAX_PKT, 0
};
