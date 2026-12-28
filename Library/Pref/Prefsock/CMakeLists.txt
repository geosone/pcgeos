# The Socket Module of Preferences (prefsock.geo, SYSTEM/PREF) in C,
# beside the asm: prefsock.goc, as prefsock.asm; prefsockInt.goh has the
# classes.  prefsock32.gp has the parameters; the 16-bit build keeps
# prefsock.gp.  The pictures (Art/mkrPrefSocket.ui) are the 16-bit
# build's (its PCX file is not in the repository).  Port32/ABI.md 13hr.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(prefsockObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefsock.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefsockUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(prefsock TREE SYSTEM/PREF GP prefsock32.gp
           PROTOCOL 2.0
           GOC prefsock.goc ${prefsockObjs_UI_GOC}
           GOC_DEPENDS ${prefsockObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefsockInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefsockUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefsockObjs_UI_DIR})
