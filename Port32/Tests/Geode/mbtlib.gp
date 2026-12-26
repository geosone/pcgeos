##############################################################################
#
# mbtlib.gp -- a stand-in for the Mailbox library geode for the tests of the
# mailbox drivers that need its state (the VM files): the C parts of the
# library (Library/Mailbox) with an entry that opens the admin file when the
# library is attached, where the real library does that in its process
# (which needs the UI).  It exports what mailbox32.gp does, in the same
# order (the first export is a dummy where the real one has its class).
#
##############################################################################
name mailbox.lib

type	library, single

longname	"Mailbox Library (test)"
tokenchars	"MBOX"
tokenid		0

entry	MbtLibEntry

library	geos
library ansic

nosort

export	MbtLibDummy
export	MailboxPushToMailboxDir
export	MailboxGetVMFile
export	MailboxOpenVMFile
export	MailboxGetVMFileName
export	MailboxDoneWithVMFile
