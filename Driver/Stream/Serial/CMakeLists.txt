# The serial driver (serial.geo) in C, beside the asm: the COM ports.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# protocol: 4.5, as the 16-bit serial.geo (SERIAL_PROTO of serialDr.def
# is 4.0: GeoComm asks for it)
geos_geode(serial TREE SYSTEM
           ${CMAKE_CURRENT_SOURCE_DIR}/serialMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/serialInit.c
           ${CMAKE_CURRENT_SOURCE_DIR}/serialInt.c
           ${CMAKE_CURRENT_SOURCE_DIR}/serialHighSpeed.c
           GP serial32.gp PROTOCOL 4.5
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal)
