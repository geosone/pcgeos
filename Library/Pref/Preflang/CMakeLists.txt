# The Language Module of Preferences (preflang.geo, SYSTEM/PREF) in C,
# beside the asm: preflang.goc, as preflang.asm; preflangInt.goh has the
# classes.  preflang32.gp has the parameters; the 16-bit build keeps
# preflang.gp.  Port32/ABI.md 13hu.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(preflangObjs ${CMAKE_CURRENT_SOURCE_DIR}/preflang.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/preflangUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(preflang TREE SYSTEM/PREF GP preflang32.gp
           PROTOCOL 2.0
           GOC preflang.goc ${preflangObjs_UI_GOC}
           GOC_DEPENDS ${preflangObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/preflangInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/preflangUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${preflangObjs_UI_DIR})
