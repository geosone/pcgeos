# The navigation library (navigate.geo) in C, beside the asm: the
# navigation controller of NavControl (one .goc per asm file).
# CInclude/navigate.goh is the API; navigate32.gp has the parameters, the
# 16-bit build keeps navigate.gp.  The pictures (Art) are the 16-bit
# build's .ui files.  Port32/ABI.md 13fm.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(nv ${CMAKE_CURRENT_SOURCE_DIR})
# the controller's triggers, tools, history dialog, strings and the
# pictures
geos_uic(navUI ${nv}/NavControl/navcontrolManager.ui
         PROLOG ${nv}/navigateUIClasses.goh
         INCLUDES ${nv}/NavControl ${nv} ${PROJECT_SOURCE_DIR}/Include
         RESOURCES NavigateToolUI NavigateUI NavigateTemplate NavigateStrings
                   NavigateTCMonikerResource NavigateTMMonikerResource)
geos_geode(navigate TREE SYSTEM GP navigate32.gp
           GOC ${nv}/NavControl/navcontrolManager.goc
               ${nv}/NavControl/navcontrol.goc
               ${nv}/NavControl/navcontrolHistory.goc
               ${nv}/NavControl/navcontrolUtils.goc
               ${nv}/NavControl/navcontrolNotify.goc
               ${navUI_UI_GOC}
           GOC_DEPENDS ${navUI_UI_GOH} ${nv}/navigateInt.goh
                       ${nv}/navigateUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/navigate.goh
           INCLUDES ${nv} ${navUI_UI_DIR})
