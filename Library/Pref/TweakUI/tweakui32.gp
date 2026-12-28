##############################################################################
#
# tweakui32.gp -- the Tweak UI module of Preferences (tweakui.lib) in C
# (tweakui.goc, prefMinuteValue.goc; the UI of tweakui.ui by uic -g), for
# Port32 (Port32/ABI.md 13hy).  The 16-bit build keeps tweakui.gp; the
# entries are its.  The protocol is PREF_MODULE's (2.0, the PROTOCONST of
# local.mk), given in CMakeLists.txt.
#
##############################################################################
name tweakui.lib
longname "Configure UI Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library color
library text
library ansic

nosort
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource TweakUIUI		ui-object
resource Strings		shared lmem read-only
resource SchemeStrings		shared lmem read-only

export TweakUIGetPrefUITree
export TweakUIGetModuleInfo

export TweakUIDialogClass
export TweakUIStartupListClass
export PrefUICColorSelectorClass
export PrefColorsSampleClass
export PrefMinuteValueClass
export TweakUIFontAreaClass
export PrefUICSchemeListClass
