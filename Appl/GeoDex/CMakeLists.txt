# GeoDex ("Contacts", geodex.app), in C beside the asm: one .goc per asm
# file that the module managers include in this build (geodex.gp and
# local.mk: EXPORT, SEND_CONTROL, IMPEX_MERGE).  Each module's manager
# (<module>Manager.goc) has the module's variables, the @classdecl lines
# of its classes and the @extern method lines of the module's files.  No
# C file for Main/mainClavin.asm (FAX_SUPPORT), the Misc/*Pizza.asm
# bitmaps (PZ_PCGEOS) and DB/dbInk.asm (not included by its manager).
# geodex32.gp has the parameters; the 16-bit build keeps geodex.gp.
# geodexInt.goh has the model.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (UI/uiMain.ui and the files it includes, the monikers of Art/),
# uic -g with the defines of local.mk.  The prolog declares GeoDex's
# classes and constants (geodexInt.goh).  The uic target is geodexObjs,
# not to clash with a ported file name.
geos_uic(geodexObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiMain.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/geodexUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS EXPORT)

set(_dex_goc)
foreach(f Manager Display Record Update Utils)
  list(APPEND _dex_goc DB/db${f}.goc)
endforeach()
foreach(f Manager Modem Phone QuickDial Utils)
  list(APPEND _dex_goc Dial/dial${f}.goc)
endforeach()
foreach(f Manager Document)
  list(APPEND _dex_goc File/file${f}.goc)
endforeach()
foreach(f Manager Import Export)
  list(APPEND _dex_goc Impex/impex${f}.goc)
endforeach()
foreach(f Manager Exit Init GeoDex Utils Edit)
  list(APPEND _dex_goc Main/main${f}.goc)
endforeach()
foreach(f Manager TopColorBitmap TopBWBitmap MiddleColorBitmap
          MiddleBWBitmap MiddleCGABitmap BottomColorBitmap BottomBWBitmap
          Search Letters LetterTabInvert LettersDraw Title Print ViewMenu
          Utils)
  list(APPEND _dex_goc Misc/misc${f}.goc)
endforeach()

geos_geode(geodex TREE WORLD GP geodex32.gp REV geodex.rev
           GOC ${_dex_goc} ${geodexObjs_UI_GOC}
           GOC_DEPENDS ${geodexObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/geodexInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/geodexProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/geodexUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Misc/miscConstant.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${geodexObjs_UI_DIR})
