# The User Level Module of Preferences (preflvl.geo, SYSTEM/PREF) in C,
# beside the asm: preflvl.goc, as preflvl.asm; preflvlInt.goh has the
# class.  preflvl32.gp has the parameters; the 16-bit build keeps
# preflvl.gp.  Port32/ABI.md 13hp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(preflvlObjs ${CMAKE_CURRENT_SOURCE_DIR}/preflvl.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/preflvlUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(preflvl TREE SYSTEM/PREF GP preflvl32.gp
           PROTOCOL 2.0
           GOC preflvl.goc ${preflvlObjs_UI_GOC}
           GOC_DEPENDS ${preflvlObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/preflvlInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/preflvlUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${preflvlObjs_UI_DIR})
