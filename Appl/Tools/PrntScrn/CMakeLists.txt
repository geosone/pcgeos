# "Print to Screen" (prntscrn.app), a viewer of spool files, in C beside the
# asm (prntscrn.goc for prntscrn.asm).  prntscrn32.gp has the parameters;
# the 16-bit build keeps prntscrn.gp.  prntscrnInt.goh has the class.  The
# UI and the error strings are prntscrn.ui's (uic -g).  Port32/ABI.md 13en.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(prntscrnObjs ${CMAKE_CURRENT_SOURCE_DIR}/prntscrn.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prntscrnUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(prntscrn TREE "WORLD/Extras" GP prntscrn32.gp REV prntscrn.rev
           GOC prntscrn.goc ${prntscrnObjs_UI_GOC}
           GOC_DEPENDS ${prntscrnObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prntscrnInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prntscrnUIClasses.goh
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prntscrnObjs_UI_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal)
