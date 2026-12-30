/*
 * ircommInt.h -- the IrCOMM driver (ircomm.geo) in C: what the files
 * share (ircomm.def, ircommIrcomm.def, ircommConstant.def,
 * portemulatorConstant.def, ircommGlobal.def and portemulatorGlobal.def
 * of the asm).  Port32/ABI.md 13ii.
 *
 * The driver is a serial driver for one port: the "port" is a TinyTP
 * connection over IrLMP/IrLAP to a device with an IrCOMM service (3-wire
 * or 9-wire cooked), the streams are the Stream driver's.  The asm
 * keeps the port in dgroup (irPort) and passes the offset of it as the
 * unit number; here the functions take the pointer.
 */
#ifndef IRCOMMINT_H
#define IRCOMMINT_H

#include <geos.h>
#include <driver.h>
#include <geosdriver.h>
#include <heap.h>
#include <lmem.h>
#include <chunkarr.h>
#include <initfile.h>
#include <sem.h>
#include <timer.h>
#include <thread.h>
#include <geode.h>
#include <string.h>
#include <streamC.h>
#include <serialDr.h>
#include <Internal/streamDr.h>
#include <Internal/serialDrFn.h>
#include <Internal/strDrInt.h>
#include "netutils32.h"
#include "irlmp.h"

/* --- ircommConstant.def, portemulatorConstant.def --- */

#define CONTROL_LENGTH_SIZE		1
#define INPUT_STREAM_SIZE		4096
#define OUTPUT_FLUSH_TIME		2	/* ticks */
#define NUM_DISCOVERY_RETRIES		5
#define NUM_IAS_QUERY_RETRIES		5
#define ENCODED_FORMAT_PARAMS_SIZE	12

/* IrCommIasParameters (the octet sequence of the IAS "Parameters") */
#define ICIP_SERVICE_TYPE		0x00
#define ICIP_PORT_TYPE			0x01
#define ICIP_FIXED_PORT_NAME		0x02

/* IrCommFsmState */
typedef enum {
    ICFS_IDLE,
    ICFS_WAITI,			/* waiting for the connect confirmation */
    ICFS_WAITR,			/* waiting for the response (server) */
    ICFS_CONN
} IrCommFsmState;

/* IrCommReceiveFlag, IrCommSendFlag */
#define ICRF_BUSY		0x01
#define ICSF_TIMER		0x02	/* the flush timer is running */
#define ICSF_CONTROL		0x01	/* control data in the stream */

/* IrCommServiceType */
#define ICST_CENTRONICS		0x08
#define ICST_9_WIRE		0x04
#define ICST_3_WIRE		0x02
#define ICST_3_WIRE_RAW		0x01

/* IrCommPortType */
#define ICPT_PARALLEL		0x02
#define ICPT_SERIAL		0x01

/* IrCommDataFormat */
#define ICDF_PARITY		0x30	/* 00 odd, 01 even, 10 mark, 11 space */
#define ICDF_PARITY_EN		0x08
#define ICDF_STOP_BITS		0x04
#define ICDF_CHAR_LEN		0x03

/* IrCommFlowControl */
#define ICFC_ENQ_ACK_OUTPUT	0x80
#define ICFC_ENQ_ACK_INPUT	0x40
#define ICFC_DSR_DTR_OUTPUT	0x20
#define ICFC_DSR_DTR_INPUT	0x10
#define ICFC_RTS_CTS_OUTPUT	0x08
#define ICFC_RTS_CTS_INPUT	0x04
#define ICFC_XON_XOFF_OUTPUT	0x02
#define ICFC_XON_XOFF_INPUT	0x01

/* IrCommBreak (the record is 7 bits wide: right aligned) */
#define ICB_SET			0x02
#define ICB_CLEAR		0x01

/* IrCommDTESetting */
#define ICDTE_RTS_STATE		0x08
#define ICDTE_DTR_STATE		0x04
#define ICDTE_RTS_DELTA		0x02
#define ICDTE_DTR_DELTA		0x01

/* IrCommDCESetting */
#define ICDCE_CD_STATE		0x80
#define ICDCE_RI_STATE		0x40
#define ICDCE_DSR_STATE		0x20
#define ICDCE_CTS_STATE		0x10
#define ICDCE_CD_DELTA		0x08
#define ICDCE_RI_DELTA		0x04
#define ICDCE_DSR_DELTA		0x02
#define ICDCE_CTS_DELTA		0x01

/* IrCommControlParameters (PI of the control parameters) */
#define ICCP_SERVICE_TYPE	0x00
#define ICCP_DATA_RATE		0x10
#define ICCP_DATA_FORMAT	0x11
#define ICCP_FLOW_CONTROL	0x12
#define ICCP_XON_XOFF		0x13
#define ICCP_ENQ_ACK		0x14
#define ICCP_LINE_STATUS	0x15
#define ICCP_BREAK		0x16
#define ICCP_DTE		0x20
#define ICCP_DCE		0x21
#define ICCP_POLL		0x22

/* SerialFlow (the flow control state of the port; serial.def) */
#define IF_INPUT		0x80	/* may stop the remote */
#define IF_OUTPUT		0x40	/* obeys the remote */
#define IF_XON			0x20
#define IF_XOFF			0x10
#define IF_SOFTSTOP		0x08
#define IF_HARDSTOP		0x04
#define IF_SOFTWARE		0x02
#define IF_HARDWARE		0x01

#define NO_ADDR			0xffffffffUL
#define NO_LSAP			0xff

