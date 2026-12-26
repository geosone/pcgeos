##############################################################################
#
# mailbox32.gp -- the mailbox library (mailbox.lib) in C (Port32/ABI.md
# 13fy on): the parameters of mailbox.gp for gpgeode, as far as the layers
# are ported.  The 16-bit build keeps mailbox.gp.  The exports follow the
# layers.
#
##############################################################################
name mailbox.lib

type	appl, library, process, single

longname	"Mailbox Library"
tokenchars	"MBOX"
tokenid		0

class	MailboxProcessClass
appobj	MailboxApp
entry	MailboxLibraryEntry

library	geos
library	ui
# (Port32: the C library of the port; ABI.md section 13bf)
library ansic

nosort

export	MailboxProcessClass
export	MailboxPushToMailboxDir
export	MailboxGetVMFile
export	MailboxOpenVMFile
export	MailboxGetVMFileName
export	MailboxDoneWithVMFile
export	MailboxReportProgress
export	MailboxSetCancelAction
export	MailboxGetCancelFlag
export	MailboxProgressBoxClass
export	MailboxProgressGaugeClass
export	MailboxPagesClass
export	MessageGlyphClass
