/*
 * netPrint.c -- after netPrint.asm and the print C stubs of netC.asm:
 * the network printing (capture of a parallel port to a queue, banner,
 * timeout).
 */
#include "netInt.h"
#include <Ansi/string.h>

/* a print function of the driver; carry set: ax = NetError */
static Boolean PrintCall(DriverRegs *r, word sub, word port, void *buffer,
			 void *queue, word *error)
{
    Boolean carry;

    memset(r, 0, sizeof(*r));
    r->DR_ax = sub;
    r->DR_bx = port;
    r->DR_dsSi = buffer;
    r->DR_farPtr = queue;
    carry = NetCallDriver(DR_NET_PRINT_FUNCTION, r);
    if (error)
	*error = (word) r->DR_ax;
    return carry;
}

Boolean _pascal NetPrintStartCapture(word port, const char *queue, word *error)
{
    DriverRegs r;

    return PrintCall(&r, NPF_START_CAPTURE, port, NULL, (void *) queue, error);
}

Boolean _pascal NetPrintCancelCapture(word port, word *error)
{
    DriverRegs r;

    return PrintCall(&r, NPF_CANCEL_CAPTURE, port, NULL, NULL, error);
}

Boolean _pascal NetPrintFlushCapture(word port, word *error)
{
    DriverRegs r;

    return PrintCall(&r, NPF_FLUSH_CAPTURE, port, NULL, NULL, error);
}

Boolean _pascal NetPrintEndCapture(word port, word *error)
{
    DriverRegs r;

    return PrintCall(&r, NPF_END_CAPTURE, port, NULL, NULL, error);
}

/* the queue of the port into `buffer' (NET_OBJECT_NAME_SIZE at least) */
Boolean _pascal NetPrintGetCaptureQueue(word port, char *buffer, word *error)
{
    DriverRegs r;

    return PrintCall(&r, NPF_GET_CAPTURE_QUEUE, port, buffer, NULL, error);
}

/* NetPrintEnumPrintQueues: the queues in a chunk array of the block mh */
ChunkHandle _pascal NetPrintEnumPrintQueues(NetEnumBufferType bt, MemHandle mh)
{
    DriverRegs r;
    ChunkHandle chunk;

    memset(&r, 0, sizeof(r));
    (void) NetEnum(DR_NET_PRINT_FUNCTION, NPF_ENUM_PRINT_QUEUES, &r, bt, mh,
		   &chunk);
    return chunk;
}

/* the banner text of the next print jobs (NetBannerText) */
void _pascal NetPrintSetBanner(const char *text)
{
    DriverRegs r;

    (void) PrintCall(&r, NPF_SET_BANNER, 0, (void *) text, NULL, NULL);
}

void _pascal NetPrintGetBanner(char *buffer)
{
    DriverRegs r;

    (void) PrintCall(&r, NPF_GET_BANNER, 0, buffer, NULL, NULL);
}

/* the banner status and the capture timeout travel in bx */
void _pascal NetPrintSetBannerStatus(int status)
{
    DriverRegs r;

    (void) PrintCall(&r, NPF_SET_BANNER_STATUS, (word) status, NULL, NULL,
		     NULL);
}

word _pascal NetPrintGetBannerStatus(void)
{
    DriverRegs r;

    (void) PrintCall(&r, NPF_GET_BANNER_STATUS, 0, NULL, NULL, NULL);
    return (word) r.DR_bx;
}

void _pascal NetPrintSetTimeout(int timeout)
{
    DriverRegs r;

    (void) PrintCall(&r, NPF_SET_TIMEOUT, (word) timeout, NULL, NULL, NULL);
}

word _pascal NetPrintGetTimeout(void)
{
    DriverRegs r;

    (void) PrintCall(&r, NPF_GET_TIMEOUT, 0, NULL, NULL, NULL);
    return (word) r.DR_bx;
}
