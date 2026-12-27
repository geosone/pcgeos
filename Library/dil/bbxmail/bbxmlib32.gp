# bbxmlib.gp with the exports under their C names (Port32: the 16-bit build
# exports the upper-case names of the Watcom convention)
name bbxmlib.lib

longname	"Mail Library"
tokenchars	"bbxm"
tokenid		0

type	library, single, c-api

library	geos
library socket
library ansic

resource STRINGS   lmem shared read-only

export MailSocketConnect
export MailQPEncodePtr
export MailQPDecodePtr
export MailPutBase64Encoded
export MailGetReturnData
export MailMessageInit
export MailGetHdrValue
export MailGetHdrValue822
export MailMessageClose
export MailMessageGetHdrValue
export MailB64DecodePtr
export MailB64EncodePtr
export MailUUDecodePtr
export MailParseAddressString
export MailAddAccount
export MailLockStdString
export MailUnlockStdString
export MailDeleteAccount
export MailSendNotification
export MailDeleteAccountWithPassword
export MailChangeAccountPassword
export MailVerifyAccountPassword
export MailChangeAccountInfo
export MailinOpen
export MailinGetMessageCount
export MailinGetMessageSize
export MailinGetMessage
export MailinMessageDelete
export MailinClose
export MailinClose as MailinCloseFast
export MailinGetUIDL
export MailoutSendMail
export MailoutOpen
export MailoutLoadHeader
export MailoutClose
export MailoutClose as MailoutCloseFast
