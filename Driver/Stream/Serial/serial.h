/*
 * serial.h -- the serial driver's own definitions (the C form of
 * serial.def and Include/Internal/serialIO.def), for serialMain.c,
 * serialInit.c, serialInt.c and serialHighSpeed.c.
 *
 * Port32 (Port32/ABI.md section 13aw, Port32/GHAL-Concept.md section 5):
 *   - dos32 programs the 8250/16550 UARTs itself as the asm did, through
 *     ghal_io, and takes their interrupts as GHAL_IRQ_HW lines;
 *   - the other hosts have no UARTs: a port is a device of the host
 *     ([serial] device1 ... device8 of the ini file), reached through
 *     ghal_serial; its events come in as GHAL_IRQ_SERIAL, in place of
 *     the UART's interrupt.  The flow control, the streams, the
 *     notifications and the passive ports are the same code on every
 *     host; only the few routines that touch a UART register differ
 *     (SerialIn*, SerialOut* below, and the PC routines of the .c
 *     files);
 *   - a port's data are C structures: SPD_inStream and SPD_outStream
 *     are the stream tokens (strDrInt.h), the notifiers C routines; the
 *     open semaphore is the kernel's (KSem);
 *   - the interrupt statistics, the interrupt log, the old interrupt
 *     handler (not NEW_ISR), the Zoomer and the funky infrared dongles
 *     of the asm are not here.
 */
#ifndef SERIAL_H
#define SERIAL_H

#include <geos.h>
#include <driver.h>
#include <geosdriver.h>
#include <geode.h>
#include <heap.h>
#include <timer.h>
#include <initfile.h>
#include <medium.h>
#include <system.h>
#include <ghal.h>
#include <string.h>
#include <streamC.h>
#include <serialDr.h>
#include <Internal/semInt.h>
#include <Internal/strDrInt.h>
#include <Internal/serialDrFn.h>

#define SERIAL_NUM_PORTS	8

/* ------------------------------------------------------------ the UART */

/* SerialPorts: the registers, from the base */
#define SP_data		0	/* SP_divLow with SF_DLAB */
#define SP_ien		1	/* SP_divHigh with SF_DLAB */
#define SP_iid		2	/* SerialFIFOControl when written */
#define SP_lineCtrl	3
#define SP_modemCtrl	4
#define SP_status	5
#define SP_modemStatus	6
#define SP_divLow	0
#define SP_divHigh	1

/* SerialStatus (the line-status register) */
#define SS_FIFO		0x80
#define SS_TSRE		0x40	/* the transmitter is really empty */
#define SS_THRE		0x20	/* it takes another byte */
#define SS_BREAK	0x10
#define SS_FRAME_ERR	0x08
#define SS_PARITY_ERR	0x04
#define SS_OVERRUN	0x02
#define SS_DATA_AVAIL	0x01

/* SerialError (serialDr.def): the error bits of SerialStatus */
#define SERIAL_ERROR	(SS_BREAK | SS_FRAME_ERR | SS_PARITY_ERR | SS_OVERRUN)

/* SerialIEN */
#define SIEN_MODEM	0x08
#define SIEN_LINE_ERR	0x04
#define SIEN_TRANSMIT	0x02
#define SIEN_DATA_AVAIL	0x01

/* SerialIID; SIID_TYPE is SerialInts << 1 */
#define SIID_FIFO_MODE	0xc0
#define SIID_TCLIP	0x08
#define SIID_TYPE	0x06
#define SIID_IRQ	0x01	/* 0 if an interrupt is pending */
#define SIID_ALWAYS_0	0x30	/* the bits that are 0 on a UART */
#define SI_MODEM_STATUS	0
#define SI_TRANSMIT	1
#define SI_DATA_AVAIL	2
#define SI_LINE_ERR	3

/* SerialFIFOControl */
#define SFC_SIZE_14	0xc0	/* SFS_FOURTEEN_BYTES << offset SFC_SIZE */
#define SFC_XMIT_RESET	0x04
#define SFC_RECV_RESET	0x02
#define SFC_ENABLE	0x01
#define SERIAL_FIFO_ON	(SFC_ENABLE | SFC_XMIT_RESET | SFC_RECV_RESET | \
			 SFC_SIZE_14)
#define FIFO_SIZE		16	/* bytes the FIFO holds */
#define FIFO_RECV_THRESHOLD	14

