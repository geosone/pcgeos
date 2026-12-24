##############################################################################
#
# gophtest.gp -- a process geode for the Gopher library test
# (Port32/Tests/Library/test_gopher.c): a GopherSocketClass object that
# listens on the socket library (as the library does) and parses what the
# test's gopher server sends it.
#
##############################################################################
name     gophtest.app
longname "Gopher Test Process"
tokenchars "GOPT"
tokenid    0

type   process, single
class  GtProcessClass
appobj GtProcObj

library geos
library ansic
library ui
library socket
library gopher

resource GtObjects object

export gtState
