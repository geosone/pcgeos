# The Sound Module (new) of Preferences (prefsndn.geo, SYSTEM/PREF), Dirk
# Lausecker's plain goc.  prefsndn32.gp has the entries under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(prefsndn TREE SYSTEM/PREF GP prefsndn32.gp REV prefsndn.rev
           PROTOCOL 2.0
           GOC prefsndn.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/prefsndn.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS} -Wno-unterminated-string-initialization)
