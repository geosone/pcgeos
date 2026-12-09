##############################################################################
#
# shtest.gp -- a library for the library.shell test (Port32/Tests): the
# shell library (Library/Shell), driven by test_shell.c through STStep.
#
##############################################################################
name     shtest.lib
longname "Shell Test"
tokenchars "SHTS"
tokenid    0
type   library, single
library geos
library ui
library ansic
library shell
resource STMonikers lmem read-only shared
export stState
export STStep
