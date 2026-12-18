# mailhub.gp with the exports under their C names (Port32: the 16-bit build
# exports the upper-case names of the Watcom convention)
##############################################################################
#
#	Copyright (c) Geoworks 1997.  All rights reserved.
#	GEOWORKS CONFIDENTIAL
#
# PROJECT:	GlobalPC MailLibrary
# FILE:		mailhub.gp
#
# AUTHOR:	Ian Porteous, October 10 1998
#
#
#
##############################################################################
#
name mailhub.lib

#
# Long filename: this name can displayed by GeoManager, and is used to identify
# the application for inter-application communication.
#
longname	"MailHub Library"
tokenchars	"mahl"
tokenid		0

#
# Specify geode type: is a library
#
type	library, single, c-api

#
# Define the library entry point
#

#
# Libraries: list which libraries are used by the application.
#
library	geos
library socket
library ansic

#
# Resources: list all resource blocks which are used by the application.
# (standard discardable code resources do not need to be mentioned).
#
resource STRINGS   lmem shared read-only

#
# Export classes. For all protocol classes, the first thing to export *MUST*
# be the protocol classname.
#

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
