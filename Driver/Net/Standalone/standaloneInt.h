/*
 * standaloneInt.h -- the Standalone network driver (standal.drvr) in C
 * (Port32/ABI.md 13fx): what the files share.
 */
#ifndef STANDALONEINT_H
#define STANDALONEINT_H

#include <geos.h>
#include <driver.h>
#include <geosdriver.h>
#include <Internal/netDrv.h>

/* standaloneResident.c */
extern Boolean StandaloneStrategy(word function, DriverRegs *regs);

/* standaloneUser.c */
extern Boolean StandaloneUserFunction(DriverRegs *regs);

#endif
