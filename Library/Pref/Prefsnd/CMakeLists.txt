# The Sound Module of Preferences (prefsnd.geo, SYSTEM/PREF) in C, beside the
# asm: one .goc per asm file with code; prefsndInt.goh has the classes of
# prefsnd.def.  prefsnd32.gp has the parameters; the 16-bit build keeps
# prefsnd.gp.  The protocol is the preference modules' (PREF_MODULE_PROTO
# of config.def).  Port32/ABI.md 13ck.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefsnd.ui and the monikers of Art/), uic -g; the uic target is
# prefsndObjs, not to clash with prefsnd.goc.
geos_uic(prefsndObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefsnd.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefsndUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefsnd TREE SYSTEM/PREF GP prefsnd32.gp REV prefsnd.rev
           PROTOCOL 2.0
           GOC prefsnd.goc ${prefsndObjs_UI_GOC}
           GOC_DEPENDS ${prefsndObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefsndInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefsndUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefsndObjs_UI_DIR})
