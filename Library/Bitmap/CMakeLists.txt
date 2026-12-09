# The bitmap library (bitmap.lib) in C, beside the asm: VisBitmapClass,
# its backup thread's process class, the tools, the fatbits object and
# the tool and format controllers, one .goc per asm file.
# textTool.asm and visTextForBitmaps.asm are all "if 0" (BITMAP_TEXT) and
# bitmapC.asm only forwarded to the asm routines: no C files for them.
# bitmap32.gp has the parameters; the 16-bit build keeps bitmap.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the tool monikers (cvtpcx)
add_subdirectory(Art)
# The controllers' objects, the tool monikers, the fatbits templates and
# the strings (uiManager.ui, uic -g; DEFAULT_FATBITS_* of
# bitmapConstant.def in the prolog).  The uic target is bitmapObjs, not
# to clash with bitmapUI.goc.
geos_uic(bitmapObjs ${CMAKE_CURRENT_SOURCE_DIR}/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/bitmapUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
         DEPENDS bitmap_art)

set(_bitmap_goc)
foreach(f bitmapMain bitmap bitmapUndo bitmapTransfer bitmapUI bitmapAnts
          bitmapUtils bitmapGState backupProcess bitmapKeyboard fatbits
          pointerImages tool dragTool lineTool rectTool drawRectTool
          ellipseTool drawEllipseTool pencilTool eraserTool floodFillTool
          selectionTool fatbitsTool uiToolControl uiFormatControl)
  list(APPEND _bitmap_goc ${f}.goc)
endforeach()
geos_geode(bitmap TREE SYSTEM GP bitmap32.gp REV bitmap.rev
           GOC ${_bitmap_goc} ${bitmapObjs_UI_GOC}
           GOC_DEPENDS ${bitmapObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/bitmapInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/bitmapProto.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${bitmapObjs_UI_DIR})
