/*
 * irlapInitExit.c -- the .ini file of the IRLAP driver (irlapInitExit.asm:
 * IrlapGetParamsFromInitFile, InitializeNegotiationParams; the keys of
 * irlapStrings.asm).  The category is "irlap": port (COM1), address (the
 * device name of a socket client, 15 characters, default UNKNOWN), baudRate,
 * maxTurnaround, dataSize, windowSize, numBOFs, minTurnaround and
 * linkDisconnect (the IPBR_/IPMTA_/... masks).  Port32/ABI.md 13ig stage 11.
 */
#include <geos.h>
#include <string.h>
#include <initfile.h>
#include <geosdriver.h>
#include "irlapInt.h"
#include "irlapNative.h"

#define CATEGORY	"irlap"
/* the defaults: the masks of Internal/irlapDr.h */
#define IPBR_9600BPS	0x02
#define IPMTA_500MS	0x01
#define IPDS_64BYTES	0x01
#define IPWS_1FRAME	0x01
#define IPNB_5BOF	0x08
#define IPMT_10MS	0x01
#define IPLTT_3SEC	0x01

static byte
ReadParam(const char *key, byte def)
{
    word v;

    if (InitFileReadInteger(CATEGORY, key, &v)) {
	return def;
    }
    return (byte) v;
}

/* the serial port number: the one given, or [irlap] port, else COM1 (0) */
word
IrlapIniPort(word port)
{
    word v;

    if (port != IRLAP_DEFAULT_PORT) {
	return port;
    }
    if (InitFileReadInteger(CATEGORY, "port", &v)) {
	return 0;
    }
    return v;
}

/* the address of a socket client into its discovery info */
void
IrlapIniAddress(IrlapStation *st)
{
    char buf[IRLAP_ADDRESS_LEN + 1];
    word size = 0;
    byte *info = st->IS_discoveryXIDFrame.IDXF_discoveryInfo;

    memset(buf, 0, sizeof(buf));
    if (InitFileReadStringBuffer(CATEGORY, "address", buf, sizeof(buf), &size) ||
	!buf[0]) {
	strcpy(buf, "UNKNOWN");
    }
    buf[IRLAP_ADDRESS_LEN - 1] = 0;	/* the last character is cut at 16 */
    memset(info, 0, IRLAP_ADDRESS_LEN);
    memcpy(info, buf, strlen(buf));
    st->IS_discoveryXIDFrame.IDXF_version = 0x10;
}

/* IrlapEnv.getParams: InitializeNegotiationParams */
void
IrlapIniParams(void *ctx, IrlapConnectionParams *p)
{
    (void) ctx;
    memset(p, 0, sizeof(*p));
    p->ICP_baudRate = ReadParam("baudRate", IPBR_9600BPS);
    p->ICP_maxTurnAround = ReadParam("maxTurnaround", IPMTA_500MS);
    p->ICP_dataSizeIn = ReadParam("dataSize", IPDS_64BYTES);
    p->ICP_windowSizeIn = ReadParam("windowSize", IPWS_1FRAME);
    p->ICP_numBof = ReadParam("numBOFs", IPNB_5BOF);
    p->ICP_minTurnAround = ReadParam("minTurnaround", IPMT_10MS);
    p->ICP_linkDisconnect = ReadParam("linkDisconnect", IPLTT_3SEC);
}
