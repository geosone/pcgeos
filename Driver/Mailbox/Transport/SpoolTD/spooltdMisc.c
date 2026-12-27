/*
 * spooltdMisc.c -- after spooltdMisc.asm: the data formats the driver
 * prints.
 */
#include "spooltdInt.h"

/* the formats, the best first */
static const MailboxDataFormat spooltdFormats[] = {
    { GMDFID_STREAM_GSTRING, MANUFACTURER_ID_GEOWORKS },
    { GMDFID_TEXT_CHAIN, MANUFACTURER_ID_GEOWORKS },
    { GMDFID_INK, MANUFACTURER_ID_GEOWORKS }
};
#define NUM_FORMATS	(sizeof(spooltdFormats) / sizeof(spooltdFormats[0]))

/* the index of the format in the list the message has, -1 if none */
static int TryFormat(const MailboxDataFormat *f, word n, word id)
{
    word i;

    for (i = 0; i < n; i++)
	if (f[i].MDF_id == id && f[i].MDF_manuf == MANUFACTURER_ID_GEOWORKS)
	    return i;
    return -1;
}

/* DR_farPtr = the formats of the message, DR_bx = how many: the best one
 * the driver prints in DR_ax (-1: none) */
Boolean SpoolTDChooseFormat(DriverRegs *r)
{
    const MailboxDataFormat *f = r->DR_farPtr;
    word n = (word) r->DR_bx, i;
    int found;

    for (i = 0; i < NUM_FORMATS; i++) {
	found = TryFormat(f, n, spooltdFormats[i].MDF_id);
	if (found >= 0) {
	    r->DR_ax = (dword) found;
	    return FALSE;
	}
    }
    r->DR_ax = (dword) -1;
    return FALSE;
}

/* DR_farPtr = a buffer, DR_ax = how many fit: how many the driver has in
 * DR_ax (the buffer holds as many as fit) */
Boolean SpoolTDGetFormats(DriverRegs *r)
{
    word fit = (word) r->DR_ax, n = NUM_FORMATS;

    if (r->DR_farPtr) {
	if (fit < n)
	    n = fit;
	memcpy(r->DR_farPtr, spooltdFormats, n * sizeof(MailboxDataFormat));
    }
    r->DR_ax = NUM_FORMATS;
    return FALSE;
}
