/*
 * standalone.c -- after standalone.asm: the driver table (the strategy
 * routine of standaloneResident.c).  A standalone workstation has no
 * network; the driver answers the net library's calls with no data.
 */
#include "standaloneInt.h"

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(StandaloneStrategy), 0, DRIVER_TYPE_NETWORK
};