typedef struct {
    word	SPS_baud;	/* SerialBaud (the divisor) */
    byte	SPS_format;	/* SerialFormat */
    byte	SPS_modem;	/* SerialModem */
    byte	SPS_ien;
} SerialPortState;

/* IrSerialPortData (ircommIrcomm.def) */
typedef struct {
    byte	ISPD_passive;		/* SerialPassiveStatus */
    StreamToken	ISPD_inStream;		/* 0: none */
    StreamToken	ISPD_outStream;
    word	ISPD_inStreamSize;
    word	ISPD_outStreamSize;
    word	ISPD_highWater;
    word	ISPD_lowWater;
    byte	ISPD_mode;		/* SerialMode */
    byte	ISPD_flow;		/* IF_ */
    byte	ISPD_stopCtrl;		/* SerialModem: signal to drop */
    byte	ISPD_stopSignal;	/* SerialModemStatus watched */
    StreamNotifier ISPD_dataEvent;
    StreamNotifier ISPD_errorEvent;
    StreamNotifier ISPD_modemEvent;
    StreamNotifier ISPD_passiveEvent;
    byte	ISPD_modemStatus;
    word	ISPD_error;
    SerialPortState ISPD_curState;
    byte	ISPD_clientRole;	/* SerialRole */
    byte	ISPD_peerRole;
    GeodeHandle	ISPD_procHandle;
    byte	ISPD_serviceType;	/* ICST_ */
    IrCommFsmState ISPD_state;
    ClientHandle ISPD_client;		/* TinyTP client, 0: none */
    word	ISPD_packetDataSize;	/* negotiated out packet size */
    word	ISPD_packetDataSizeIn;
    byte	ISPD_receive;
    byte	ISPD_send;		/* ICSF_ */
    byte	ISPD_dteSetting;
    byte	ISPD_dceSetting;
    word	ISPD_irlapStatus;	/* ISIT_ */
    word	ISPD_bytesDealtWith;
} IrSerialPortData;

/* --- the globals of the driver (the asm's idata) --- */

extern IrSerialPortData irPort;
extern HugeLMemHandle vmFile;		/* the packets are made in it */
extern dword openAddr;			/* the device to talk to */
extern byte ircommLSAP;			/* its IrCOMM LSAP */
extern SemaphoreHandle discoverySem, outputSem, creditSem, streamSemaphore;
extern SemaphoreHandle connectionSem, statusSem;
extern byte iasIgnore;
extern word flushTime;			/* ticks */
extern word connStatus;			/* ConnectionStatus from IrLAP */

/* --- ircommMain.c (IrCommAPICode) --- */

extern void IrCommMainInit(void);
extern void IrCommMainExit(void);
extern IrlmpError IrCommConnectRequest(IrSerialPortData *p, ClientHandle ias,
				       IrlmpConnectArgs *ca);
extern IrlmpError IrCommDataRequest(IrSerialPortData *p, optr data,
				    word size);
extern IrlmpError IrCommDisconnectRequest(IrSerialPortData *p);
extern Boolean IrCommStatusRequest(IrSerialPortData *p);
extern void IrCommAdvanceTTPCredit(IrSerialPortData *p, word credits);

/* --- ircommCallback.c --- */

extern void _pascal IrCommTTPCallback(ClientHandle client,
				      IrlmpIndicationOrConfirmation type,
				      word extra, IrlmpCallbackData data,
				      word status);
extern word IrCommGetBaudRate(dword rate);
extern dword IrCommGetDataRate(word baud);

/* --- ircommUtils.c --- */

/* the port: the passive flag as asked for in the unit number */
extern IrSerialPortData *UtilsGetPortData(word unit);
extern word IrCommInitThread(void);
extern void IrCommStopThread(void);
extern void IrCommThreadDisconnect(void);
extern void IrCommThreadArm(void);
extern void IrCommUtilsExit(void);

/* --- portemulatorOpen.c --- */

extern Boolean PortEmulatorEstablishConnection(IrSerialPortData *p);
extern Boolean PortEmulatorStreamSetup(IrSerialPortData *p, word *credits);
extern void PortEmulatorSendLineSettings(IrSerialPortData *p);
extern void PortEmulatorSendInitialLineSettings(IrSerialPortData *p);
extern Boolean IrAddToIas(IrSerialPortData *p, byte lsap);
extern void ReadIniOutputFlushTime(void);

/* --- portemulatorMain.c: the strategy --- */

extern Boolean IrCommStrategy(word function, DriverRegs *r);
extern void HandleCreditCounterRead(IrSerialPortData *p, word bytes);

/* --- portemulatorTransmit.c --- */

extern void PortEmulatorFlushData(IrSerialPortData *p);
extern void PortEmulatorWriteControlData(IrSerialPortData *p,
					 const byte *data);
extern void PortEmulatorSendFlowControl(IrSerialPortData *p, byte flow,
					byte ctrl, byte signal);
extern void PortEmulatorSendDataNow(void);
extern void SetOutputThreshold(IrSerialPortData *p, word count);

/* the notifier of the output stream: the unit is the data */
extern void _pascal PortEmulatorNotify(word unit, word count, word side);

/* --- portemulatorClose.c --- */

extern void PortEmulatorDisconnect(IrSerialPortData *p);
extern void PortEmulatorDestroyStreams(IrSerialPortData *p, sword how);
extern void PortEmulatorClearNotifiers(IrSerialPortData *p);
extern void PortEmulatorCleanup(IrSerialPortData *p);
extern void IrCommThreadDisconnectWork(void);

#endif /* IRCOMMINT_H */
