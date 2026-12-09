# The shell library (shell.lib) in C, beside the asm: the routines of
# Include/shell.def (CInclude/shell.h, its Port32 part) and the classes
# IconListClass and IconDisplayClass (CInclude/Objects/shellC.goh).
# shell32.gp has the parameters; the 16-bit build keeps shell.gp.  One
# .goc per asm file; none for the module managers that only include
# (but Icon/iconManager.goc, with the classes), Init/initMain.asm (no
# code) and the C stubs Buffer/bufferC.asm and Dialog/dialogC.asm (the
# routines are C).  Port32/ABI.md 13bv.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the error strings (Dialog/dialog.ui; the other modules' .ui files are
# empty)
geos_uic(shellUI ${CMAKE_CURRENT_SOURCE_DIR}/Dialog/dialog.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/shellInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Dialog
                  ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(shell TREE SYSTEM GP shell32.gp REV shell.rev
           GOC File/fileMain.goc File/fileEC.goc Util/utilMain.goc
               FQT/fqtMain.goc Buffer/bufferMain.goc
               DirInfo/dirinfoMain.goc DirInfo/dirinfoEC.goc
               Dialog/dialogMain.goc Icon/iconManager.goc
               Icon/iconMain.goc Icon/iconlistMain.goc
               Icon/iconlistUtil.goc Icon/icondisplayMain.goc
               ${shellUI_UI_GOC}
           GOC_DEPENDS ${shellUI_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/shellInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Icon/iconlistInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${shellUI_UI_DIR})
