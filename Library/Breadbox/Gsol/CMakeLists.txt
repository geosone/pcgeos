# The GString Owner Link library (gsol.lib, Breadbox): gsol.goc, and
# gsparse.c for gsparse.asm (the callback thunk of GrParseGString).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(gsol TREE SYSTEM ${CMAKE_CURRENT_SOURCE_DIR}/gsparse.c GP gsol32.gp
           GOC gsol.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
