# The Bmp translation library (bmp.geo) in C, beside the asm: the
# formats and the options UI (Lib/), TransImport and TransGetFormat
# (Import/), TransExport (Export/), the shared graphics import and export
# (../GraphicsCommon) and Halcyon Software's conversion code (ImportC/,
# ExportC/, Common/), which the 16-bit build compiles for 16 bits and
# this one with the types of ../GraphicsCommon32.  The library has
# global variables, so a semaphore is around its C code
# (TransCommon/transSemaphore.c).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_bmp ${CMAKE_CURRENT_SOURCE_DIR})
set(_bitmap ${_bmp}/..)
set(_trans_common ${_bitmap}/../../TransCommon)
# (the conversion code of Halcyon Software is as it was in 1992: no warnings
# of it)
set_source_files_properties(
  ${_bmp}/Common/dib.c ${_bmp}/Common/fixshort.c ${_bmp}/Common/hsiport.c
  ${_bmp}/Common/packbit.c ${_bmp}/ImportC/bmp2dib.c ${_bmp}/ImportC/dibload.c
  ${_bmp}/ExportC/dib2bmp.c ${_bmp}/ExportC/dibsave.c
  PROPERTIES COMPILE_OPTIONS "-w;-std=gnu89;-fpack-struct=1")
geos_geode(bmp TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           ${_bmp}/Common/dib.c ${_bmp}/Common/fixshort.c
           ${_bmp}/Common/hsiport.c ${_bmp}/Common/packbit.c
           ${_bmp}/ImportC/bmp2dib.c ${_bmp}/ImportC/dibload.c
           ${_bmp}/ExportC/dib2bmp.c ${_bmp}/ExportC/dibsave.c
           GP bmp32.gp REV bmp.rev
           PROTOCOL 4.0
           GOC Lib/libFormat.goc Lib/libExport.goc Import/importMain.goc
               Export/exportMain.goc
               ${_bitmap}/GraphicsCommon/importCommon.goc
               ${_bitmap}/GraphicsCommon/exportCommon.goc
           GOC_DEPENDS ${_bmp}/bmpGeode.h ${_bitmap}/GraphicsCommon/graphicsCommon.h
                       ${_trans_common}/transCommonGlobal.h
           INCLUDES ${_bmp} ${_bitmap}/GraphicsCommon ${_bitmap}/GraphicsCommon32
                    ${_bitmap}/GraphicsCommonH ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=1)
