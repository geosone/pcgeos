##############################################################################
#
# irctest.gp -- the driver of the app.tlounge test (Port32/Tests/Appl/
# test_tlounge.c): a process with a small IRC server (a thread of its own)
# that sends the Teacher's Lounge's objects (Appl/EduApps/TLounge, started
# by the UI through "[ui] execOnStartup") what the user would, from its own
# thread.
#
##############################################################################
name     irctest.app
longname "IRC Test Driver"
tokenchars "IRTD"
tokenid    0
type   process, single
class  IRCTProcessClass
library geos
library ui
library text
library ansic
library socket
export irctState
export IRCTStep
