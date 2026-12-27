/*
 * spooltdAddress.c -- after spooltdAddress.asm: the address controller of
 * the transport, MailboxSpoolAddressControlClass of the Mailbox library.
 */
#include "spooltdInt.h"
#include <object.h>

extern ClassStruct MailboxSpoolAddressControlClass;

/* DR_farPtr = the class of the address controller */
Boolean SpoolTDGetAddressController(DriverRegs *r)
{
    r->DR_farPtr = &MailboxSpoolAddressControlClass;
    return FALSE;
}
