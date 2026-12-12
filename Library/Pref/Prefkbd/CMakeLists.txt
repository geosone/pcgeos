# The Keyboard Module of Preferences (prefkbd.geo, SYSTEM/PREF) in C, beside the
# asm: one .goc per asm file with code; prefkbdInt.goh has the classes of
# prefkbd.def.  prefkbd32.gp has the parameters; the 16-bit build keeps
# prefkbd.gp.  The protocol is the preference modules' (PREF_MODULE_PROTO
# of config.def).  Port32/ABI.md 13ck.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (prefkbd.ui and the monikers of Art/), uic -g; the uic target is
# prefkbdObjs, not to clash with prefkbd.goc.
geos_uic(prefkbdObjs ${CMAKE_CURRENT_SOURCE_DIR}/prefkbd.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/prefkbdUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/Art)

geos_geode(prefkbd TREE SYSTEM/PREF GP prefkbd32.gp REV prefkbd.rev
           PROTOCOL 2.0
           GOC prefkbd.goc ${prefkbdObjs_UI_GOC}
           GOC_DEPENDS ${prefkbdObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefkbdInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/prefkbdUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${prefkbdObjs_UI_DIR})
