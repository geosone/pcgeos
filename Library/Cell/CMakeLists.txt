# The cell library (cell.geo, "Cell Library") in C, beside the asm: one C
# file per asm file.  The cells of a spreadsheet are DB items of its VM
# file, found through row blocks (LMem VM blocks of 32 rows); all of it
# is DOS16 data in the file (Port32/ABI.md 13bi).  cell32.gp has the
# parameters; the 16-bit build keeps cell.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(cell TREE SYSTEM
           ${CMAKE_CURRENT_SOURCE_DIR}/cellMain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellCell.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellRow.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellRange.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellUtils.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellInsertDelete.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellSort.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellFlags.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellC.c
           ${CMAKE_CURRENT_SOURCE_DIR}/cellEC.c
           GP cell32.gp REV cell.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
