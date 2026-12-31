# The Kernel Error Tester (kerr.app) in C, beside the asm: kerr.goc for
# kerr.asm, the application object of kerr.ui (uic -g).  kerr32.gp has
# the parameters; the 16-bit build keeps kerr.gp.  Port32/ABI.md 13im.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(kerrObjs ${CMAKE_CURRENT_SOURCE_DIR}/kerr.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/kerrInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(kerr TREE "WORLD/Test" GP kerr32.gp
           GOC kerr.goc ${kerrObjs_UI_GOC}
           GOC_DEPENDS ${kerrObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/kerrInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${kerrObjs_UI_DIR})
