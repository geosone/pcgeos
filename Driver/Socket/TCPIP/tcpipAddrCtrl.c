/*
 * tcpipAddrCtrl.c -- after tcpipAddrCtrl.asm: the IP address controller and
 * the parsing of a dotted decimal address.
 *
 * Port32: the controller (IPAddressControlClass) does not exist yet:
 * SGIT_ADDR_CTRL says the driver has none.
 */
#include "tcpipInt.h"

#define MAX_IP_DECIMAL_ADDR_LENGTH	15
#define NUM_DOTS_IN_DECIMAL_IP_ADDR	3

/*
 * IPParseDecimalAddr: "a.b.c.d" as the four bytes of a dword (a is the first
 * byte in memory: the network order); the characters after the last digit
 * are not looked at.  0 when it is no address.
 */
dword _pascal
IPParseDecimalAddr(char *addr, word addrLen)
{
    const byte *p = (const byte *) addr;
    byte out[4];
    word len = addrLen, i, dots = 0, value, digits;
    dword result;

    while (len && (p[len - 1] < '0' || p[len - 1] > '9'))
	len--;
    if (!len || len > MAX_IP_DECIMAL_ADDR_LENGTH)
	return 0;
    value = 0;
    digits = 0;
    for (i = 0; i < len; i++) {
	if (p[i] == '.') {
	    if (!digits || dots >= NUM_DOTS_IN_DECIMAL_IP_ADDR)
		return 0;
	    out[dots++] = (byte) value;
	    value = 0;
	    digits = 0;
	    continue;
	}
	if (p[i] < '0' || p[i] > '9')
	    return 0;
	value = value * 10 + (p[i] - '0');
	if (value > 255)
	    return 0;
	digits++;
    }
    if (dots != NUM_DOTS_IN_DECIMAL_IP_ADDR)
	return 0;
    out[dots] = (byte) value;
    memcpy(&result, out, sizeof(result));
    return result;
}

/* SGIT_ADDR_CTRL: Port32: no controller yet */
Boolean
TcpipGetAddrCtrl(DriverRegs *r)
{
    (void) r;
    return TRUE;
}
