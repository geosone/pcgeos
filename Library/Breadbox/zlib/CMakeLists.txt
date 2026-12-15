# The zlib compression library (zlib.geo, Breadbox): zlib 1.1 in C, as the
# 16-bit build compiles it (the files of this directory; the headers
# zlib.h and zconf.h are in CInclude).  The code is K&R C of 1998 (no
# warnings of it).  A block of the heap has less than 64K: the compressor
# makes windows of 16K at most (DEFLATE.c), the decompressor takes the 32K
# of PNG files and gzip (the 16-bit build limits both).
# zlib32.gp has the parameters; the 16-bit build keeps zlib.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_zlib_src)
foreach(f ADLER32 COMPRESS CRC32 DEFLATE GZIO INFBLOCK INFCODES INFFAST
          INFLATE INFTREES INFUTIL TREES UNCOMPR ZUTIL)
  list(APPEND _zlib_src ${CMAKE_CURRENT_SOURCE_DIR}/${f}.c)
endforeach()
set_source_files_properties(${_zlib_src}
  PROPERTIES COMPILE_OPTIONS "-w;-std=gnu89")
geos_geode(zlib TREE SYSTEM ${_zlib_src}
           GP zlib32.gp REV ${CMAKE_CURRENT_SOURCE_DIR}/zlib.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
