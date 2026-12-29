/*
 * irlapNative.h -- the native interface of the IRLAP driver for Port32
 * (irlap.asm: IrlapNative*; Port32/ABI.md 13ig stage 10).  The strategy is
 * called with the NIR_ function code and a DriverRegs:
 *
 *   NIR_REGISTER_NATIVE_CLIENT / NIR_REGISTER_SOCKET_CLIENT
 *	DR_ax    serial port (0 = COM1; IRLAP_DEFAULT_PORT: [irlap] port, else 0)
 *	DR_farPtr  the client's indication function (IrlapClientCallback)
 *	DR_esDi  its context
 *	DR_dsSi  native: 23 bytes DiscoveryInfo, socket: the domain name
 *	DR_bx    socket: the domain handle
 *	  -> DR_bx client handle; TRUE (carry) with DR_bx = IrlapError
 *   NIR_UNREGISTER           DR_bx client  -> DR_bx domain handle (socket)
 *   NIR_DISCOVERY_REQUEST    DR_bx client, DR_cx type << 8 | slots, DR_dx address
 *   NIR_DISCOVERY_RESPONSE   DR_bx client, DR_dsSi 23 bytes DiscoveryInfo
 *   NIR_UNITDATA_REQUEST, NIR_DATA_REQUEST
 *			      DR_bx client, DR_cx size, DR_dsSi the bytes (copied),
 *			      DR_si seqInfo (socket) or IrlapDataRequestType
 *			      (the HugeLMem buffer and data offset of the asm
 *			      are a plain buffer here); error: TRUE, DR_di IrlapError
 *   NIR_CONNECT_REQUEST      DR_ax IrlapConnectionFlags, DR_bx client, DR_dsSi IrlapQos
 *   NIR_CONNECT_RESPONSE     DR_bx client, DR_dsSi IrlapQos
 *   NIR_SNIFF_REQUEST, NIR_STATUS_REQUEST, NIR_RESET_REQUEST,
 *   NIR_RESET_RESPONSE, NIR_DISCONNECT_REQUEST, NIR_ABORT_SNIFF,
 *   NIR_FLUSH_DATA_REQUESTS  DR_bx client
 *   NIR_SET_SNIFF_VARIABLES  DR_bx client, DR_ax sleep ticks
 *   NIR_PRIMARY_REQUEST      DR_bx client
 *   NIR_PRIMARY_RESPONSE     DR_bx client, DR_cx PrimaryXchgFlag
 *
 * The indications arrive in the client's function on the driver thread of the
 * station: callback(ctx, client, ind) (IrlapIndication of irlapInt.h; the
 * data of it is valid during the call).
 */
#ifndef IRLAPNATIVE_H
#define IRLAPNATIVE_H

#include "irlapClient.h"

/* IrlapError */
#define IE_DATA_FRAME_TOO_SMALL		0
#define IE_DATA_FRAME_TOO_BIG		2
#define IE_MEM_ALLOC_ERROR		4
#define IE_OUT_OF_SEQUENCE_FRAME	6
#define IE_SHORT_OF_RESOURCE		8
#define IE_CANNOT_ALLOCATE_CLIENT	10
#define IE_INITIALIZATION_ERROR		12

#define CS_IMPENDING_DISCONNECTION	0x8000
#define CS_UNACKED_DATA			0x4000

typedef void IrlapClientCallback(void *ctx, word client,
				 const IrlapIndication *ind);


extern IrlapStation *IrlapNativeStation(word handle);
extern void IrlapNativeLock(word handle);
extern void IrlapNativeUnlock(word handle);
extern Boolean IrlapNativeStrategy(word function, DriverRegs *r);
extern Boolean IrlapSocketStrategy(word function, DriverRegs *r);


extern word IrlapIniPort(word port);
extern void IrlapIniAddress(IrlapStation *st);
extern void IrlapIniParams(void *ctx, IrlapConnectionParams *p);

#endif
