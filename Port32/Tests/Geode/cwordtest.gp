##############################################################################
#
# cwordtest.gp -- the driver of the app.cword.board test (Port32/Tests/Appl/
# test_cword.c): a process of its own that works Crossword (Appl/Games/
# CWord) as the user does; see cwordtest.goc.
#
##############################################################################
name     cwordtest.app
longname "Crossword Test Driver"
tokenchars "CWTD"
tokenid    0
type   process, single
class  CWTProcessClass
library geos
library ui
library ansic
export cwtState
export CWTStep
