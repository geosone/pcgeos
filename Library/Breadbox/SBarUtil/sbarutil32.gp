##############################################################################
#
# sbarutil32.gp -- the parameters of sbarutil.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps sbarutil.gp.
#
##############################################################################
name            SBarUtil.lib
longname        "Startbar Utilities Module"
tokenchars      "SBrU"
tokenid         16431
type            library, single
library         geos
library         ui
library         ansic

export StartbarIconInteractionClass
export StartbarRightClickMenuClass
export StartbarHighlightBoxClass
export StartbarUtilLoadApplication
