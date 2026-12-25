/*
 * dmdrv1.c, dmdrv2.c -- two mailbox drivers (token "DMTS") for the test of
 * the driver map (Library/Mailbox/DMap): the DriverInfoStruct, the 32-bit
 * token and the attribute word.  dmdrv2.c is the same with other values.
 */
#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <geosdriver.h>

static Boolean DmStrategy(word function, DriverRegs *r);

struct {
    DriverInfoStruct	info;
    dword		token;
    word		attrs;
} DriverTable = {
    { DRIVER_STRATEGY(DmStrategy), 0, DRIVER_TYPE_MAILBOX_DATA },
    0x00040002, 0x2222
};

static Boolean DmStrategy(word function, DriverRegs *r)
{
    (void) function;
    (void) r;
    return FALSE;
}
