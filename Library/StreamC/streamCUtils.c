/*
 * streamCUtils.c -- after streamCUtils.asm: the utility routines of the
 * library.  The asm saved si, di and ds around a driver call and found
 * the strategy routine in the DriverInfoStruct; SCULoadDGroupDS has no
 * use on Port32 (flat data).
 */
#include "streamCInt.h"

/* SCUPrepareForDriverCall: the DriverInfoStruct of a driver handle */
DriverInfoStruct *
SCUPrepareForDriverCall(Handle driver)
{
    if (!driver)
	return NULL;
    return GeodeInfoDriver(driver);
}

/* SCUCall: the driver's strategy routine called with regs; a missing
 * driver is an error (STREAM_NO_DEVICE) */
Boolean
SCUCall(Handle driver, word function, DriverRegs *regs)
{
    DriverInfoStruct *dis = SCUPrepareForDriverCall(driver);

    if (!dis) {
	regs->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    return DriverCall(dis, function, regs);
}

/* SCUDoneWithDriverCall: 0 if no error (the carry clear), else the error
 * the driver left in ax */
word
SCUDoneWithDriverCall(Boolean carry, const DriverRegs *regs)
{
    return carry ? (word) regs->DR_ax : 0;
}
