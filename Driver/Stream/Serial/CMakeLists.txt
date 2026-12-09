# The serial driver (serial.geo) in C, beside the asm: the COM ports.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# protocol: STREAM_PROTO (streamDr.def), DRIVER_PROTO + 1.0
geos_geode(serial TREE SYSTEM
           ${CMAKE_CURRENT_SOURCE_DIR}/serialMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/serialInit.c
           ${CMAKE_CURRENT_SOURCE_DIR}/serialInt.c
           ${CMAKE_CURRENT_SOURCE_DIR}/serialHighSpeed.c
           GP serial32.gp PROTOCOL 3.0
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal)
