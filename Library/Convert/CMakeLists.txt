# The 1.X document conversion library (convert.geo) in C, beside the
# asm: one C file per asm file.  convert32.gp has the parameters; the
# 16-bit build keeps convert.gp.  CInclude/Internal/convert.goh is the
# interface.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(convert TREE SYSTEM GP convert32.gp
           convertManager.c convertVM.c convertVMUtils.c
           GOC convertDrawDocument.goc convertGString.goc
               convertGStringTables.goc convertText.goc convertGeoWrite.goc
               convertScrapbook.goc convertGeoDex.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/convertInt.h
                       ${CMAKE_SOURCE_DIR}/CInclude/Internal/convert.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
