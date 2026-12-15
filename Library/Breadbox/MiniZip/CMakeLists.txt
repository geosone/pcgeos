# The ZIP file library (minizip.geo, Breadbox): reading (unzip.c) and
# writing (zip.goc) ZIP archives over zlib, with GEOS file handles and
# memory handles for the descriptors.  The code of the 16-bit build;
# minizip32.gp has the parameters (the entries have the C names there),
# the 16-bit build keeps minizip.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/unzip.c
  PROPERTIES COMPILE_OPTIONS "-w;-std=gnu89")
geos_geode(minizip TREE SYSTEM ${CMAKE_CURRENT_SOURCE_DIR}/unzip.c
           GP minizip32.gp REV ${CMAKE_CURRENT_SOURCE_DIR}/minizip.rev
           GOC zip.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/zip_s.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           # the code of 1998: unused variables, a comment in zip.h
           OPTIONS -Wno-sign-compare -Wno-unused-variable -Wno-comment)
add_dependencies(geode_minizip geode_zlib)
