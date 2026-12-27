##############################################################################
#
# bbxmtest.gp -- a process geode for the mail libraries test
# (Port32/Tests/Library/test_bbxmlib.c): the POP3 and SMTP libraries called
# as a mail client calls them, against small servers that the test runs on
# the TCP/IP stack's loopback.
#
##############################################################################
name     bbxmtest.app
longname "Bbx Mail Test Process"
tokenchars "BXMT"
tokenid    0

type   process, single
class  MlTestProcessClass
appobj MlObj

library geos
library ansic
library socket
library bbxmlib

resource MlObjects object

export mlState
