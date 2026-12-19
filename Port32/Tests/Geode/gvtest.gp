##############################################################################
#
# gvtest.gp -- the driver of the app.graphvwr test (Port32/Tests/Appl/
# test_graphvwr.c): a process with the steps of a user of the Graphics
# Viewer (Appl/Breadbox/Graphvwr, the application of "[ui] execOnStartup"):
# a picture file opened through the document group (the way the file box of
# the application does), the documents counted, closed again.
#
##############################################################################
name     gvtest.app
longname "Graphics Viewer Test Driver"
tokenchars "GVTT"
tokenid    0
type   process, single
class  GVTProcessClass
library geos
library ui
library text
library ansic
export gvState
export GVTStep
