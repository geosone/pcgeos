# The Browser Module of Preferences (prefbrow.geo, SYSTEM/PREF) in C, beside
# the asm; prefbrow32.gp has the parameters, the 16-bit build keeps
# prefbrow.gp.  Port32/ABI.md 13ck.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(prefbrowObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefbrow.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefbrowUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefbrow TREE SYSTEM/PREF GP prefbrow32.gp
           PROTOCOL 2.0
           GOC prefbrow.goc ${prefbrowObjs_UI_GOC}
           GOC_DEPENDS ${prefbrowObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefbrowInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefbrowUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefbrowObjs_UI_DIR})
