##############################################################################
#
# bbxtest.gp -- the driver of the app.bbxbrow.http test (Port32/Tests/Appl/
# test_bbxbrow.c): a process with a small HTTP server (a thread of its own)
# and the steps of a user of WebMagick (Appl/Breadbox/BbxBrow, started by the
# UI through "[ui] execOnStartup"): an address typed and entered, a page
# shown, a link followed, back and forward, reload.
#
##############################################################################
name     bbxtest.app
longname "WebMagick Test Driver"
tokenchars "BBXT"
tokenid    0
type   process, single
class  BBXTProcessClass
library geos
library ui
library text
library ansic
library socket
export bbxState
export BBXTStep
