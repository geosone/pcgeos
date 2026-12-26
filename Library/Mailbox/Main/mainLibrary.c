/*
 * mainLibrary.c -- after mainLibrary.asm: the entry of the mailbox
 * library.  It is also an application (the mailbox process is the one
 * of the library): LCT_ATTACH only goes through when the library is
 * loaded as one.  Every thread of a client counts; the first tells the
 * application that there are clients again, the last that they are all
 * gone.  Port32/ABI.md 13gf.
 */
#include "mailboxInt.h"

word mainClientThreads;

/*
 * MainClientThreadEvent: LCT_NEW_CLIENT_THREAD, LCT_CLIENT_THREAD_EXIT of
 * a client other than the mailbox's own process; the other library calls
 * are not its business.  Returns FALSE (the entry's carry clear).
 */
Boolean MainClientThreadEvent(LibraryCallType ty, GeodeHandle client)
{
    (void) client;
    if (ty == LCT_NEW_CLIENT_THREAD) {
	if (++mainClientThreads == 1)
	    MainTellApp(TRUE);
    } else if (ty == LCT_CLIENT_THREAD_EXIT) {
	EC_ERROR_IF(mainClientThreads == 0, MAILBOX_CLIENT_THREADS_UNDERFLOW);
	if (--mainClientThreads == 0)
	    MainTellApp(FALSE);
    }
    return FALSE;
}

/*
 * MainLibraryEntry: what the library's entry (MailboxLibraryEntry,
 * mainProcess.goc: it knows the process) does.  LCT_ATTACH goes through
 * (the 16-bit one warns when the library was loaded as a library only:
 * the UI category of the ini file has to say that it is loaded as an
 * application; Port32 starts the mailbox from the same); the threads of
 * a client count, those of the mailbox's own process are not counted.
 */
Boolean MainLibraryEntry(LibraryCallType ty, GeodeHandle client,
			 Boolean ownProcess)
{
    if (ty == LCT_ATTACH || ownProcess)
	return FALSE;
    return MainClientThreadEvent(ty, client);
}

