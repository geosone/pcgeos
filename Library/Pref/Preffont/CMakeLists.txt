# The Font module of Preferences (system/pref/preffont.geo), C already:
# preffont.goc built for Port32.  preffont32.gp has the parameters; the
# 16-bit build keeps preffont.gp; the protocol is PREF_MODULE_PROTO
# (local.mk).  Port32/ABI.md 13cm.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(preffont TREE SYSTEM/PREF GP preffont32.gp PROTOCOL 2.0
           REV ${CMAKE_CURRENT_SOURCE_DIR}/preffont.rev
           GOC preffont.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
add_dependencies(geode_preffont geode_config)
