# The DMA drivers in C (Internal/DMADrv.h), beside the asm: dos32 only,
# the hosts where drivers program the PC's DMA controllers.
if(NOT GEOS_BUILD_GEODES OR NOT GEOS_HOST STREQUAL "dos32")
  return()
endif()

# DOSReal (dosreal.geo): the 8237s.  The protocol is DMA_PROTO of
# DMADrv.def (3.0).
geos_geode(dosreal TREE SYSTEM/DMA
           ${CMAKE_CURRENT_SOURCE_DIR}/DOSReal/dosrealStrategy.c
           ${CMAKE_CURRENT_SOURCE_DIR}/DOSReal/dosrealDMA.c
           GP DOSReal/dosreal32.gp PROTOCOL 3.0
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/DOSReal
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal)
