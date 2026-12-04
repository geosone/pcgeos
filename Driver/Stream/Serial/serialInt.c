/*
 * serialInt.c -- the serial driver's notification routines and the
 * routines around its interrupt code (serialInt.asm): what the stream
 * driver calls when data go into the output stream (SerialNotify), the
 * transmitter turned on, passive and modem notifiers, suspend and
 * unsuspend.  The interrupt code itself is serialHighSpeed.c.
 *
 * The UART's registers: dos32 writes them through ghal_io; the other
 * hosts have the host port (ghal_serial) in their place: the interrupt
 * enable register is kept in SPD_ien, and turning the transmitter (or
 * the data interrupt with data waiting) on asks GHAL for an interrupt
 * (ghal_serial_kick), as a UART gives one at once.
 */
#include "serial.h"

/* ------------------------------------------------- the UART's registers */

/* the interrupt-enable register from SPD_ien */
void SerialWriteIEN(SerialPortData *spd)
{
    if (spd->SPD_flags & SPF_PORT_GONE)
	return;
#ifdef GEOS_HOST_DOS32
    /* twice: a read of the IID register may have reset the first */
    SerialOut(spd, SP_ien, spd->SPD_ien);
    SerialOut(spd, SP_ien, spd->SPD_ien);
#else
    if (spd->SPD_host && spd->SPD_host->SH_port && spd->SPD_hostIrq &&
	((spd->SPD_ien & SIEN_TRANSMIT) ||
	 ((spd->SPD_ien & SIEN_DATA_AVAIL) &&
	  ghal_serial_rx_avail(spd->SPD_host->SH_port))))
	ghal_serial_kick(spd->SPD_host->SH_port);
#endif
}

/* the modem-control register (and SPS_modem) */
void SerialWriteModemCtrl(SerialPortData *spd, byte modem)
{
    spd->SPD_curState.SPS_modem = modem;
    if (spd->SPD_flags & SPF_PORT_GONE)
	return;
#ifdef GEOS_HOST_DOS32
    SerialOut(spd, SP_modemCtrl, modem);
#else
    if (spd->SPD_host && spd->SPD_host->SH_port)
	ghal_serial_set_modem(spd->SPD_host->SH_port,
			      ((modem & SMC_DTR) ? GHAL_SERIAL_DTR : 0) |
			      ((modem & SMC_RTS) ? GHAL_SERIAL_RTS : 0));
#endif
}

#ifndef GEOS_HOST_DOS32
static ghal_serial *HostPort(SerialPortData *spd)
{
    return spd->SPD_host ? spd->SPD_host->SH_port : NULL;
}

/* the line status of the host port: data there, room for more, all
 * given to the host */
byte SerialInStatus(SerialPortData *spd)
{
    ghal_serial *p = HostPort(spd);
    byte s = 0;

    if (!p)
	return SS_THRE | SS_TSRE;
    if (ghal_serial_rx_avail(p))
	s |= SS_DATA_AVAIL;
    if (ghal_serial_tx_room(p))
	s |= SS_THRE;
    if (!ghal_serial_tx_pending(p))
	s |= SS_TSRE;
    return s;
}

byte SerialInData(SerialPortData *spd)
{
    byte b = 0;

    (void) ghal_serial_read(HostPort(spd), &b, 1);
    return b;
}

void SerialOutData(SerialPortData *spd, byte b)
{
    (void) ghal_serial_write(HostPort(spd), &b, 1);
}

/* the modem status register: the inputs and what changed since the
 * last read (RING: only when it ended, as the UART's TERI) */
byte SerialInModemStatus(SerialPortData *spd)
{
    byte now = (byte) (ghal_serial_get_modem(HostPort(spd)) &
		       (SMS_DCD | SMS_RING | SMS_DSR | SMS_CTS));
    byte was = spd->SPD_hostLines, changed;

    changed = (byte) (((now ^ was) >> 4) &
		      (SMS_DCD_CHANGED | SMS_DSR_CHANGED | SMS_CTS_CHANGED));
    if ((was & SMS_RING) && !(now & SMS_RING))
	changed |= SMS_RING_CHANGED;
    spd->SPD_hostLines = now;
    return (byte) (now | changed);
}
#endif

/* ------------------------------------------------------------ notifiers */

/*
 * SerialNotify: the output stream's reader data notifier (threshold 0):
 * data came (count) -- the transmitter goes on, unless output is
 * stopped (then the notifier is acknowledged, for the next time)
 */
void _pascal SerialNotify(word data, word count, word side)
{
    SerialPortData *spd = SerialGetPortData(data);

    (void) side;
    if (!spd || !spd->SPD_outStream)
	return;
    if (!count || (spd->SPD_mode & (SF_SOFTSTOP | SF_HARDSTOP))) {
	StreamDataOf(spd->SPD_outStream)->SD_reader.SSD_data.SN_ack = 0;
	return;
    }
    SerialEnableTransmit(spd);
}

