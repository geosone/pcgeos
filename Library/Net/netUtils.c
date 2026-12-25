/*
 * netUtils.c -- after netUtils.asm: the call of the network driver and
 * the names of the domains.  strlen, strncpy and strcmp of the asm are
 * the C library's.
 */
#include "netInt.h"
#include "netDomain.h"

/*
 * NetCallDriver: call the strategy routine of the default domain
 * (init file: DomainName).  Without such a domain, the carry is set and
 * ax is NET_ERROR_DRIVER_NOT_FOUND.  The driver calls are one at a time.
 */
Boolean NetCallDriver(word function, DriverRegs *regs)
{
    DriverStrategy *strategy;
    Boolean carry;

    ThreadPSem(netDriverSem);
    strategy = NetFindDefaultStrategy();
    if (!strategy) {
	EC_WARNING(WARNING_INVALID_DOMAIN);
	ThreadVSem(netDriverSem);
	regs->DR_ax = NET_ERROR_DRIVER_NOT_FOUND;
	return TRUE;
    }
    carry = strategy(function, regs);
    ThreadVSem(netDriverSem);
    return carry;
}

/*
 * GetDomainFromDomainString: parse the domain name out of a domain
 * string ("/BERKELEY:/GO_BEARS/INSIK" gives "BERKELEY"): skip a leading
 * "/", copy up to ":" or the end.  The name has at most
 * NL_MAX_DOMAIN_NAME_LENGTH characters (the original's EC fatal error; a
 * longer name is cut here).
 */
void GetDomainFromDomainString(const char *domainString, char *dest)
{
    word n = 0;

    if (*domainString == '/')
	domainString++;
    while (*domainString && *domainString != ':') {
	EC_ERROR_IF(n >= NL_MAX_DOMAIN_NAME_LENGTH,
		    NL_ERROR_DOMAIN_NAME_TOO_LONG);
	if (n < NL_MAX_DOMAIN_NAME_LENGTH)
	    dest[n++] = *domainString;
	domainString++;
    }
    dest[n] = '\0';
}
