# The C Stream Driver Library (streamc.geo): the C routines of streamC.h
# (StreamOpen, SerialOpen, ParallelOpen ...) over the stream, serial and
# parallel drivers' strategy routines.  One C file to each asm file.
# streamc32.gp has the parameters; the 16-bit build keeps streamc.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(streamc TREE SYSTEM GP streamc32.gp REV streamc.rev
           streamCDriver.c streamCEntry.c streamCManager.c
           streamCParallel.c streamCSerial.c streamCStream.c streamCUtils.c
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
