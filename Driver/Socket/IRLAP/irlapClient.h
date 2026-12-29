/*
 * irlapClient.h -- what a client of the native interface of the IRLAP driver
 * sees (Port32/ABI.md 13ig stage 10, 13ih): the function codes of the driver
 * strategy and the indications of the callback.  The driver (irlapInt.h) and
 * the IrLMP library (Library/Irlmp/Isap) include it; the types have the Nir
 * names because the library also includes Internal/irlapDr.h, which has
 * IrlapConnectionParams and DiscoveryLog of the 16-bit interface under
 * their own names.
 */
#ifndef IRLAPCLIENT_H
#define IRLAPCLIENT_H

#include <geos.h>

#define NIR_URGENT_MASK			0x8000
#define NIR_REGISTER_NATIVE_CLIENT	0x4000
#define NIR_REGISTER_SOCKET_CLIENT	0x4002
#define NIR_UNREGISTER			0x4004
#define NIR_ADD_IRLAP_DOMAIN		0x4006
#define NIR_DISCOVERY_REQUEST		0x4008
#define NIR_DISCOVERY_RESPONSE		0x400a
#define NIR_UNITDATA_REQUEST		0x400c
#define NIR_CONNECT_REQUEST		0x400e
#define NIR_CONNECT_RESPONSE		0x4010
#define NIR_SNIFF_REQUEST		0x4012
#define NIR_DATA_REQUEST		0x4014
#define NIR_STATUS_REQUEST		0x4016
#define NIR_QOS_REQUEST			0x4018
#define NIR_RESET_REQUEST		0x401a
#define NIR_RESET_RESPONSE		0x401c
#define NIR_DISCONNECT_REQUEST		0x401e
#define NIR_ABORT_SNIFF			0x4020
#define NIR_SET_SNIFF_VARIABLES		0x4022
#define NIR_FLUSH_DATA_REQUESTS		0x4024
#define NIR_PRIMARY_REQUEST		0x4026
#define NIR_PRIMARY_RESPONSE		0x4028

#define IRLAP_DEFAULT_PORT		0xffff

#define NIR_DISCOVERY_INFO_SIZE		23

/* the masks of the supported values (IPBR_, IPMTA_, IPDS_, IPWS_, IPNB_,
 * IPMT_, IPLTT_ of irlapDr.h) */
typedef struct {
    byte	ICP_baudRate;
    byte	ICP_maxTurnAround;
    byte	ICP_dataSize;
    byte	ICP_windowSize;
    byte	ICP_numBof;
    byte	ICP_minTurnAround;
    byte	ICP_linkDisconnect;
    byte	ICP_dataSizeIn;
    byte	ICP_windowSizeIn;
} NirConnectionParams;

typedef struct {
    word	DL_flags;
    dword	DL_devAddr;
    byte	DL_info[NIR_DISCOVERY_INFO_SIZE];
} NirDiscoveryLog;

/* the connection request's QualityOfService (the layout of the port: the
 * parameters as NirConnectionParams, the device, the flags) */
typedef struct __attribute__((packed)) {
    NirConnectionParams QOS_param;
    dword	QOS_devAddr;
    word	QOS_flags;
} NirQos;

typedef struct {
    byte		DLB_flags;
    byte		DLB_lastIndex;
    byte		DLB_maxLogs;
    NirDiscoveryLog	DLB_log[1];	/* DLB_maxLogs entries */
} NirDiscoveryLogBlock;

/* the indications to the client (NativeIrlapIndication) */
typedef enum {
    NII_DISCOVERY_INDICATION, NII_DISCOVERY_CONFIRMATION,
    NII_UNITDATA_INDICATION, NII_CONNECT_INDICATION,
    NII_CONNECT_CONFIRMATION, NII_DATA_INDICATION, NII_STATUS_INDICATION,
    NII_STATUS_CONFIRMATION, NII_QOS_INDICATION, NII_RESET_INDICATION,
    NII_RESET_CONFIRMATION, NII_DISCONNECT_INDICATION,
    NII_PRIMARY_INDICATION, NII_PRIMARY_CONFIRM
} NirIndicationType;

typedef struct {
    NirIndicationType	type;
    word		flags;		/* DiscoveryLogFlags of a discovery indication */
    const NirDiscoveryLog *log;	/* the remote's log of an indication */
    NirDiscoveryLogBlock *block;	/* the log of a confirmation */
    word		status;		/* ISIT_* of a status indication */
    word		condition;	/* IrlapCondition of a disconnect indication */
    dword		devAddr;	/* the remote (connect indication) or ours (confirm) */
    word		connFlags;	/* IrlapConnectionFlags of a socket client's indication */
    const byte		*userAddr;	/* its 16 bytes of address */
    const NirConnectionParams *params;	/* the negotiated parameters */
    const byte		*data;		/* the data of a (unit)data indication: valid during the call */
    word		dataSize;
    word		seqInfo;
    word		resetType;	/* IRIT_LOCAL, IRIT_REMOTE */
    word		nUnacked;	/* the frames not acknowledged (disconnect indication) */
    const struct IrlapUnackedFrame *unacked;
} NirIndication;

#endif
