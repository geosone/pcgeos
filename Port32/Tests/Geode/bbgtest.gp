##############################################################################
#
# bbgtest.gp -- the driver of the app.<game> tests of the games (Port32/Tests,
# test_bbgames.c): a process that looks at the application a game is as its
# UI starts it ("[ui] execOnStartup"), from its own thread.
#
##############################################################################
name     bbgtest.app
longname "Game Test Driver"
tokenchars "BBGT"
tokenid    0
type   process, single
class  BBGProcessClass
library geos
library ui
library ansic
export bbgState
export BBGStep
