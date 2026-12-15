/*
 * streamCManager.c -- after streamCManager.asm: the global data of the
 * library (idata: the status of the serial ports, every port unknown and
 * invalid until the first SerialSetNotify has asked the driver).
 */
#include "streamCInt.h"

word SerialPortStatusMap[MAX_NUM_SERIAL_PORT] = {
    SERIAL_PORT_STATUS_UNKNOWN | SERIAL_PORT_INVALID,
    SERIAL_PORT_STATUS_UNKNOWN | SERIAL_PORT_INVALID,
    SERIAL_PORT_STATUS_UNKNOWN | SERIAL_PORT_INVALID,
    SERIAL_PORT_STATUS_UNKNOWN | SERIAL_PORT_INVALID,
    SERIAL_PORT_STATUS_UNKNOWN | SERIAL_PORT_INVALID,
    SERIAL_PORT_STATUS_UNKNOWN | SERIAL_PORT_INVALID,
    SERIAL_PORT_STATUS_UNKNOWN | SERIAL_PORT_INVALID,
    SERIAL_PORT_STATUS_UNKNOWN | SERIAL_PORT_INVALID
};
