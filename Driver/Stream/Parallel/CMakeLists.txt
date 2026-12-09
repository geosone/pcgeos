# The parallel driver (parallel.geo) in C, beside the asm: the LPT ports.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# protocol: STREAM_PROTO (streamDr.def), DRIVER_PROTO + 1.0
geos_geode(parallel TREE SYSTEM
           ${CMAKE_CURRENT_SOURCE_DIR}/parallelMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parallelInit.c
           ${CMAKE_CURRENT_SOURCE_DIR}/parallelInt.c
           GP parallel32.gp PROTOCOL 3.0
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal)
