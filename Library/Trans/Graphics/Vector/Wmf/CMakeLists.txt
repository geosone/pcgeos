# The Windows metafile library (wmf.geo): a WMF file into a graphics
# string of the transfer VM file, called by impex through
# ImpexImportFromMetafile (the 16-bit library had no export, Export/ is
# empty).  Import/importMain.goc is the entry, Import/importWMF.goc the
# converter (importWMF.asm).  wmf32.gp has the parameters; the 16-bit
# build keeps wmf.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_wmf ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(wmf TREE SYSTEM/IMPEX
           GP wmf32.gp
           PROTOCOL 4.0
           GOC Import/importMain.goc Import/importWMF.goc
           GOC_DEPENDS ${_wmf}/wmfGeode.h
           INCLUDES ${_wmf})
geos_geode_depends(wmf geode_impex)
