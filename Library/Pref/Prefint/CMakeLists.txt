# The Internet Module of Preferences (prefint.geo, SYSTEM/PREF) in C, beside
# the asm; prefint32.gp has the parameters, the 16-bit build keeps
# prefint.gp.  Port32/ABI.md 13ck.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(prefintObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefint.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefintUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefint TREE SYSTEM/PREF GP prefint32.gp
           REV prefint.rev PROTOCOL 2.0
           GOC prefint.goc prefintDialog.goc prefintModem.goc ${prefintObjs_UI_GOC}
           GOC_DEPENDS ${prefintObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefintInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefintUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefintObjs_UI_DIR})
