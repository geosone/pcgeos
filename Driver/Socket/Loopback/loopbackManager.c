/*
 * loopbackManager.c -- after loopbackManager.asm: the driver table.
 */
#include "loopbackInt.h"

SocketDriverInfoStruct DriverTable = {
    { DRIVER_STRATEGY(LoopbackStrategy), 0, DRIVER_TYPE_SOCKET },
    NULL, SDPO_CUSTOM_UI, 0
};
