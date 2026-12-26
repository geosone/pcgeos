/*
 * utilsFormat.c -- UtilFormatDateTime of utilsCode.asm, the one routine
 * of Utils that needs the UI library (the display type): it is part of
 * the geode and the tests of the UI layer, not of those below it.
 * Port32/ABI.md 13gp.
 */
#include "mailboxInt.h"
#include <string.h>
#include <timedate.h>
#include <localize.h>
#include <win.h>

/* ui.geo (Library/User/Gen): the display type of the first screen in the
 * high byte */
extern word UserGetDisplayType(void);
#define MAILBOX_MAX_DATE_SEPARATOR	16

/*
 * UtilFormatDateTime: a FileDateAndTime as text (MBAlloc'ed; MBFree it): a
 * short date and time ("4/21 2:51 pm"), a long one ("April 21, 1994 at
 * 2:51 pm"), or the time a message is retried (UFDTF_RETRY) or sent
 * (UFDTF_SEND), where the time has a word before it.  No time (the
 * asm's MAILBOX_NOW) and no end (MAILBOX_ETERNITY) have a text of their
 * own.  A small display (DS_TINY) has the time as it is, a bigger one the
 * 24-hour form for the long one.
 */
char *UtilFormatDateTime(FileDateAndTime dt, UtilFormatDateTimeFormat fmt)
{
    char buf[2 * DATE_TIME_BUFFER_SIZE + MAILBOX_MAX_DATE_SEPARATOR];
    const char *s;
    char *out;
    word len = 0;
    word display = UserGetDisplayType() >> 8;
    Boolean tiny = (display & DT_DISP_SIZE) == 0;
    UtilFormatDateTimeFormat form = fmt;

    buf[0] = 0;
    if (dt == MAILBOX_NOW || dt == (FileDateAndTime) MAILBOX_ETERNITY) {
	if (fmt == UFDTF_RETRY)
	    s = MailboxLocalString(dt == MAILBOX_NOW ? MBS_WAITING
						     : MBS_UPON_REQUEST);
	else
	    s = MailboxLocalString(dt == MAILBOX_NOW ? MBS_NOW : MBS_ETERNITY);
	strcpy(buf, s);
    } else {
	if (fmt == UFDTF_SEND || fmt == UFDTF_RETRY) {
	    strcpy(buf, MailboxLocalString(fmt == UFDTF_SEND ? MBS_SEND_AT
							      : MBS_RETRY));
	    len = (word) strlen(buf);
	    form = UFDTF_SHORT_FORM;
	    buf[len++] = ' ';
	}
	len += LocalFormatFileDateTime(buf + len,
		form == UFDTF_SHORT_FORM ? DTF_MD_SHORT : DTF_LONG_NO_WEEKDAY,
		&dt);
	strcpy(buf + len, MailboxLocalString(form == UFDTF_SHORT_FORM
					     ? MBS_SHORT_DATE_SEPARATOR
					     : MBS_LONG_DATE_SEPARATOR));
	len = (word) strlen(buf);
	LocalFormatFileDateTime(buf + len,
		(tiny && form == UFDTF_SHORT_FORM) ? DTF_HM_24HOUR : DTF_HM,
		&dt);
    }
    out = MBAlloc((word) strlen(buf) + 1);
    if (out)
	strcpy(out, buf);
    return out;
}