/* SerialEnableTransmit: the transmitter interrupt on */
void SerialEnableTransmit(SerialPortData *spd)
{
    ghal_crit_enter();
    spd->SPD_ien |= SIEN_TRANSMIT;
    if (!(spd->SPD_flags & SPF_PORT_GONE)) {
	/* (the power driver: before the interrupt is on) */
	if (!ghal_irq_active())
	    SerialBufferPowerChange(spd);
	SerialWriteIEN(spd);
    }
    ghal_crit_leave();
}

/* SerialPassiveNotify: the passive port's owner told (status:
 * SerialPassiveNotificationStatus) */
void SerialPassiveNotify(SerialPortData *spd, word status)
{
    if (!spd->SPD_inStream)
	return;
    StreamNotify(StreamDataOf(spd->SPD_inStream), &spd->SPD_passiveEvent,
		 STREAM_NOACK, status, spd->SPD_portNum);
}

/*
 * SerialRestart: the remote may send again, the input stream having
 * drained (as ResumeIncomingData; SerialUnsuspend uses it)
 */
void SerialRestart(SerialPortData *spd)
{
    StreamData *sd;

    if (!spd->SPD_inStream)
	return;
    sd = StreamDataOf(spd->SPD_inStream);
    sd->SD_writer.SSD_data.SN_type = SNM_NONE;
    sd->SD_writer.SSD_data.SN_ack = 0;
    if (spd->SPD_mode & SF_HARDWARE)
	SerialWriteModemCtrl(spd, (byte) (spd->SPD_curState.SPS_modem |
					  spd->SPD_stopCtrl));
    if (spd->SPD_mode & SF_SOFTWARE) {
	ghal_crit_enter();
	spd->SPD_mode |= SF_XON;
	ghal_crit_leave();
	SerialEnableTransmit(spd);
    }
}

/*
 * SerialNotifyModemNotifierChanged: a new modem notifier gets the state
 * at once (all the lines marked changed, so it looks at them)
 */
void SerialNotifyModemNotifierChanged(SerialPortData *spd)
{
    StreamToken s = spd->SPD_inStream ? spd->SPD_inStream :
	spd->SPD_outStream;
    word status = (word) (spd->SPD_modemStatus | SMS_DTR_CHANGED |
			  SMS_RTS_CHANGED | SMS_DSR_CHANGED |
			  SMS_CTS_CHANGED);

    if (!s)
	return;
    StreamNotify(StreamDataOf(s), &spd->SPD_modemEvent, STREAM_NOACK,
		 status, 0);
}

/* ---------------------------------------------------- suspend, unsuspend */

/* SerialSuspendLoop: the remote of each open port stopped (an XOFF out,
 * or the stop signals dropped), then its interrupts off */
static void SerialSuspendLoop(SerialPortData *ports)
{
    word i;

    for (i = 0; i < SERIAL_NUM_PORTS; i++) {
	SerialPortData *spd = &ports[i];
	word wait = 60;

	if (!spd->SPD_base || !SerialIsOpen(spd) ||
	    (spd->SPD_passive & SPS_PREEMPTED) || !spd->SPD_inStream)
	    continue;
	ghal_crit_enter();
	StopIncomingData(spd);
	ghal_crit_leave();
	if (spd->SPD_mode & SF_SOFTWARE) {
	    /* until the XOFF went out (a second at most) */
	    SerialWriteIEN(spd);
	    while ((spd->SPD_mode & SF_XOFF) && wait--)
		TimerSleep(1);
	}
	ghal_crit_enter();
	spd->SPD_ien = 0;
#ifdef GEOS_HOST_DOS32
	SerialOut(spd, SP_ien, 0);
#endif
	ghal_crit_leave();
    }
}

/* DR_SUSPEND: all open ports quiet */
Boolean SerialSuspend(void)
{
    SerialSuspendLoop(com);
    SerialSuspendLoop(comPassive);
    return FALSE;
}

/* SerialUnsuspendLoop: each open port as it was, the remote restarted
 * if the input stream has room */
static void SerialUnsuspendLoop(SerialPortData *ports)
{
    word i;

    for (i = 0; i < SERIAL_NUM_PORTS; i++) {
	SerialPortData *spd = &ports[i];

	if (!spd->SPD_base || !SerialIsOpen(spd) ||
	    (spd->SPD_passive & SPS_PREEMPTED) || !spd->SPD_inStream)
	    continue;
	/* the curState has the interrupts as they were; SerialReestablish-
	 * State turns the transmitter on as well */
	SerialReestablishState(spd);
	if (StreamDataOf(spd->SPD_inStream)->SD_reader.SSD_sem.Sem_value <=
	    (sword) spd->SPD_highWater)
	    SerialRestart(spd);
	ghal_crit_enter();
	SerialWriteIEN(spd);
	ghal_crit_leave();
    }
}

/* DR_UNSUSPEND */
void SerialUnsuspend(void)
{
    SerialUnsuspendLoop(com);
    SerialUnsuspendLoop(comPassive);
}
