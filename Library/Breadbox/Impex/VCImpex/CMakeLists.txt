# The V-Convert CGM/HPGL translation library (vcimpex.geo, Breadbox): the
# import of a CGM or HPGL file into a graphics string over the meta drawing
# layer (meta.lib).  The code of the 16-bit build: imptproc/ (goc) and
# VCImpex/vcimpex_ui.goc (the import options UI); the asm main
# (VCImpex/vcimpexManager.asm) is VCImpex/vcimpexMain.goc, which includes
# the UI file.  vcimpex32.gp has the parameters; the 16-bit build keeps
# vcimpex.gp.  Port32/ABI.md 13ek.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_v ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(vcimpex TREE SYSTEM/IMPEX
           GP vcimpex32.gp REV ${_v}/vcimpex.rev
           PROTOCOL 4.0
           GOC VCImpex/vcimpexMain.goc imptproc/imptproc.goc
           GOC_DEPENDS ${_v}/VCImpex/vcimpex_ui.goc
           INCLUDES ${_v} ${_v}/VCImpex
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_vcimpex geode_meta geode_impex)
