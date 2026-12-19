##############################################################################
#
# ftpctest.gp -- the driver of the app.ftpc.server test (Port32/Tests/Appl/
# test_ftpc.c): a process with a small FTP server (threads of its own, the
# control connection on port 2121 of the loopback) and the steps of a user
# of the FTP client (Appl/Breadbox/ftpc, started by the UI through
# "[ui] execOnStartup"): a site added, the connection opened, the remote
# directory listed, a file downloaded, a file uploaded, the connection closed.
#
##############################################################################
name     ftpctest.app
longname "FTP Client Test Driver"
tokenchars "FTCT"
tokenid    0
type   process, single
class  FTCTProcessClass
library geos
library ui
library text
library ansic
library socket
export ftcState
export FTCTStep
