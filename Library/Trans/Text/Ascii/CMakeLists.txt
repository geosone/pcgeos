# The Ascii translation library (ascii.geo) in C, beside the asm: the
# formats (Lib/libFormat.goc), the import (Import/importMain.goc), the
# export (Export/exportMain.goc) and what it takes of TransCommon (the
# entry, the dummy UI routines).  The manager files (libManager.asm,
# importManager.asm, exportManager.asm) only include the others: their
# settings for TransCommon are the definitions below.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_ascii ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_ascii}/../../TransCommon)
geos_geode(ascii TREE SYSTEM/IMPEX
           ${_trans_common}/transLibEntry.c ${_trans_common}/transUI.c
           GP ascii32.gp REV ascii.rev
           # (local.mk: PROTOCONST = XLATLIB, the protocol of xlatLib.h)
           PROTOCOL 4.0
           GOC Lib/libFormat.goc Import/importMain.goc Export/exportMain.goc
           GOC_DEPENDS ${_ascii}/asciiGeode.h ${_ascii}/asciiConstant.h
                       ${_ascii}/Import/importConstant.h
                       ${_trans_common}/transCommonGlobal.h
           INCLUDES ${_ascii} ${_ascii}/Import ${_trans_common}
           # (libManager.asm: REENTRANT_CODE TRUE, no options UI)
           DEFINITIONS REENTRANT_CODE=1 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=0)
