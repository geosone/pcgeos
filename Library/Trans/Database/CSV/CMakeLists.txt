# The CSV translation library (csv.geo) in C, beside the asm: the format
# (Lib/libFormat.goc), the options UI, the options and the class of the
# import dialog's file selection (Lib/libMain.goc, with libMain.ui,
# libImport.ui and libExport.ui as goc objects), the import
# (Import/importFile.goc) and the export (Export/exportFile.goc), over
# DBCommon/dbCommonUtil.goc (the caches, the map of the fields, the field
# names, which DBase3 and DBase4 share).  The manager files only include
# the others: their settings for TransCommon are the definitions below.
# csv32.gp has the parameters; the 16-bit build keeps csv.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_csv ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_csv}/../../TransCommon)
geos_geode(csv TREE SYSTEM/IMPEX
           ${_trans_common}/transLibEntry.c ${_trans_common}/transUI.c
           GP csv32.gp REV csv.rev
           # (local.mk: PROTOCONST = XLATLIB, the protocol of xlatLib.h)
           PROTOCOL 4.0
           GOC Lib/libFormat.goc Lib/libMain.goc Import/importFile.goc
               Export/exportFile.goc ../DBCommon/dbCommonUtil.goc
           GOC_DEPENDS ${_csv}/csvConstant.h
                       ${_csv}/../DBCommon/dbCommon.h
                       ${_trans_common}/transCommonGlobal.h
           INCLUDES ${_csv} ${_csv}/../DBCommon ${_trans_common}
           # (libManager.asm: REENTRANT_CODE TRUE, the options UI of both)
           DEFINITIONS REENTRANT_CODE=1 IMPORT_OPTIONS_EXIST=1
                       EXPORT_OPTIONS_EXIST=1)
geos_geode_depends(csv geode_impex)
geos_geode_depends(csv geode_ssmeta)
