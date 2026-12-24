##############################################################################
#
# dhtest.gp -- a process geode for the Gopher library test
# (Port32/Tests/Library/test_gopher.c): a GopherSocketClass object that
# listens on the socket library (as the library does) and parses what the
# test's gopher server sends it.
#
##############################################################################
name     dhtest.app
longname "DHCP Test Process"
tokenchars "DHTD"
tokenid    0

type   process, single
class  DTProcessClass
appobj DTProcObj

library geos
library ansic
library ui
library socket
library accpnt
library dhcp

resource DTObjects object

export dtState
