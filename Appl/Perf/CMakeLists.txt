# The Performance Meter (perf.app), in C beside the asm: one .goc for
# each asm file perf.asm assembles (perf, fixedCommonCode, init, calc,
# draw, user).  perf32.gp has the parameters; the 16-bit build keeps
# perf.gp.  Port32/ABI.md 13ch.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (perf.ui, its strings and its monikers in Art/), uic -g.  The
# prolog declares the process class (perfInt.goh).  The uic target is
# perfObjs, not to clash with perf.goc.
geos_uic(perfObjs ${CMAKE_CURRENT_SOURCE_DIR}/perf.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/perfUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(perf TREE "WORLD/Desk Accessories" GP perf32.gp REV perf.rev
           GOC perf.goc fixedCommonCode.goc init.goc calc.goc draw.goc
               user.goc ${perfObjs_UI_GOC}
           GOC_DEPENDS ${perfObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/perfInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/perfUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${perfObjs_UI_DIR})
