/*
 * tcpipProc.c -- after tcpip.goc: what the driver's thread does with its
 * messages (the methods of TcpipProcessClass) and the configuration of the
 * protocols from the ini file ([tcpip] maxTTL ...).
 *
 * Port32: the thread has no process class, the messages are the numbers of
 * TcpipMessage (tcpipInt.h) with the arguments of the asm's messages (cx, dx
 * and the buffer).  The DHCP messages do nothing yet.
 */
#include "tcpipInt.h"

#define TCB_ISS(tcb) \
    ((((dword) (unsigned long) (tcb)) ^ (word) TimerGetCount()) & 0x7fffffff)

/* MSG_TCPIP_OPEN_CONNECTION: SYN_SENT, the keep alive timer, the send
 * sequence numbers, then TcpOutput sends the SYN */
static void
OpenConnection(word connection)
{
    optr tp = TSocketToTCB(connection);
    struct tcpcb *tcb;

    if (!tp)
	return;
    TcpipLock(OptrToHandle(tp));
    tcb = (struct tcpcb *) LMemDeref(tp);
    LOG_STATE(TCPS_SYN_SENT);
    tcb->t_state = TCPS_SYN_SENT;
    tcb->iss = TCB_ISS(tcb);
    tcp_sendseqinit(tcb);
    tcb->t_timer[TCPT_KEEP] = TCPTV_KEEP_INIT;
    TcpipUnlock(OptrToHandle(tp));
    (void) TcpOutput(tp, connection);
    LOG_STAT(tcpstat.tcps_connattempt++;)
}

/* MSG_TCPIP_CLOSE_CONNECTION: no SYN yet: the waiter is woken; else the
 * FIN goes out as the state says */
static void
CloseConnection(word connection)
{
    optr tp = TSocketToTCB(connection);
    struct tcpcb *tcb;

    if (!tp)
	return;
    TcpipLock(OptrToHandle(tp));
    tcb = (struct tcpcb *) LMemDeref(tp);
    switch (tcb->t_state) {
    case TCPS_CLOSED:
    case TCPS_LISTEN:
    case TCPS_SYN_SENT:
	LOG_STATE(TCPS_CLOSED);
	tcb->t_state = TCPS_CLOSED;
	TcpipUnlock(OptrToHandle(tp));
	TSocketIsDisconnected(connection, 0, SCT_FULL, TRUE);
	return;
    case TCPS_SYN_RECEIVED:
    case TCPS_ESTABLISHED:
	LOG_STATE(TCPS_FIN_WAIT_1);
	tcb->t_state = TCPS_FIN_WAIT_1;
	break;
    case TCPS_CLOSE_WAIT:
	LOG_STATE(TCPS_LAST_ACK);
	tcb->t_state = TCPS_LAST_ACK;
	break;
    }
    TcpipUnlock(OptrToHandle(tp));
    (void) TcpOutput(tp, connection);
}

/* MSG_TCPIP_RESET_CONNECTION: the connection is dropped with the error */
static void
ResetConnection(word connection, word error)
{
    optr tp = TSocketToTCB(connection);
    struct tcpcb *tcb;

    if (!tp)
	return;
    TcpipLock(OptrToHandle(tp));
    tcb = (struct tcpcb *) LMemDeref(tp);
    if (tcb->t_state == TCPS_LISTEN) {
	LOG_STATE(TCPS_SYN_RECEIVED);
	tcb->t_state = TCPS_SYN_RECEIVED;
    }
    TcpipUnlock(OptrToHandle(tp));
    TcpDrop(connection, tp, error);
}

/* MSG_TCPIP_ACCEPT_CONNECTION: the peer's request is answered (SYN_RECEIVED:
 * TcpOutput sends the SYN and the ACK) */
static void
AcceptConnection(word connection)
{
    optr tp = TSocketToTCB(connection);
    struct tcpcb *tcb;

    if (!tp)
	return;
    TcpipLock(OptrToHandle(tp));
    tcb = (struct tcpcb *) LMemDeref(tp);
    if (tcb->t_state == TCPS_CLOSED) {
	/* the connection was discarded */
	TcpipUnlock(OptrToHandle(tp));
	TSocketIsDisconnected(connection, SDE_CONNECTION_TIMEOUT, SCT_FULL,
			      TRUE);
	return;
    }
    LOG_STATE(TCPS_SYN_RECEIVED);
    tcb->t_state = TCPS_SYN_RECEIVED;
    tcb->t_timer[TCPT_KEEP] = TCPTV_KEEP_INIT;
    TcpipUnlock(OptrToHandle(tp));
    (void) TcpOutput(tp, connection);
    LOG_STAT(tcpstat.tcps_accepts++;)
}

