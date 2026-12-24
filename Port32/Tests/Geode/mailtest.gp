##############################################################################
#
# mailtest.gp -- a process geode for the mail libraries test
# (Port32/Tests/Library/test_mailnet.c): the POP3 and SMTP libraries called
# as a mail client calls them, against small servers that the test runs on
# the TCP/IP stack's loopback.
#
##############################################################################
name     mailtest.app
longname "Mail Test Process"
tokenchars "MLTP"
tokenid    0

type   process, single
class  MlTestProcessClass
appobj MlObj

library geos
library ansic
library socket
library mailhub
library mailpop3
library mailsmtp

resource MlObjects object

export mlState
