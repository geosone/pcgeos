/*
 * standaloneUser.c -- after standaloneUser.asm: the user functions.  The
 * only one that does something is the full name, which is the login name;
 * the others return with the carry clear and no data.
 */
#include "standaloneInt.h"
#include <Ansi/string.h>

/* StandaloneUserGetFullName: copy the login name to the full name */
static void StandaloneUserGetFullName(DriverRegs *regs)
{
    strcpy((char *) regs->DR_farPtr, (const char *) regs->DR_dsSi);
}

Boolean StandaloneUserFunction(DriverRegs *regs)
{
    switch (regs->DR_ax & 0xff) {
    case NUF_GET_FULL_NAME:
	StandaloneUserGetFullName(regs);
	break;
    default:
	/* StandaloneUserStub */
	break;
    }
    return FALSE;
}
