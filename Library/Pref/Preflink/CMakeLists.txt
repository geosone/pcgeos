# The Link Module of Preferences (preflink.geo, SYSTEM/PREF) in C, beside
# the asm: preflink.goc (preflink.asm, preflinkDialog.asm,
# preflinkConnect.asm and prefDriveList.asm); preflinkInt.goh has the
# classes.  preflink32.gp has the parameters; the 16-bit build keeps
# preflink.gp.  Port32/ABI.md 13hv.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(preflinkObjs ${CMAKE_CURRENT_SOURCE_DIR}/preflink.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/preflinkUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(preflink TREE SYSTEM/PREF GP preflink32.gp REV preflink.rev
           PROTOCOL 2.0
           GOC preflink.goc ${preflinkObjs_UI_GOC}
           GOC_DEPENDS ${preflinkObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/preflinkInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/preflinkUIClasses.goh
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${preflinkObjs_UI_DIR})