/* SerialFlow (SPD_mode) */
#define SF_INPUT	0x80	/* may stop the remote */
#define SF_OUTPUT	0x40	/* obeys the remote */
#define SF_XON		0x20	/* send XON next */
#define SF_XOFF		0x10	/* send XOFF next */
#define SF_SOFTSTOP	0x08	/* output stopped by XOFF */
#define SF_HARDSTOP	0x04	/* output stopped by a signal */
#define SF_SOFTWARE	0x02
#define SF_HARDWARE	0x01

#define XOFF_CHAR	0x13
#define XON_CHAR	0x11

#define MODEM_STATUS_CHANGE_MASK	(SMS_DCD_CHANGED | SMS_RING_CHANGED | \
					 SMS_DSR_CHANGED | SMS_CTS_CHANGED)

/* the PC's standard ports */
#define COM1_BASE	0x3f8
#define COM2_BASE	0x2f8
#define COM3_BASE	0x3e8
#define COM4_BASE	0x2e8
#define SDI_ASYNC	4	/* IRQ of COM1, COM3 */
#define SDI_ASYNC_ALT	3	/* IRQ of COM2, COM4 */
#define BIOS_SERIAL_PORTS	0	/* 0040:0000 */

/* ----------------------------------------------------- the port's data */

/* SerialNotificationsNeeded (the low byte: SNN_STATUS, unused) */
#define SNN_INPUT_FULL	0x4000	/* a byte came, the stream was full */
#define SNN_EMPTY	0x2000	/* the output stream ran empty */
#define SNN_ERROR	0x1000
#define SNN_RECEIVE	0x0800
#define SNN_TRANSMIT	0x0400
#define SNN_MODEM	0x0200
#define SNN_DESTROY	0x0100

/* SerialPortFlags */
#define SPF_FIFO	0x02	/* the port has a FIFO, and it is on */
#define SPF_PORT_GONE	0x01	/* its PCMCIA card is out */

typedef struct {
    word	SPS_baud;	/* SerialBaud (the divisor) */
    byte	SPS_format;	/* SerialFormat */
    byte	SPS_modem;	/* SerialModem */
    byte	SPS_ien;	/* SerialIEN */
} SerialPortState;

typedef struct _SerialPortData SerialPortData;
typedef struct _SerialVectorData SerialVectorData;

/* an interrupt handler of a port (the asm's handler tables): status is
 * the line status read before */
typedef void SerialHandler(SerialPortData *spd, byte status);

#ifndef GEOS_HOST_DOS32
/* a host port, shared by the active and the passive open of a port */
typedef struct {
    char		SH_path[128];	/* [serial] deviceN */
    ghal_serial		*SH_port;	/* while open */
    word		SH_users;
} SerialHostPort;
#endif

struct _SerialPortData {
    word		SPD_base;	/* 0: no port (not dos32: the port
					 * number + 1 if it has a device) */
    StreamToken		SPD_inStream;	/* incoming data */
    StreamToken		SPD_outStream;	/* outgoing data */
    Semaphore		SPD_openSem;	/* who wants to open the port */
    SerialPortData	*SPD_otherPortData; /* active <-> passive */
    byte		SPD_passive;	/* SerialPassiveStatus */
    word		SPD_portNum;	/* SerialPortNum (with
					 * SERIAL_PASSIVE) */
    sword		SPD_socket;	/* PCMCIA socket, -1 */
    MediumType		SPD_medium[SERIAL_MAX_MEDIA];
    /* flow control */
    word		SPD_highWater;	/* input: XOFF from here */
    word		SPD_lowWater;	/* XON once drained to here */
    byte		SPD_mode;	/* SerialFlow */
    byte		SPD_stopCtrl;	/* SerialModem to drop */
    byte		SPD_stopSignal;	/* SerialModemStatus to obey */
    /* interrupts */
    byte		SPD_irq;	/* -1: none */
    SerialVectorData	*SPD_vector;
    SerialPortData	*SPD_next;	/* next on the vector */
    StreamNotifier	SPD_modemEvent;
    StreamNotifier	SPD_passiveEvent;
    word		SPD_notifications; /* SNN_* (interrupt code) */
    byte		SPD_modemStatus;   /* for the modem notifier */
    byte		SPD_error;	   /* SerialError to post */
    byte		SPD_flags;	   /* SerialPortFlags */
    byte		SPD_byteMask;	   /* 0x7f cooked, 0xff */
    SerialPortState	SPD_curState;	/* as set now */
    SerialPortState	SPD_initState;	/* as found at the open */
    byte		SPD_refCount;	/* open + calls in progress */
    SerialHandler *const *SPD_handlers;	/* QuickHandlerTbl or
					 * FcHandlerTbl */
#ifndef GEOS_HOST_DOS32
    SerialHostPort	*SPD_host;
    ghal_irq_source	*SPD_hostIrq;	/* GHAL_IRQ_SERIAL, while open */
    byte		SPD_hostLines;	/* SerialModemStatus last read */
#endif
};

