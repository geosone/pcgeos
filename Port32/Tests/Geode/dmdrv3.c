/*
 * dmdrv3.c -- a mailbox data driver (token "DMTS") with the capability
 * MBDC_CUSTOM_ERROR_STRING: it answers DR_MBDD_GET_CUSTOM_ERROR_STRING
 * (function 8 + 2 * 14) with a text (Library/Mailbox/Utils' test).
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
    0x00040003, 0x0001
};

static Boolean DmStrategy(word function, DriverRegs *r)
{
    if (function == 8 + 2 * 14) {
	r->DR_farPtr = (void *) "Insert the card with the test driver";
	return FALSE;
    }
    return FALSE;
}
