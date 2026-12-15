# The PNG library (pnglib.geo): PNG import and export on zlib (the
# translators in Library/Breadbox/Impex/PNG call it).  pnglib32.gp has the
# parameters (the entries have the C names there); the 16-bit build keeps
# pnglib.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(pnglib TREE SYSTEM
           common.c pngimp.c pngexp.c
           GP pnglib32.gp REV ${CMAKE_CURRENT_SOURCE_DIR}/pnglib.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS -Wno-unused-parameter -Wno-sign-compare -Wno-unused-variable
                   -Wno-unused-but-set-variable)
add_dependencies(geode_pnglib geode_zlib geode_extgraph)
