# The Applications Module of Preferences (prefapp.geo, SYSTEM/PREF), a
# plain goc module (prefappl.goc, prefapplLow.goc).  prefappl32.gp has
# the entries under their C names.  Port32/ABI.md 13ht.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(prefappl TREE SYSTEM/PREF GP prefappl32.gp REV prefappl.rev
           PROTOCOL 2.0
           GOC prefappl.goc prefapplLow.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/prefapplLow.h
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
