# The Character Map (charm.app), C already: its .goc files built for
# Port32.  charm32.gp has the parameters; the 16-bit build keeps
# charm.gp.  Port32/ABI.md 13cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(charm TREE "WORLD/Desk Accessories" GP charm32.gp REV charm.rev
           GOC Appui.goc Map.goc Process.goc Text.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/global.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Art/appicon.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
