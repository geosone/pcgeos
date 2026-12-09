# The compression library (compress.geo, "PKware Compression Library")
# in C, beside the asm: CompressDecompress (compressMain.c) reading and
# writing through compressIO.c, over the PKWARE Data Compression Library
# (implode.c, explode.c: the C of the 16-bit build).  compress32.gp has
# the parameters (the protocol, 1.0, from compress.rev); the 16-bit
# build keeps compress.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(compress TREE SYSTEM
           ${CMAKE_CURRENT_SOURCE_DIR}/compressMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/compressIO.c
           ${CMAKE_CURRENT_SOURCE_DIR}/compressManager.c
           ${CMAKE_CURRENT_SOURCE_DIR}/memory.c
           ${CMAKE_CURRENT_SOURCE_DIR}/implode.c
           ${CMAKE_CURRENT_SOURCE_DIR}/explode.c
           GP compress32.gp REV ${CMAKE_CURRENT_SOURCE_DIR}/compress.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

# (implode.c falls through the dictionary sizes on purpose)
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/implode.c
                            PROPERTIES COMPILE_OPTIONS -Wno-implicit-fallthrough)
