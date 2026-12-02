##############################################################################
#
# uitoken.gp -- a library for the library.ui.token test (Port32/Tests):
# the token database of the UI library (Library/User/Token), driven by
# test_ui_token.c through UTStep.
#
##############################################################################
name     uitoken.lib
longname "UI Token Test"
tokenchars "UITK"
tokenid    0
type   library, single
library geos
library ui
resource UTMonikers lmem read-only shared
export utState
export UTStep
