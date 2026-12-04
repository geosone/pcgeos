##############################################################################
#
# tspui.gp -- a specific UI library for the library.ui.gen,
# library.ui.system and library.ui.app tests (Port32/Tests): the classes
# the generic objects of uigen, uisys, uahost and uiapp are built into.
# The first exports are the build routines in SpecificUIRoutine order
# (Internal/specUI.h), up to the interaction (UIApp's help controllers);
# tspState is entry 8.
#
##############################################################################
name     tspui.lib
longname "Test Specific UI"
tokenchars "TSPU"
tokenid    0
type   library, single
library geos
library ui
export TSBuildTrigger
export TSBuildDisplay
export TSBuildApplication
export TSBuildField
export TSBuildScreen
export TSBuildSystem
export TSBuildView
export TSBuildInteractionGroup
export tspState
export TSWinClass
export TSButtonClass
export TSAppClass
export TSFieldClass
export TSScreenClass
export TSSystemClass
