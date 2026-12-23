# The HTML translation library (htmlimpx.geo, Marcus Grueber): an HTML file
# into a text transfer item (the parser is html4par) and a text transfer
# item into an HTML file.  imptproc/imptproc.goc and exptroc/exptproc.goc
# are the goc of the 16-bit build; the asm main (htmlimpt/
# htmlimptManager.asm: the entry points, the format, the options) and the UI
# (htmlimpt/htmlimpt.ui: the import options) are in htmlimpt/
# htmlimptManager.goc.  htmlimpx32.gp has the parameters; the 16-bit build
# keeps htmlimpx.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_h ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_h}/../../TransCommon)
geos_geode(htmlimpx TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           GP htmlimpx32.gp
           PROTOCOL 4.0
           GOC htmlimpt/htmlimptManager.goc imptproc/imptproc.goc
               exptroc/exptproc.goc
           INCLUDES ${_h} ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=1
                       EXPORT_OPTIONS_EXIST=0
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode_depends(htmlimpx geode_html4par)
geos_geode_depends(htmlimpx geode_impex)
geos_geode_depends(htmlimpx geode_text)
