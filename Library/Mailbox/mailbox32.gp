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
library spool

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
export	MailboxOutboxControlClass
export	OutboxControlMessageListClass
export	OutboxTransportMenuClass
export	MailboxSendDialogClass
export	MailboxSendControlClass
export	MailboxAddressControlClass
export	MailboxSpoolAddressControlClass
export	MailboxPagesClass
export	MessageGlyphClass
export	MailboxAcknowledgeMessageReceipt
export	MailboxBodyReformatted
export	MailboxChangeBodyFormat
export	MailboxCheckMediumAvailable
export	MailboxCheckMediumConnected
export	MailboxDeleteMessage
export	MailboxDoneWithBody
export	MailboxDoneWithVMFile
export	MailboxFreeDriver
export	MailboxGetAdminFile
export	MailboxGetBodyFormat
export	MailboxGetBodyMboxRefBlock
export	MailboxGetBodyRef
export	MailboxGetDestApp
export	MailboxGetEndBound
export	MailboxGetFirstMediumUnit
export	MailboxGetMessageFlags
export	MailboxGetNumTransAddrs
export	MailboxGetRemainingDestinations
export	MailboxGetRemainingMessages
export	MailboxGetStartBound
export	MailboxGetStorageType
export	MailboxGetSubjectBlock
export	MailboxGetSubjectLMem
export	MailboxGetTransAddr
export	MailboxGetTransData
export	MailboxGetTransOption
export	MailboxGetTransport
export	MailboxGetUserTransAddrLMem
export	MailboxGetVMFile
export	MailboxGetVMFileName
export	MailboxLoadDataDriver
export	MailboxLoadDataDriverWithError
export	MailboxLoadTransportDriver
export	MailboxOpenVMFile
export	MailboxRegisterMessage
export	MailboxRegisterReceiptThread
export	MailboxReplyToMessage
export	MailboxRetrieveMessages
export	MailboxSetTransAddr
export	MailboxSetTransData
export	MailboxStealBody
export	MailboxUnregisterReceiptThread
export	OutboxSendMessage
