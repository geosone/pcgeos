# The Lotus 1-2-3 translation library (lot123ss.geo) in C, beside the asm:
# the formats (Lib/libFormat.goc), the import (Import/: the records, the
# cells, the conversion of the formulas from Lotus' postfix to GeoCalc's
# infix tokens through a tree) and the export (Export/: the header of a
# file, the cells, the conversion of the formulas back to postfix) over
# Shared/sharedCache.c.  The formats have no options UI, so the entry
# points of TransCommon are transUI.c.  lot123ss32.gp has the parameters;
# the 16-bit build keeps lot123ss.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_l ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_l}/../../TransCommon)
geos_geode(lot123ss TREE SYSTEM/IMPEX
           ${_trans_common}/transLibEntry.c ${_trans_common}/transUI.c
           Shared/sharedCache.c
           Import/import.c Import/importCell.c Import/importUtils.c
           Import/importPostfixToInfix.c Import/importTraverseTree.c
           Export/export.c Export/exportExport.c Export/exportHeader.c
           Export/exportUtils.c Export/exportInfixToPostfix.c
           GP lot123ss32.gp REV lotus123.rev
           # (local.mk: PROTOCONST = XLATLIB, the protocol of xlatLib.h)
           PROTOCOL 4.0
           GOC Lib/libFormat.goc
           GOC_DEPENDS ${_l}/lotus123Constant.h
                       ${_trans_common}/transCommonGlobal.h
           INCLUDES ${_l} ${_trans_common}
           # (sharedManager.asm: REENTRANT_CODE TRUE, uiMain.asm: no options UI)
           DEFINITIONS REENTRANT_CODE=1 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=0)
geos_geode_depends(lot123ss geode_impex)
geos_geode_depends(lot123ss geode_ssmeta)
