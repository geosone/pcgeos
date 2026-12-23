# World Clock (wclock.app) in C, beside the asm: wcMain.goc, wcInit.goc,
# wcInitFile.goc, wcLists.goc, wcUI.goc, wcUser.goc and wcAlarm.goc for the
# asm files of the same names, the UI by uic -g (wc.ui, uiStrings.ui).
# wclock32.gp has the parameters; the 16-bit build keeps wclock.gp.
# Port32/ABI.md 13fg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(wcObjs ${cd}/wc.ui
         PROLOG ${cd}/wcUIClasses.goh
         INCLUDES ${cd} ${cd}/Art ${PROJECT_SOURCE_DIR}/Include)

geos_geode(wclock TREE WORLD GP wclock32.gp REV wclock.rev
           GOC ${cd}/wcMain.goc ${cd}/wcInit.goc ${cd}/wcInitFile.goc
               ${cd}/wcLists.goc ${cd}/wcUI.goc ${cd}/wcUser.goc
               ${cd}/wcAlarm.goc ${wcObjs_UI_GOC}
           GOC_DEPENDS ${wcObjs_UI_GOH} ${cd}/wcInt.goh
                       ${cd}/wcUIClasses.goh
           INCLUDES ${cd} ${wcObjs_UI_DIR})
