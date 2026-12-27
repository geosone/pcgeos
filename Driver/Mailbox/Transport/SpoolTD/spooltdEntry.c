/*
 * spooltdEntry.c -- after spooltdEntry.asm and spooltdVariable.def: the
 * driver table and the strategy routine.
 */
#include "spooltdInt.h"

static Boolean SpoolTDStrategy(word function, DriverRegs *r);

const MBTDInfoC DriverTable = {
    { DRIVER_STRATEGY(SpoolTDStrategy), 0, DRIVER_TYPE_MAILBOX_TRANSPORT },
    GMTID_PRINT_SPOOLER,		/* (the manufacturer, 0, is the high word) */
    MBTC_REPORTS_PROGRESS | MBTC_REQUIRES_TRANSPORT_HINT,
    MAXIMUM_PRINTER_NAME_LENGTH + sizeof(JobParameters)
};

static Boolean SpoolTDStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_MBTD_GET_ADDRESS_CONTROLLER:	return SpoolTDGetAddressController(r);
    case DR_MBTD_PREPARE_FOR_TRANSPORT:		return SpoolTDPrepareForTransport(r);
    case DR_MBTD_CONNECT:			return SpoolTDConnect(r);
    case DR_MBTD_TRANSMIT_MESSAGE:		return SpoolTDTransmitMessage(r);
    case DR_MBTD_END_CONNECT:			return SpoolTDEndConnect(r);
    case DR_MBTD_CHOOSE_FORMAT:			return SpoolTDChooseFormat(r);
    case DR_MBTD_CHECK_MEDIUM:			return SpoolTDCheckMedium(r);
    case DR_MBTD_GET_MAX_ADDRESS_SIZE:		return SpoolTDGetMaxAddressSize(r);
    case DR_MBTD_GET_ADDRESS_MEDIUM:		return SpoolTDGetAddressMedium(r);
    case DR_MBTD_GET_MEDIUM_PARAMS:		return SpoolTDGetMediumParams(r);
    case DR_MBTD_GET_TRANSPORT_OPTIONS_INFO:
	r->DR_cx = 1;
	return FALSE;
    case DR_MBTD_ESC_GET_FORMATS:		return SpoolTDGetFormats(r);
    }
    /* init, exit, suspend, unsuspend, done with transport, check medium
     * connection (a printer is always connected), delete, retrieve: nothing */
    return FALSE;
}
