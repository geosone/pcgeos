# The impex library (impex.lib) in C, beside the asm: the import and
# export controllers, the format list and the mask text (UI/), the map
# controller (Map/), the impex thread process and the routines for
# translation libraries (Main/); one .goc per asm file.  impex32.gp has
# the parameters; the 16-bit build keeps impex.gp.  The *Red files
# (ALLOW_FLOPPY_BASED_LIBS) and the C stubs (mainC.asm, uiC.asm) have no
# C file.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The objects and strings of the .ui files (uic -g; three as the asm's
# three .rdef files): the controllers' UI, the notify boxes, Strings and
# ControllerStrings (UI/uiMain.ui, which sets ALLOW_FLOPPY_BASED_LIBS 0
# itself), the map controller's UI (Map/mapCtrl.ui), the TransError
# strings (Main/mainStrings.ui).  The prolog has the private classes and
# IMPEX_ERROR & co. of impexConstant.def.
set(_impex_prolog ${CMAKE_CURRENT_SOURCE_DIR}/impexUIClasses.goh)
geos_uic(impexObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiMain.ui
         PROLOG ${_impex_prolog}
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(impexMapObjs ${CMAKE_CURRENT_SOURCE_DIR}/Map/mapCtrl.ui
         PROLOG ${_impex_prolog}
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Map ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(impexErrObjs ${CMAKE_CURRENT_SOURCE_DIR}/Main/mainStrings.ui
         PROLOG ${_impex_prolog}
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Main ${CMAKE_CURRENT_SOURCE_DIR})

set(_impex_goc)
foreach(f Manager Entry Export Import Metafile Thread Utils)
  list(APPEND _impex_goc Main/main${f}.goc)
endforeach()
list(APPEND _impex_goc Map/mapManager.goc Map/mapCtrl.goc)
foreach(f Manager FormatList FormatListLow ImportCtrl ExportCtrl ImportExport
          Utils)
  list(APPEND _impex_goc UI/ui${f}.goc)
endforeach()
geos_geode(impex TREE SYSTEM GP impex32.gp REV impex.rev
           GOC ${_impex_goc} ${impexObjs_UI_GOC} ${impexMapObjs_UI_GOC}
               ${impexErrObjs_UI_GOC}
           GOC_DEPENDS ${impexObjs_UI_GOH} ${impexMapObjs_UI_GOH}
                       ${impexErrObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/impexInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/impexProto.goh
                       ${_impex_prolog}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${impexObjs_UI_DIR})
