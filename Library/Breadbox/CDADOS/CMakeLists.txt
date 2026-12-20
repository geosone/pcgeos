# The CD audio driver (cdados.geo) in C, beside the asm: CDAMain.c for
# CDAMain.asm (the drive data, the pass-through to MSCDEX through the
# GHAL), CDAStrat.c for CDAStrat.asm (the strategy routine), cdaMock.c the
# file-backed mock drive for the hosts without MSCDEX.  Port32/ABI.md 13eh.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(cdados TREE SYSTEM/SOUND
           ${CMAKE_CURRENT_SOURCE_DIR}/CDAMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/CDAStrat.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cdaMock.c
           GP cdados32.gp REV cdados.rev PROTOCOL 2.0
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
