# The Date & Time Module of Preferences (preftd.geo, SYSTEM/PREF) in C, beside the
# asm: one .goc per asm file with code; preftdInt.goh has the classes of
# preftd.def.  preftd32.gp has the parameters; the 16-bit build keeps
# preftd.gp.  The protocol is the preference modules' (PREF_MODULE_PROTO
# of config.def).  Port32/ABI.md 13ck.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (preftd.ui and the monikers of Art/), uic -g; the uic target is
# preftdObjs, not to clash with preftd.goc.
geos_uic(preftdObjs ${CMAKE_CURRENT_SOURCE_DIR}/preftd.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/preftdUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(preftd TREE SYSTEM/PREF GP preftd32.gp REV preftd.rev
           PROTOCOL 2.0
           GOC preftd.goc ${preftdObjs_UI_GOC}
           GOC_DEPENDS ${preftdObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/preftdInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/preftdUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${preftdObjs_UI_DIR})
