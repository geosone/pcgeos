# The Geos Module of Preferences (prefos.geo, SYSTEM/PREF) in C, beside the
# asm: one .goc per asm file with code; prefosInt.goh has the classes of
# prefos.def.  prefos32.gp has the parameters; the 16-bit build keeps
# prefos.gp.  The protocol is the preference modules' (PREF_MODULE_PROTO
# of config.def).  Port32/ABI.md 13ck.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefos.ui and the monikers of Art/), uic -g; the uic target is
# prefosObjs, not to clash with prefos.goc.
geos_uic(prefosObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefos.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefosUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefos TREE SYSTEM/PREF GP prefos32.gp REV prefos.rev
           PROTOCOL 2.0
           GOC prefos.goc prefosSwapText.goc ${prefosObjs_UI_GOC}
           GOC_DEPENDS ${prefosObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefosInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefosUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefosObjs_UI_DIR})
