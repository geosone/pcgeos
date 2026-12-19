##############################################################################
#
# wmtest.gp -- the driver of the app.wordmat test (Port32/Tests/Appl/
# test_wordmat.c): a process with the steps of a user of the Word Matcher
# (Appl/WordMat, started by the UI through "[ui] execOnStartup"): words
# typed and added to the list when the question is answered with yes, a
# search with question marks, a word renamed and one deleted.
#
##############################################################################
name     wmtest.app
longname "Word Matcher Test Driver"
tokenchars "WMTD"
tokenid    0
type   process, single
class  WMTProcessClass
library geos
library ui
library text
library ansic
export wmtState
export WMTStep
