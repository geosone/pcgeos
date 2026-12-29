# GeoExplorer (GeoSafari, safari2.app): the goc files of the 16-bit build
# as they are (they were C already), safari232.gp has the parameters; the
# 16-bit build keeps safari2.gp.  The classes come from the Safari library
# (CInclude/safari.goh).  Port32/ABI.md 13ic.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(safari2 TREE "WORLD/Games" GP safari232.gp REV safari2.rev
           GOC ${cd}/safari2App.goc ${cd}/safari2File.goc
               ${cd}/safari2Game.goc ${cd}/safari2Quiz.goc
               ${cd}/safari2Timer.goc ${cd}/safari2UI.goc
           GOC_DEPENDS ${cd}/safari2.goh ${cd}/global.goh
           INCLUDES ${cd} ${cd}/Art
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
if(TARGET geode_safari)
  geos_geode_depends(safari2 geode_safari)
endif()
