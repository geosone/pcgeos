/*
 * netInt.h -- what the files of the net library share (Port32/ABI.md
 * 13fx): after netConstant.def and netVariable.def.
 */
#ifndef NETINT_H
#define NETINT_H

#include <geos.h>
#include <ec.h>
#include <sem.h>
#include <file.h>
#include <geode.h>
#include <initfile.h>
#include <heap.h>
#include <chunkarr.h>
#include <driver.h>
#include <geosdriver.h>
#include <net.h>
#include <Internal/netDrv.h>

/* FatalErrors and Warnings of netConstant.def */
#if ERROR_CHECK
typedef enum {
    WARNING_INVALID_DOMAIN = 0x7100,
    WARNING_NO_DEFAULT_DOMAIN,
    COULD_NOT_LOAD_NET_DRIVER,
    NL_ERROR,
    NL_ERROR_ILLEGAL_BUFFER_TYPE,
    NL_ERROR_DOMAIN_NAME_TOO_LONG,
    NL_ERROR_DRIVER_TRASHED_DS,
    NET_LIBRARY_ATTACHED_TWICE,
    NET_DRIVER_DID_NOT_REFERENCE_NET_LIBRARY,
    NET_DRIVER_NOT_EXITED
} NetErrorCodes;
#endif

/* the library's variables (netVariable.def) */
extern SemaphoreHandle netDriverSem;

/* netUtils.c */
extern Boolean NetCallDriver(word function, DriverRegs *regs);
extern void GetDomainFromDomainString(const char *domainString, char *dest);

/* netEnum.c */
extern Boolean NetEnum(word function, byte subFunction, DriverRegs *regs,
		       NetEnumBufferType bufferType, MemHandle mh,
		       ChunkHandle *chunk);

#endif
