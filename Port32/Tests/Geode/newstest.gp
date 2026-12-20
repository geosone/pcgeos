##############################################################################
#
# newstest.gp -- the driver of the app.newsread.nntp test (Port32/Tests/Appl/
# test_newsread.c): a process with a small NNTP server (a thread of it, port
# 1119 of the loopback) and the steps of a user of the News Reader
# (Appl/Breadbox/NewsRead, started by the UI through "[ui] execOnStartup"):
# the group list fetched, groups subscribed, the headers of a group fetched
# (XOVER, and HEAD for a server without XOVER), an article read, one posted.
#
##############################################################################
name     newstest.app
longname "News Reader Test Driver"
tokenchars "NWST"
tokenid    0
type   process, single
class  NWTProcessClass
library geos
library ui
library text
library ansic
library socket
export nwtState
export NWTStep
