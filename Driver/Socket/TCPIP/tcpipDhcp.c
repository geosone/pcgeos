/*
 * tcpipDhcp.c -- after tcpipDhcp.asm: the DHCP client of the TCP/IP driver.
 *
 * Port32: no DHCP yet.  A link that comes up without an address (the link
 * driver has none to give) cannot be used: it stays closed.
 */
#include "tcpipInt.h"

void
TcpipStartDhcp(word link, word domain)
{
    (void) link;
    (void) domain;
}

void _pascal
TcpipDhcpStartRenew(void)
{
}

void _pascal
TcpipDhcpTimerHandler(void)
{
}