#define SPD_ien	SPD_curState.SPS_ien

/* an interrupt level and the ports on it */
struct _SerialVectorData {
    SerialPortData	*SVD_port;	/* first port on it */
    byte		SVD_irq;
    ghal_irq_source	*SVD_source;	/* the GHAL_IRQ_HW handler */
    void		(*SVD_handler)(void *vector);
};

/* the port is open (IsPortOpen) */
#define SerialIsOpen(spd)	((spd)->SPD_openSem.Sem_value <= 0)

/* ------------------------------------------------------- serialMain.c */

extern SerialPortData com[SERIAL_NUM_PORTS];
extern SerialPortData comPassive[SERIAL_NUM_PORTS];
extern word numPorts;
extern word deviceMap;		/* SerialDeviceMap */
extern SerialVectorData primaryVec, alternateVec, weird1Vec, weird2Vec;
#ifndef GEOS_HOST_DOS32
extern SerialHostPort serialHost[SERIAL_NUM_PORTS];
#endif

extern SerialPortData *SerialGetPortData(word unit);
extern Boolean SerialInitVector(SerialVectorData *vd, SerialPortData *spd);
extern void SerialResetVector(SerialVectorData *vd, SerialPortData *spd);
extern void SerialResetPort(SerialPortData *spd);
extern void SerialBufferPowerChange(SerialPortData *spd);
extern void SerialReestablishState(SerialPortData *spd);
extern Boolean SerialSetMedium(word unit, const MediumType *media,
			       word count, word *err);

/* ------------------------------------------------------- serialInit.c */

extern Boolean SerialInit(void);
extern void SerialExit(void);
extern Boolean SerialDrDefinePort(DriverRegs *r);
extern Boolean SerialCheckPort(SerialPortData *spd, word unit);
extern Boolean SerialCheckExists(word base);

/* -------------------------------------------------------- serialInt.c */

extern StreamGeneralNotifyRoutine SerialNotify;
extern StreamGeneralNotifyRoutine ResumeIncomingData;
extern void SerialEnableTransmit(SerialPortData *spd);
extern void SerialPassiveNotify(SerialPortData *spd, word status);
extern void SerialRestart(SerialPortData *spd);
extern void SerialNotifyModemNotifierChanged(SerialPortData *spd);
extern Boolean SerialSuspend(void);
extern void SerialUnsuspend(void);
extern void SerialWriteIEN(SerialPortData *spd);
extern void SerialWriteModemCtrl(SerialPortData *spd, byte modem);

/* --------------------------------------------------- serialHighSpeed.c */

extern SerialHandler *const QuickHandlerTbl[4];
extern SerialHandler *const FcHandlerTbl[4];
extern void MiniSerialInt(void *vector);
extern void StopIncomingData(SerialPortData *spd);
extern void NotifyClients(SerialPortData *spd);
#ifndef GEOS_HOST_DOS32
extern void SerialHostInt(void *port);
#endif

/* --------------------------------------------- the UART or the host port */

#ifdef GEOS_HOST_DOS32
#define SerialIn(spd, reg)	ghal_io_in8((word) ((spd)->SPD_base + (reg)))
#define SerialOut(spd, reg, v)	ghal_io_out8((word) ((spd)->SPD_base + (reg)), \
				     (byte) (v))
#define SerialInStatus(spd)	SerialIn(spd, SP_status)
#define SerialInData(spd)	SerialIn(spd, SP_data)
#define SerialOutData(spd, b)	SerialOut(spd, SP_data, b)
#define SerialInModemStatus(spd) SerialIn(spd, SP_modemStatus)
#else
/* SS_DATA_AVAIL, SS_THRE, SS_TSRE of the host port's rings */
extern byte SerialInStatus(SerialPortData *spd);
extern byte SerialInData(SerialPortData *spd);
extern void SerialOutData(SerialPortData *spd, byte b);
/* SerialModemStatus with the changes since the last call */
extern byte SerialInModemStatus(SerialPortData *spd);
#endif

#endif /* SERIAL_H */
