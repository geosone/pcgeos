# The Note Taker (ntaker.app) in C, beside the asm: the .goc files of
# Document/ for the asm files of the same names, the UI by uic -g from
# UI/uiMain.ui (with uiDocument.ui).  ntaker32.gp has the parameters; the
# 16-bit build keeps ntaker.gp.  Port32/ABI.md 13fu.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(ntObjs ${cd}/UI/uiMain.ui
         PROLOG ${cd}/ntUIClasses.goh
         INCLUDES ${cd} ${cd}/UI ${cd}/Art ${PROJECT_SOURCE_DIR}/Include)

geos_geode(ntaker TREE WORLD GP ntaker32.gp REV ntaker.rev
           GOC ${cd}/Document/documentCode.goc ${cd}/Document/documentMisc.goc
               ${cd}/Document/documentPrint.goc
               ${cd}/Document/documentInk.goc ${cd}/Document/documentText.goc
               ${cd}/Document/documentDisplay.goc
               ${cd}/Document/documentApplication.goc
               ${cd}/Document/documentTitledButton.goc ${ntObjs_UI_GOC}
           GOC_DEPENDS ${ntObjs_UI_GOH} ${cd}/ntakerInt.goh
                       ${cd}/ntUIClasses.goh
           INCLUDES ${cd} ${ntObjs_UI_DIR})
