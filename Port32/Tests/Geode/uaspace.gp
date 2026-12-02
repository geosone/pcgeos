##############################################################################
#
# uaspace.gp -- an application for the library.ui.app test (Port32/Tests):
# a process of ProcessClass that declares its heap space, loaded while
# uiapp waits on a transparent detach list (the kernel's heap space check).
#
##############################################################################
name     uaspace.app
longname "UI Heap Space Test"
tokenchars "UIHS"
tokenid    0
type   appl, process, single
class  UASpaceProcessClass
heapspace 100k
library geos
