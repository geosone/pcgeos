##############################################################################
#
# ftptest.gp -- a process geode for the ftplib test
# (Port32/Tests/Library/test_ftplib.c): an FtpClass object of the FTP
# library talking to a small FTP server that the test runs on the TCP/IP
# stack's loopback.
#
##############################################################################
name     ftptest.app
longname "FTP Test Process"
tokenchars "FTTP"
tokenid    0

type   process, single
class  FtTestProcessClass
appobj FtObj

library geos
library ansic
library socket
library ftplib

resource FtObjects object

export ftState
