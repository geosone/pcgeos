/*
 * streamCDriver.c -- after streamCDriver.asm: the generic way to call into
 * a GEOS driver.  DriverCallEntryPoint loads the registers of the
 * DriverPassParams, calls the strategy routine of the driver and stores
 * the registers and the carry in the DriverReturnParams.  The 16-bit
 * ds:si and es:di pairs are the pointers dsSi and esDi on Port32
 * (streamC.h).
 */
#include "streamCInt.h"

void
DriverCallEntryPoint(Handle driver, word function,
		     DriverPassParams *passParams,
		     DriverReturnParams *returnParams)
{
    DriverRegs r;
    Boolean carry;

    memset(&r, 0, sizeof(r));
    r.DR_ax = passParams->ax;
    r.DR_bx = passParams->bx;
    r.DR_cx = passParams->cx;
    r.DR_dx = passParams->dx;
    r.DR_si = passParams->si;
    r.DR_bp = passParams->bp;
    r.DR_dsSi = passParams->dsSi;
    r.DR_esDi = passParams->esDi;
    r.DR_esSi = passParams->esDi;
    r.DR_bpPtr = (void *) (size_t) passParams->bp;
    r.DR_farPtr = passParams->farPtr;
    carry = SCUCall(driver, function, &r) ? TRUE : FALSE;
    returnParams->ax = (word) r.DR_ax;
    returnParams->bx = (word) r.DR_bx;
    returnParams->cx = (word) r.DR_cx;
    returnParams->dx = (word) r.DR_dx;
    returnParams->si = (word) r.DR_si;
    returnParams->di = (word) r.DR_di;
    returnParams->bp = (word) r.DR_bp;
    returnParams->dsSi = r.DR_dsSi;
    returnParams->esDi = r.DR_esDi;
    returnParams->flags = carry ? CPU_CARRY : 0;
}