/* MSG_TCPIP_SEND_DATA: the queued data goes out (mode is SocketSendMode) */
static word
SendData(word connection, word mode)
{
    optr tp = TSocketToTCB(connection);
    struct tcpcb *tcb;

    if (!tp)
	return SDE_CONNECTION_RESET;
    if (mode == SSM_NORMAL)
	(void) TcpOutput(tp, connection);
    else if (mode == SSM_URGENT) {
	/* the urgent pointer and the force flag go with the data */
	TcpipLock(OptrToHandle(tp));
	tcb = (struct tcpcb *) LMemDeref(tp);
	tcb->snd_up = tcb->snd_una + TSocketGetOutputSize(connection);
	tcb->t_force = 1;
	TcpipUnlock(OptrToHandle(tp));
	(void) TcpOutput(tp, connection);
	TcpipLock(OptrToHandle(tp));
	tcb = (struct tcpcb *) LMemDeref(tp);
	tcb->t_force = 0;
	TcpipUnlock(OptrToHandle(tp));
    }
    return SDE_NO_ERROR;
}

word
TcpipProcessMessage(TcpipMessage msg, word cx, word dx, optr buf)
{
    switch (msg) {
    case MSG_TCPIP_OPEN_CONNECTION_ASM:
	OpenConnection(cx);
	return 0;
    case MSG_TCPIP_CLOSE_CONNECTION_ASM:
	CloseConnection(cx);
	return 0;
    case MSG_TCPIP_RESET_CONNECTION_ASM:
	ResetConnection(cx, dx);
	return 0;
    case MSG_TCPIP_ACCEPT_CONNECTION_ASM:
	AcceptConnection(cx);
	return 0;
    case MSG_TCPIP_SEND_DATA_ASM:
	return SendData(cx, dx);
    case MSG_TCPIP_SEND_DATAGRAM_ASM:
	/* cx is the link, buf the datagram */
	return UdpOutput(buf, LinkGetLocalAddr(cx), cx);
    case MSG_TCPIP_SEND_RAW_IP_ASM:
	return RawIpOutput(buf, cx);
    case MSG_TCPIP_RECEIVE_DATA_ASM: {
	optr buffer = TcpipDequeuePacket();

	if (buffer)
	    IpInput(buffer);
	return 0;
    }
    case MSG_TCPIP_TIMEOUT_OCCURRED_ASM:
	TSocketTimeoutHandler();
	IpTimeoutHandler();
	TcpipDhcpTimerCheck();
	return 0;
    case MSG_TCPIP_DELETE_LINK_ASM:
	LinkTableDeleteEntry(cx);
	return 0;
    case MSG_TCPIP_DESTROY_CONNECTIONS_ASM:
	TSocketDestroyAllConnections();
	return 0;
    case MSG_TCPIP_DHCP_RENEW_TIMER_ASM:
	TcpipDhcpTimerHandler();
	return 0;
    case MSG_TCPIP_DHCP_RENEW_NOW_ASM:
	TcpipDhcpStartRenew();
	return 0;
    }
    return SDE_NO_ERROR;
}

/*
 * TcpipConfigureProtocols: the [tcpip] keys that change the protocols
 * (each is taken when it is in range).
 */
void
TcpipConfigureProtocols(void)
{
    word value;
    Boolean flag;

    if (!InitFileReadInteger(TCPIP_CATEGORY, "maxTTL", &value) &&
	value && value <= 255)
	ip_defttl = value;
    if (!InitFileReadInteger(TCPIP_CATEGORY, "defaultMSS", &value) &&
	value >= 512)
	tcp_mssdflt = value;
    if (!InitFileReadInteger(TCPIP_CATEGORY, "maxWin", &value) &&
	value >= 4096)
	tcp_maxwin = (dword) value;
    /* in half seconds */
    if (!InitFileReadInteger(TCPIP_CATEGORY, "minRexmt", &value) &&
	value >= 1 && value <= TCPTV_REXMTMAX / 2)
	tcp_minRxmt = value * TCPIP_TIMEOUT_PER_SEC;
    if (!InitFileReadInteger(TCPIP_CATEGORY, "maxRexmt", &value) &&
	value <= 12)
	tcp_maxrxt = value;
    if (!InitFileReadInteger(TCPIP_CATEGORY, "maxIdle", &value) &&
	value <= 540)
	tcp_keepidle = value * 60 * TCPIP_TIMEOUT_PER_SEC;
    if (!InitFileReadInteger(TCPIP_CATEGORY, "maxProbes", &value) &&
	value <= 10)
	tcp_maxidle = value * tcp_keepintvl;
    if (!InitFileReadBoolean(TCPIP_CATEGORY, "compatBSD42", &flag) && !flag)
	tcp_keeplen = 0;
    if (!InitFileReadInteger(TCPIP_CATEGORY, "rtt", &value) && value > 0)
	tcp_rttdflt = value * TCPIP_TIMEOUT_PER_SEC;
    if (!InitFileReadInteger(TCPIP_CATEGORY, "rttShift", &value) &&
	value <= 10)
	rttShift = value;
    if (!InitFileReadInteger(TCPIP_CATEGORY, "rttvarShift", &value) &&
	value <= 10)
	rttvarShift = value;
}
