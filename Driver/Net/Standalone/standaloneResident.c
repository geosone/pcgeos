/*
 * standaloneResident.c -- after standaloneResident.asm: the strategy
 * routine.  DR_INIT registers the domain "STANDALONE" with the net library;
 * the user functions are standaloneUser.c's; every other function is a
 * stub that returns with the carry set and the registers unchanged (the
 * asm's `Stub' returned with the carry of the range check of the
 * dispatcher).
 */
#include "standaloneInt.h"

static const char standaloneDomainName[] = "STANDALONE";

static GeodeHandle standaloneHandle;

/* RegisterDriver: register ourselves with the net library */
static Boolean StandaloneInit(DriverRegs *regs)
{
    standaloneHandle = (GeodeHandle) regs->DR_bx;
    (void) NetRegisterDomain(standaloneDomainName, StandaloneStrategy,
			     standaloneHandle);
    return FALSE;
}

/*
 * StandaloneExit: the domain goes (the asm left it to the library, which
 * frees the drivers when it detaches).
 */
static Boolean StandaloneExit(DriverRegs *regs)
{
    (void) regs;
    (void) NetUnregisterDomain(standaloneDomainName);
    return FALSE;
}

Boolean StandaloneStrategy(word function, DriverRegs *regs)
{
    switch (function) {
    case DR_INIT:
	return StandaloneInit(regs);
    case DR_EXIT:
	return StandaloneExit(regs);
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	return FALSE;
    case DR_NET_USER_FUNCTION:
	return StandaloneUserFunction(regs);
    case DR_NET_INITIALIZE_HECB:
    case DR_NET_SEND_HECB:
    case DR_NET_SEMAPHORE_FUNCTION:
    case DR_NET_GET_DEFAULT_CONNECTION_ID:
    case DR_NET_GET_SERVER_NAME_TABLE:
    case DR_NET_GET_CONNECTION_ID_TABLE:
    case DR_NET_SCAN_FOR_SERVER:
    case DR_NET_SERVER_ATTACH:
    case DR_NET_SERVER_LOGIN:
    case DR_NET_SERVER_LOGOUT:
    case DR_NET_SERVER_CHANGE_USER_PASSWORD:
    case DR_NET_SERVER_VERIFY_USER_PASSWORD:
    case DR_NET_SERVER_GET_NET_ADDR:
    case DR_NET_SERVER_GET_WS_NET_ADDR:
    case DR_NET_MAP_DRIVE:
    case DR_NET_MESSAGING:
    case DR_NET_PRINT_FUNCTION:
    case DR_NET_OBJECT_FUNCTION:
    case DR_NET_TEXT_MESSAGE_FUNCTION:
    case DR_NET_GET_VOLUME_NAME:
    case DR_NET_GET_DRIVE_CURRENT_PATH:
    case DR_NET_GET_STATION_ADDRESS:
    case DR_NET_UNMAP_DRIVE:
	return TRUE;		/* Stub */
    default:
	/* the asm: an EC fatal error, in NEC the carry */
	return TRUE;
    }
}
