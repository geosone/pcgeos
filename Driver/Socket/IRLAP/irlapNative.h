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
