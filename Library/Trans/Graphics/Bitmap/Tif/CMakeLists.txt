# The Tif translation library (tif.geo) in C, beside the asm: the format
# and the options UI (Lib/), TransImport and TransGetFormat (Import/),
# TransExport (Export/), the shared graphics import and export
# (../GraphicsCommon) and Halcyon Software's conversion code (Common/,
# ImportC/, ExportC/), which the 16-bit build compiles for 16 bits and
# this one with the types of ../GraphicsCommon32.  The library has global
# variables, so a semaphore is around its C code
# (TransCommon/transSemaphore.c).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_t ${CMAKE_CURRENT_SOURCE_DIR})
set(_bitmap ${_t}/..)
set(_trans_common ${_bitmap}/../../TransCommon)
set(_hsi           ${_t}/Common/dib.c
           ${_t}/Common/fixshort.c
           ${_t}/Common/hsiport.c
           ${_t}/Common/packbit.c
           ${_t}/CommonC/ccitt.c
           ${_t}/ImportC/dcpt4.c
           ${_t}/ImportC/lzw1.c
           ${_t}/ImportC/lzw.c
           ${_t}/ImportC/t4.c
           ${_t}/ImportC/tif2dib.c
           ${_t}/ImportC/tiffload.c
           ${_t}/ExportC/cpt4.c
           ${_t}/ExportC/dib2tif.c
           ${_t}/ExportC/lzwc.c
           ${_t}/ExportC/tiffsave.c
           ${_t}/Export/cpt.c
)
# (the conversion code of Halcyon Software is as it was in 1992: no
# warnings of it; its structs are packed to bytes as the files have them)
set_source_files_properties(${_hsi} PROPERTIES COMPILE_OPTIONS "-w;-std=gnu89;-fpack-struct=1")
geos_geode(tif TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           ${_hsi}
           GP tif32.gp REV tif.rev
           PROTOCOL 4.0
           GOC Lib/libFormat.goc Lib/libExport.goc Import/importMain.goc
               Export/exportMain.goc
               ${_bitmap}/GraphicsCommon/importCommon.goc
               ${_bitmap}/GraphicsCommon/exportCommon.goc
           GOC_DEPENDS ${_t}/tifGeode.h
                       ${_bitmap}/GraphicsCommon/graphicsCommon.h
                       ${_trans_common}/transCommonGlobal.h
           INCLUDES ${_t} ${_t}/CommonH ${_t}/CommonC ${_t}/ImportC ${_t}/ExportC ${_bitmap}/GraphicsCommon ${_bitmap}/GraphicsCommon32
                    ${_bitmap}/GraphicsCommonH ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=1)
