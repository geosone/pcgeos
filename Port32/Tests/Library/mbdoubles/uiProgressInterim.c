/*
 * uiProgressInterim.c -- Port32: no UI layer yet: the progress box of a
 * transmit thread and the questions to the user (MailboxProgressBoxClass,
 * OutboxCancelRoot, OutboxLostConnectionRoot of the UI layer): no box, no
 * dialog.  The answer to both questions is the global (a test sets it).
 */
#include "mailboxInt.h"

int OutboxInterimAnswerYes = 1;

__attribute__((weak))
optr OutboxProgressCreate(void)
{
    return 0;
}

__attribute__((weak))
void OutboxProgressSetup(optr box, const OutboxProgressArgs *args)
{
    (void) box; (void) args;
}

__attribute__((weak))
void OutboxProgressSend(optr box, OutboxProgressMsg what, MailboxMessage msg,
			word bp)
{
    (void) box; (void) what; (void) msg; (void) bp;
}

__attribute__((weak))
Boolean OutboxQueryCancelMessage(MailboxMessage msg, word talID)
{
    (void) msg; (void) talID;
    return OutboxInterimAnswerYes;
}

__attribute__((weak))
Boolean OutboxQueryLostConnection(MailboxMessage msg, word address)
{
    (void) msg; (void) address;
    return OutboxInterimAnswerYes;
}
