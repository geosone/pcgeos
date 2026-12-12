# The Configure UI preference module (configui.lib in SYSTEM/PREF), in C
# beside the asm: one .goc per asm file (configui.goc for configui.asm,
# configuiProgList.goc, configuiFileAssoc.goc, prefMinuteValue.goc).
# configui32.gp has the parameters; the 16-bit build keeps configui.gp.
# configuiInt.goh has the classes of configui.def.  Port32/ABI.md 13cn.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (configui.ui with its sections and the monikers of Art/), uic
# -g; the prolog declares the classes.  The uic target is configuiObjs,
# not to clash with configui.goc.
geos_uic(configuiObjs ${CMAKE_CURRENT_SOURCE_DIR}/configui.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/configuiUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(configui TREE "SYSTEM/PREF" GP configui32.gp REV configui.rev
           PROTOCOL 2.0
           GOC configui.goc configuiProgList.goc configuiFileAssoc.goc
               prefMinuteValue.goc ${configuiObjs_UI_GOC}
           GOC_DEPENDS ${configuiObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/configuiInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/configuiUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${configuiObjs_UI_DIR})
